#pragma once

// The Epic side of the social features, inside the EOS bridge: display names, the friend list and its requests, presence,
// lobby invitations and joining a friend's room. Everything goes through the official EOS interfaces (Friends, Presence,
// UserInfo, Connect, Lobby). Windows and Linux build the same file.
//
// One thread: every call and every EOS callback runs on the bridge's loop (EOS_Platform_Tick), so nothing here locks.
// Clients (the game, later the launcher) talk to it through the social mailbox; the wire is in online/social.h.

#include <eos_connect.h>
#include <eos_friends.h>
#include <eos_lobby.h>
#include <eos_presence.h>
#include <eos_sdk.h>
#include <eos_userinfo.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "online/social.h"
#include "updater/json.h"

namespace social {

using namespace std::chrono_literals;
namespace json = trg::update::json;
using SocialState = ssf2t::online::SocialState;
using enum EOS_EResult;
using enum EOS_EFriendsStatus;
using enum EOS_Presence_EStatus;
using enum EOS_EExternalAccountType;

// "full": activity and join information for friends. "limited": only Online. "off": no presence at all.
enum class Privacy { kFull, kLimited, kOff };

inline Privacy PrivacyFrom(std::string_view text) {
  return text == "off" ? Privacy::kOff : text == "limited" ? Privacy::kLimited : Privacy::kFull;
}

inline std::string AccountText(EOS_EpicAccountId id) {
  char buffer[EOS_EPICACCOUNTID_MAX_LENGTH + 1] = {};
  int32_t size = sizeof(buffer);
  if (!id || EOS_EpicAccountId_ToString(id, buffer, &size) != EOS_Success) return {};
  return buffer;
}

inline std::string ProductText(EOS_ProductUserId id) {
  char buffer[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
  int32_t size = sizeof(buffer);
  if (!id || EOS_ProductUserId_ToString(id, buffer, &size) != EOS_Success) return {};
  return buffer;
}

class Service {
#if defined(_WIN32)
  static constexpr bool kFriendManagementSupported = true;
#else
  static constexpr bool kFriendManagementSupported = false;
#endif

 public:
  struct Hooks {
    // The lobby behind an invite id or a lobby id, made a room the game can join; its ad as JSON, or empty.
    std::function<std::string(const std::string&)> accept_invite;
    std::function<std::string(const std::string&)> join_lobby;
    std::function<bool(std::string_view, EOS_ProductUserId)> can_invite;
    std::function<bool(EOS_HLobbyDetails)> tournament_invite;
    std::function<std::string(std::string_view)> room_token;
  };

  struct Activity {
    bool lobby_presence = false;  // the SDK owns the associated lobby for overlay invitations
    SocialState state = SocialState::kMenu;
    bool ranked = false;
    std::string lobby_id;    // the raw EOS lobby id of this player's open room, for invitations
    std::string join_info;   // what a friend can use to join it; empty: not joinable
  };

  Service(EOS_HPlatform platform, EOS_EpicAccountId epic, EOS_ProductUserId puid, std::string product,
          Privacy privacy, bool can_manage, std::function<void(const std::string&)> log, Hooks hooks)
      : epic_(epic), puid_(puid), product_(std::move(product)), privacy_(privacy),
        can_manage_(can_manage && kFriendManagementSupported), log_(std::move(log)), hooks_(std::move(hooks)) {
    friends_ = EOS_Platform_GetFriendsInterface(platform);
    presence_ = EOS_Platform_GetPresenceInterface(platform);
    userinfo_ = EOS_Platform_GetUserInfoInterface(platform);
    connect_ = EOS_Platform_GetConnectInterface(platform);
    lobby_ = EOS_Platform_GetLobbyInterface(platform);
  }

  ~Service() {
    if (friends_notify_ != EOS_INVALID_NOTIFICATIONID) EOS_Friends_RemoveNotifyFriendsUpdate(friends_, friends_notify_);
    if (presence_notify_ != EOS_INVALID_NOTIFICATIONID) EOS_Presence_RemoveNotifyOnPresenceChanged(presence_, presence_notify_);
    if (invite_notify_ != EOS_INVALID_NOTIFICATIONID) EOS_Lobby_RemoveNotifyLobbyInviteReceived(lobby_, invite_notify_);
    if (invite_rejected_notify_ != EOS_INVALID_NOTIFICATIONID)
      EOS_Lobby_RemoveNotifyLobbyInviteRejected(lobby_, invite_rejected_notify_);
  }

  void Start() {
    if (!epic_) return;
    EOS_Friends_AddNotifyFriendsUpdateOptions updates{EOS_FRIENDS_ADDNOTIFYFRIENDSUPDATE_API_LATEST};
    friends_notify_ = EOS_Friends_AddNotifyFriendsUpdate(friends_, &updates, this, OnFriendsUpdate);
    EOS_Presence_AddNotifyOnPresenceChangedOptions changes{EOS_PRESENCE_ADDNOTIFYONPRESENCECHANGED_API_LATEST};
    presence_notify_ = EOS_Presence_AddNotifyOnPresenceChanged(presence_, &changes, this, OnPresenceChanged);
    EOS_Lobby_AddNotifyLobbyInviteReceivedOptions invites{EOS_LOBBY_ADDNOTIFYLOBBYINVITERECEIVED_API_LATEST};
    invite_notify_ = EOS_Lobby_AddNotifyLobbyInviteReceived(lobby_, &invites, this, OnInviteReceived);
    const EOS_Lobby_AddNotifyLobbyInviteRejectedOptions rejected{EOS_LOBBY_ADDNOTIFYLOBBYINVITEREJECTED_API_LATEST};
    invite_rejected_notify_ = EOS_Lobby_AddNotifyLobbyInviteRejected(lobby_, &rejected, this, OnInviteRejectedNotification);
    QueryUser(epic_);  // this player's own display name
    QueryFriends();
    PublishPresence();
  }

  bool name_ready() const { return !self_name_.empty(); }
  const std::string& name() const { return self_name_; }
  bool ready() const { return epic_ != nullptr && friends_ok_; }

  void ForgetLobbyInvite(std::string_view id) {
    if (id.empty()) return;
    retired_invites_.try_emplace(std::string(id), std::chrono::steady_clock::now());
    std::erase_if(invites_, [&](const PendingInvite& invite) { return invite.id == id; });
  }

  void ForgetJoinedInvites(std::string_view match, std::string_view tournament) {
    if (match.empty() && tournament.empty()) return;
    std::erase_if(invites_, [&](const PendingInvite& invite) {
      if (invite.lobby.empty() || (invite.lobby != match && invite.lobby != tournament)) return false;
      retired_invites_.try_emplace(invite.id, std::chrono::steady_clock::now());
      return true;
    });
  }

  void SetOwnedRooms(std::string_view match, std::string_view tournament) {
    if (owned_match_ == match && owned_tournament_ == tournament) return;
    const auto remember_closed = [&](const std::string& room) {
      if (room.empty() || !hooks_.room_token) return;
      if (closed_rooms_.size() == 8) closed_rooms_.erase(closed_rooms_.begin());
      closed_rooms_.push_back(hooks_.room_token(room));
    };
    if (owned_match_ != match) remember_closed(owned_match_);
    if (owned_tournament_ != tournament) remember_closed(owned_tournament_);
    owned_match_ = match;
    owned_tournament_ = tournament;
    presence_dirty_ = true;
  }

  void SetActivity(const Activity& activity) {
    if (activity.state == activity_.state && activity.ranked == activity_.ranked && activity.lobby_id == activity_.lobby_id &&
        activity.join_info == activity_.join_info && activity.lobby_presence == activity_.lobby_presence &&
        !presence_dirty_) return;
    activity_ = activity;
    presence_dirty_ = false;
    PublishPresence();
  }

  // The periodic work. Returns the events to write to the social mailbox: replies, and the snapshot whenever it changed.
  std::vector<std::string> Tick() {
    const auto now = std::chrono::steady_clock::now();
    if (epic_ && !friends_ok_ && !friends_query_pending_ && now >= retry_friends_) QueryFriends();
    if (epic_ && now >= next_presence_) {
      next_presence_ = now + 10s;
      for (auto& [key, entry] : entries_) {
        if (entry.status == EOS_FS_Friends) QueryPresence(entry);
      }
    }
    ExpireInvites(now);
    // The SDK cache is refreshed only while there are invitations to reconcile.
    if (!invites_.empty() && !invite_query_pending_ && now >= next_invite_query_) {
      next_invite_query_ = now + 5s;
      invite_query_started_ = now;
      invite_query_pending_ = true;
      const EOS_Lobby_QueryInvitesOptions query{EOS_LOBBY_QUERYINVITES_API_LATEST, puid_};
      EOS_Lobby_QueryInvites(lobby_, &query, this, OnInvitesQueried);
    }
    std::vector<std::string> out = std::move(output_);
    output_.clear();
    ssf2t::online::SocialSnapshot snapshot = Snapshot();
    const std::string text = ssf2t::online::EncodeSocialSnapshot(snapshot);
    if (text != last_snapshot_) {
      last_snapshot_ = text;
      snapshot.revision = ++revision_;
      out.push_back(ssf2t::online::EncodeSocialSnapshot(snapshot));
    }
    return out;
  }

  // One request from a client. The answer comes through Tick(), as soon as EOS has answered.
  void Handle(const json::Value& request) {
    const auto* seq_value = request.Find("seq");
    const int seq = seq_value && seq_value->AsInt64() ? int(*seq_value->AsInt64()) : 0;
    const auto text = [&](const char* key) {
      const auto* v = request.Find(key);
      return v && v->IsString() ? v->AsString() : std::string();
    };
    const std::string op = text("op"), id = text("id");
    if (!epic_ || !friends_ok_) return Reply(seq, "unavailable");
    if (op == "refresh") {
      ReadFriends();
      return Reply(seq, "ok");
    }
    if (op == "player.lookup") return LookupPlayer(seq, text("name"), false);
    if (op.rfind("friend.", 0) == 0 && !can_manage_) return Reply(seq, "no_scope");
    if (op == "friend.request") return LookupPlayer(seq, text("name"), true);
    if (op == "friend.accept" || op == "friend.decline") return AnswerFriend(seq, id, op == "friend.accept");
    if (op == "invite.send") return SendLobbyInvite(seq, id);
    if (op == "invite.accept") return AcceptLobbyInvite(seq, id);
    if (op == "invite.decline") return DeclineLobbyInvite(seq, id);
    if (op == "join.friend") return JoinFriend(seq, id);
    Reply(seq, "unknown_op");
  }

 private:
  struct Entry {
    EOS_EpicAccountId id = nullptr;
    std::string key;
    std::string name;
    EOS_EFriendsStatus status = EOS_FS_NotFriends;
    EOS_ProductUserId puid = nullptr;
    ssf2t::online::SocialFriend view;
    std::string join_info;
    std::string closed_rooms;
    bool name_asked = false, map_asked = false;
  };

  struct PendingInvite {
    std::string id;
    std::string from_puid;
    std::string lobby;
    std::chrono::steady_clock::time_point arrived;
    bool tournament = false;
  };

  void Reply(int seq, const char* code, const std::string& more = {}) {
    if (seq) output_.push_back("{\"re\":" + std::to_string(seq) + ",\"code\":\"" + code + "\"" + more + "}");
  }

  Entry* Find(const std::string& key) {
    const auto it = entries_.find(key);
    return it == entries_.end() ? nullptr : &it->second;
  }

  // ---- friends, names, presence ----

  void QueryFriends() {
    friends_query_pending_ = true;
    retry_friends_ = std::chrono::steady_clock::now() + 30s;
    EOS_Friends_QueryFriendsOptions options{EOS_FRIENDS_QUERYFRIENDS_API_LATEST, epic_};
    EOS_Friends_QueryFriends(friends_, &options, this, OnFriendsQueried);
  }

  void ReadFriends() {
    EOS_Friends_GetFriendsCountOptions count_options{EOS_FRIENDS_GETFRIENDSCOUNT_API_LATEST, epic_};
    const int32_t count = EOS_Friends_GetFriendsCount(friends_, &count_options);
    std::map<std::string, Entry> next;
    for (int32_t i = 0; i < count; ++i) {
      EOS_Friends_GetFriendAtIndexOptions at{EOS_FRIENDS_GETFRIENDATINDEX_API_LATEST, epic_, i};
      const EOS_EpicAccountId id = EOS_Friends_GetFriendAtIndex(friends_, &at);
      const std::string key = AccountText(id);
      if (key.empty()) continue;
      Entry entry;
      if (const Entry* old = Find(key)) entry = *old;
      entry.id = id;
      entry.key = key;
      EOS_Friends_GetStatusOptions status{EOS_FRIENDS_GETSTATUS_API_LATEST, epic_, id};
      entry.status = EOS_Friends_GetStatus(friends_, &status);
      next[key] = std::move(entry);
    }
    entries_ = std::move(next);
    friends_ok_ = true;
    std::vector<std::string> accounts;
    for (auto& [key, entry] : entries_) {
      if (entry.name.empty() && !entry.name_asked) QueryUser(entry.id);
      if (entry.status == EOS_FS_Friends) QueryPresence(entry);
      if (entry.status == EOS_FS_Friends && !entry.puid && !entry.map_asked) accounts.push_back(key);
    }
    if (!accounts.empty()) MapAccounts(accounts);
  }

  void QueryUser(EOS_EpicAccountId id) {
    if (Entry* entry = Find(AccountText(id))) entry->name_asked = true;
    EOS_UserInfo_QueryUserInfoOptions options{EOS_USERINFO_QUERYUSERINFO_API_LATEST, epic_, id};
    EOS_UserInfo_QueryUserInfo(userinfo_, &options, this, OnUserInfo);
  }

  void ReadUser(EOS_EpicAccountId id) {
    EOS_UserInfo_CopyUserInfoOptions copy{EOS_USERINFO_COPYUSERINFO_API_LATEST, epic_, id};
    EOS_UserInfo* info = nullptr;
    if (EOS_UserInfo_CopyUserInfo(userinfo_, &copy, &info) != EOS_Success || !info) return;
    const std::string name = info->DisplayName ? info->DisplayName : "";
    EOS_UserInfo_Release(info);
    const std::string key = AccountText(id);
    if (key == AccountText(epic_)) {
      if (!name.empty()) self_name_ = name;
    } else if (Entry* entry = Find(key)) {
      entry->name = name;
    }
  }

  void QueryPresence(Entry& entry) {
    EOS_Presence_QueryPresenceOptions options{EOS_PRESENCE_QUERYPRESENCE_API_LATEST, epic_, entry.id};
    EOS_Presence_QueryPresence(presence_, &options, this, OnPresenceQueried);
  }

  void ReadPresence(EOS_EpicAccountId id) {
    Entry* entry = Find(AccountText(id));
    if (!entry) return;
    entry->closed_rooms.clear();
    EOS_Presence_CopyPresenceOptions copy{EOS_PRESENCE_COPYPRESENCE_API_LATEST, epic_, id};
    EOS_Presence_Info* info = nullptr;
    if (EOS_Presence_CopyPresence(presence_, &copy, &info) != EOS_Success || !info) {
      entry->view = {};
      entry->join_info.clear();
      return;
    }
    const bool online = info->Status != EOS_PS_Offline;
    const bool ours = info->ProductId && product_ == info->ProductId;
    std::string rich = info->RichText ? info->RichText : "";
    std::string lobby;
    for (int32_t i = 0; i < info->RecordsCount; ++i) {
      const auto& record = info->Records[i];
      if (!record.Key || !record.Value) continue;
      const std::string_view key(record.Key);
      if (key == kLobbyData) lobby = record.Value;
      if (online && ours && key == kClosedRoomsData) entry->closed_rooms = record.Value;
    }
    EOS_Presence_Info_Release(info);
    entry->view = online ? ssf2t::online::ReadPresenceText(rich, ours) : ssf2t::online::SocialFriend{};
    entry->join_info.clear();
    if (online && ours && entry->view.state == SocialState::kLobby && !entry->view.ranked) {
      char buffer[EOS_PRESENCEMODIFICATION_JOININFO_MAX_LENGTH + 1] = {};
      int32_t size = sizeof(buffer);
      EOS_Presence_GetJoinInfoOptions join{EOS_PRESENCE_GETJOININFO_API_LATEST, epic_, id};
      if (!lobby.empty()) entry->join_info = std::move(lobby);
      else if (EOS_Presence_GetJoinInfo(presence_, &join, buffer, &size) == EOS_Success) entry->join_info = buffer;
    }
    entry->view.joinable = !entry->join_info.empty();
  }

  void MapAccounts(const std::vector<std::string>& accounts) {
    std::vector<const char*> pointers;
    for (const auto& account : accounts) {
      pointers.push_back(account.c_str());
      if (Entry* entry = Find(account)) entry->map_asked = true;
    }
    EOS_Connect_QueryExternalAccountMappingsOptions options{EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_API_LATEST, puid_,
                                                            EOS_EAT_EPIC, pointers.data(),
                                                            static_cast<uint32_t>(pointers.size())};
    EOS_Connect_QueryExternalAccountMappings(connect_, &options, this, OnMapped);
  }

  void ReadMappings() {
    for (auto& [key, entry] : entries_) {
      if (entry.puid) continue;
      EOS_Connect_GetExternalAccountMappingsOptions options{EOS_CONNECT_GETEXTERNALACCOUNTMAPPINGS_API_LATEST, puid_,
                                                            EOS_EAT_EPIC, key.c_str()};
      entry.puid = EOS_Connect_GetExternalAccountMapping(connect_, &options);
    }
  }

  ssf2t::online::SocialSnapshot Snapshot() {
    ssf2t::online::SocialSnapshot snapshot;
    snapshot.ready = ready();
    snapshot.self_name = self_name_;
    for (const auto& [key, entry] : entries_) {
      const std::string name = entry.name.empty() ? "Epic player" : entry.name;
      if (entry.status == EOS_FS_Friends) {
        ssf2t::online::SocialFriend f = entry.view;
        f.id = key;
        f.name = name;
        snapshot.friends.push_back(std::move(f));
      } else if (entry.status == EOS_FS_InviteReceived) {
        snapshot.incoming.push_back({key, name});
      } else if (entry.status == EOS_FS_InviteSent) {
        snapshot.outgoing.push_back({key, name});
      }
    }
    std::sort(snapshot.friends.begin(), snapshot.friends.end(), [](const auto& a, const auto& b) {
      const bool a_on = a.state != SocialState::kOffline, b_on = b.state != SocialState::kOffline;
      return a_on != b_on ? a_on : a.name < b.name;
    });
    for (const PendingInvite& invite : invites_) {
      for (const auto& [key, entry] : entries_) {
        if (entry.status == EOS_FS_Friends && entry.puid && ProductText(entry.puid) == invite.from_puid) {
          snapshot.invites.push_back({invite.id, key, entry.name.empty() ? "Epic player" : entry.name, invite.tournament});
          break;
        }
      }
    }
    return snapshot;
  }

  // ---- own presence ----

  void PublishPresence() {
    if (!epic_ || privacy_ == Privacy::kOff) return;
    EOS_Presence_CreatePresenceModificationOptions create{EOS_PRESENCE_CREATEPRESENCEMODIFICATION_API_LATEST, epic_};
    EOS_HPresenceModification modification = nullptr;
    if (EOS_Presence_CreatePresenceModification(presence_, &create, &modification) != EOS_Success || !modification) return;
    EOS_PresenceModification_SetStatusOptions status{EOS_PRESENCEMODIFICATION_SETSTATUS_API_LATEST, EOS_PS_Online};
    EOS_PresenceModification_SetStatus(modification, &status);
    const std::string text = ssf2t::online::PresenceText(
        privacy_ == Privacy::kFull ? activity_.state : SocialState::kOnline, activity_.ranked);
    EOS_PresenceModification_SetRawRichTextOptions rich{EOS_PRESENCEMODIFICATION_SETRAWRICHTEXT_API_LATEST, text.c_str()};
    EOS_PresenceModification_SetRawRichText(modification, &rich);
    const bool joinable = privacy_ == Privacy::kFull && !activity_.join_info.empty() && !activity_.ranked;
    // F6 reads the same lobby ID through a game-specific presence record when EOS manages official Join and Invite.
    if (joinable) {
      const EOS_Presence_DataRecord record{EOS_PRESENCE_DATARECORD_API_LATEST, kLobbyData, activity_.join_info.c_str()};
      const EOS_PresenceModification_SetDataOptions data{EOS_PRESENCEMODIFICATION_SETDATA_API_LATEST, 1, &record};
      EOS_PresenceModification_SetData(modification, &data);
    } else {
      const EOS_PresenceModification_DataRecordId record{EOS_PRESENCEMODIFICATION_DATARECORDID_API_LATEST, kLobbyData};
      const EOS_PresenceModification_DeleteDataOptions data{EOS_PRESENCEMODIFICATION_DELETEDATA_API_LATEST, 1, &record};
      EOS_PresenceModification_DeleteData(modification, &data);
    }
    if (!closed_rooms_.empty()) {
      std::string closed = " ";
      for (const auto& token : closed_rooms_) closed += token + ' ';
      const EOS_Presence_DataRecord record{EOS_PRESENCE_DATARECORD_API_LATEST, kClosedRoomsData, closed.c_str()};
      const EOS_PresenceModification_SetDataOptions data{EOS_PRESENCEMODIFICATION_SETDATA_API_LATEST, 1, &record};
      EOS_PresenceModification_SetData(modification, &data);
    }
    if (!activity_.lobby_presence) {
      const EOS_PresenceModification_SetJoinInfoOptions join{EOS_PRESENCEMODIFICATION_SETJOININFO_API_LATEST,
                                                            joinable ? activity_.join_info.c_str() : nullptr};
      EOS_PresenceModification_SetJoinInfo(modification, &join);
    }
    EOS_Presence_SetPresenceOptions set{EOS_PRESENCE_SETPRESENCE_API_LATEST, epic_, modification};
    EOS_Presence_SetPresence(presence_, &set, this, OnPresenceSet);
    EOS_PresenceModification_Release(modification);
  }

  // ---- requests ----

  void LookupPlayer(int seq, const std::string& name, bool send_request) {
    if (!userinfo_) return Reply(seq, "unavailable");
    if (name.empty() || name.size() > EOS_USERINFO_MAX_DISPLAYNAME_UTF8_LENGTH) return Reply(seq, "not_found");
    const auto now = std::chrono::steady_clock::now();
    if (lookup_pending_ || now < next_lookup_) return Reply(seq, "lookup_busy");
    lookup_pending_ = true;
    next_lookup_ = now + 1s;
    auto* call = new Call{this, seq, name, send_request};
    EOS_UserInfo_QueryUserInfoByDisplayNameOptions options{EOS_USERINFO_QUERYUSERINFOBYDISPLAYNAME_API_LATEST, epic_,
                                                           call->text.c_str()};
    EOS_UserInfo_QueryUserInfoByDisplayName(userinfo_, &options, call, OnFoundByName);
  }

  void AnswerFriend(int seq, const std::string& id, bool accept) {
    Entry* entry = Find(id);
    if (!entry || entry->status != EOS_FS_InviteReceived) return Reply(seq, "not_found");
    auto* call = new Call{this, seq, {}};
    if (accept) {
      EOS_Friends_AcceptInviteOptions options{EOS_FRIENDS_ACCEPTINVITE_API_LATEST, epic_, entry->id};
      EOS_Friends_AcceptInvite(friends_, &options, call, OnFriendAnswered);
    } else {
      EOS_Friends_RejectInviteOptions options{EOS_FRIENDS_REJECTINVITE_API_LATEST, epic_, entry->id};
      EOS_Friends_RejectInvite(friends_, &options, call, OnFriendAnswered);
    }
  }

  void SendLobbyInvite(int seq, const std::string& id) {
    Entry* entry = Find(id);
    if (!entry || entry->status != EOS_FS_Friends) return Reply(seq, "not_found");
    if (activity_.lobby_id.empty() || activity_.state != SocialState::kLobby) return Reply(seq, "no_lobby");
    if (!entry->puid) {
      ReadMappings();
      if (!entry->puid) return Reply(seq, "unavailable");
    }
    if (hooks_.can_invite && !hooks_.can_invite(activity_.lobby_id, entry->puid)) return Reply(seq, "unavailable");
    auto* call = new Call{this, seq, {}};
    EOS_Lobby_SendInviteOptions options{EOS_LOBBY_SENDINVITE_API_LATEST, activity_.lobby_id.c_str(), puid_, entry->puid};
    EOS_Lobby_SendInvite(lobby_, &options, call, OnInviteSent);
  }

  void AcceptLobbyInvite(int seq, const std::string& id) {
    if (!hooks_.accept_invite || std::none_of(invites_.begin(), invites_.end(),
                       [&](const PendingInvite& i) { return i.id == id; })) return Reply(seq, "not_found");
    ForgetLobbyInvite(id);
    const std::string ad = hooks_.accept_invite(id);
    if (ad.empty()) return Reply(seq, "expired");
    Reply(seq, "ok", ",\"ad\":" + ad);
  }

  void DeclineLobbyInvite(int seq, const std::string& id) {
    const auto it = std::find_if(invites_.begin(), invites_.end(), [&](const PendingInvite& i) { return i.id == id; });
    if (it == invites_.end()) return Reply(seq, "not_found");
    ForgetLobbyInvite(id);
    RejectLobbyInvite(id);
    Reply(seq, "ok");
  }

  void JoinFriend(int seq, const std::string& id) {
    Entry* entry = Find(id);
    if (!entry || !entry->view.joinable || entry->join_info.empty() || !hooks_.join_lobby) return Reply(seq, "unavailable");
    const std::string lobby = entry->join_info;
    const std::string ad = hooks_.join_lobby(lobby);
    if (ad.empty()) return Reply(seq, "expired");
    Reply(seq, "ok", ",\"ad\":" + ad);
  }

  void RejectLobbyInvite(const std::string& id) {
    const EOS_Lobby_RejectInviteOptions options{EOS_LOBBY_REJECTINVITE_API_LATEST, id.c_str(), puid_};
    EOS_Lobby_RejectInvite(lobby_, &options, nullptr, OnInviteRejected);
  }

  // An invite from someone who is not a friend is refused without a word; one from a friend not mapped yet waits a while.
  void ExpireInvites(std::chrono::steady_clock::time_point now) {
    std::vector<std::string> rejected;
    std::erase_if(retired_invites_, [&](const auto& item) { return now - item.second > 10min; });
    for (auto it = invites_.begin(); it != invites_.end();) {
      const auto sender = std::find_if(entries_.begin(), entries_.end(), [&](const auto& pair) {
        return pair.second.status == EOS_FS_Friends && pair.second.puid && ProductText(pair.second.puid) == it->from_puid;
      });
      const bool known = sender != entries_.end();
      const bool cancelled = known && !sender->second.closed_rooms.empty() && !it->lobby.empty() && hooks_.room_token &&
                             sender->second.closed_rooms.find(' ' + hooks_.room_token(it->lobby) + ' ') !=
                                 std::string::npos;
      if (cancelled || (!known && now - it->arrived > 60s) || now - it->arrived > 10min) {
        if (!cancelled) rejected.push_back(it->id);
        retired_invites_.try_emplace(it->id, now);
        it = invites_.erase(it);
      } else {
        ++it;
      }
    }
    // The SDK can notify the rejection inline, after the local invite was removed.
    for (const auto& id : rejected) RejectLobbyInvite(id);
  }

  // ---- callbacks ----

  struct Call {
    Service* self;
    int seq;
    std::string text;
    bool send_request = false;
  };

  static void EOS_CALL OnFriendsQueried(const EOS_Friends_QueryFriendsCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    self.friends_query_pending_ = false;
    if (info->ResultCode == EOS_Success) self.ReadFriends();
    else self.log_(std::string("social friends query failed code=") + std::to_string(int(info->ResultCode)));
  }
  static void EOS_CALL OnFriendsUpdate(const EOS_Friends_OnFriendsUpdateInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (self.friends_ok_) self.ReadFriends();
  }
  static void EOS_CALL OnPresenceChanged(const EOS_Presence_PresenceChangedCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (Entry* entry = self.Find(AccountText(info->PresenceUserId))) self.QueryPresence(*entry);
  }
  static void EOS_CALL OnUserInfo(const EOS_UserInfo_QueryUserInfoCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->ResultCode == EOS_Success) self.ReadUser(info->TargetUserId);
  }
  static void EOS_CALL OnPresenceQueried(const EOS_Presence_QueryPresenceCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->ResultCode == EOS_Success) self.ReadPresence(info->TargetUserId);
  }
  static void EOS_CALL OnMapped(const EOS_Connect_QueryExternalAccountMappingsCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->ResultCode == EOS_Success) self.ReadMappings();
  }
  static void EOS_CALL OnPresenceSet(const EOS_Presence_SetPresenceCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->ResultCode != EOS_Success) self.log_(std::string("social presence update failed code=") + std::to_string(int(info->ResultCode)));
  }
  static void EOS_CALL OnFoundByName(const EOS_UserInfo_QueryUserInfoByDisplayNameCallbackInfo* info) {
    std::unique_ptr<Call> call(static_cast<Call*>(info->ClientData));
    Service& self = *call->self;
    self.lookup_pending_ = false;
    if (info->ResultCode == EOS_TooManyRequests) return self.Reply(call->seq, "lookup_busy");
    if (info->ResultCode == EOS_NotFound) return self.Reply(call->seq, "not_found");
    if (info->ResultCode != EOS_Success || !info->TargetUserId) return self.Reply(call->seq, "lookup_failed");
    if (info->TargetUserId == self.epic_) return self.Reply(call->seq, "self");
    if (!call->send_request) return self.Reply(call->seq, "player_found");
    auto* next = new Call{call->self, call->seq, {}};
    EOS_Friends_SendInviteOptions options{EOS_FRIENDS_SENDINVITE_API_LATEST, self.epic_, info->TargetUserId};
    EOS_Friends_SendInvite(self.friends_, &options, next, OnFriendAnswered);
  }
  static void EOS_CALL OnFriendAnswered(const EOS_Friends_SendInviteCallbackInfo* info) { Finished(info->ClientData, info->ResultCode); }
  static void EOS_CALL OnFriendAnswered(const EOS_Friends_AcceptInviteCallbackInfo* info) { Finished(info->ClientData, info->ResultCode); }
  static void EOS_CALL OnFriendAnswered(const EOS_Friends_RejectInviteCallbackInfo* info) { Finished(info->ClientData, info->ResultCode); }
  static void EOS_CALL OnInviteSent(const EOS_Lobby_SendInviteCallbackInfo* info) { Finished(info->ClientData, info->ResultCode); }
  static void EOS_CALL OnInviteRejected(const EOS_Lobby_RejectInviteCallbackInfo*) {}
  void ReadInviteRoom(PendingInvite& invite) {
    const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions options{
        EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST, invite.id.c_str()};
    EOS_HLobbyDetails details = nullptr;
    if (EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &options, &details) != EOS_Success || !details) return;
    const EOS_LobbyDetails_CopyInfoOptions copy{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    if (EOS_LobbyDetails_CopyInfo(details, &copy, &info) == EOS_Success && info) {
      if (info->LobbyId) invite.lobby = info->LobbyId;
      EOS_LobbyDetails_Info_Release(info);
    }
    invite.tournament = hooks_.tournament_invite && hooks_.tournament_invite(details);
    EOS_LobbyDetails_Release(details);
  }

  static void EOS_CALL OnInviteReceived(const EOS_Lobby_LobbyInviteReceivedCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->LocalUserId != self.puid_ || !info->InviteId || !*info->InviteId ||
        self.retired_invites_.contains(info->InviteId) ||
        std::any_of(self.invites_.begin(), self.invites_.end(), [&](const auto& i) { return i.id == info->InviteId; }))
      return;
    auto& invite = self.invites_.emplace_back(
        PendingInvite{info->InviteId, ProductText(info->TargetUserId), {}, std::chrono::steady_clock::now()});
    self.ReadInviteRoom(invite);
  }

  static void EOS_CALL OnInviteRejectedNotification(const EOS_Lobby_LobbyInviteRejectedCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    if (info->LocalUserId == self.puid_ && info->InviteId) self.ForgetLobbyInvite(info->InviteId);
  }

  static void EOS_CALL OnInvitesQueried(const EOS_Lobby_QueryInvitesCallbackInfo* info) {
    auto& self = *static_cast<Service*>(info->ClientData);
    self.invite_query_pending_ = false;
    if (info->ResultCode != EOS_Success) return;

    const EOS_Lobby_GetInviteCountOptions count{EOS_LOBBY_GETINVITECOUNT_API_LATEST, self.puid_};
    const uint32_t size = EOS_Lobby_GetInviteCount(self.lobby_, &count);
    std::set<std::string> active;
    for (uint32_t index = 0; index < size; ++index) {
      const EOS_Lobby_GetInviteIdByIndexOptions options{EOS_LOBBY_GETINVITEIDBYINDEX_API_LATEST, self.puid_, index};
      char id[EOS_LOBBY_INVITEID_MAX_LENGTH + 1]{};
      int32_t length = sizeof(id);
      if (EOS_Lobby_GetInviteIdByIndex(self.lobby_, &options, id, &length) != EOS_Success) return;
      active.insert(id);
    }
    const auto now = std::chrono::steady_clock::now();
    for (auto it = self.invites_.begin(); it != self.invites_.end();) {
      // A callback received during the refresh may be newer than the query result.
      if (it->arrived >= self.invite_query_started_ || active.contains(it->id)) {
        if (it->lobby.empty()) self.ReadInviteRoom(*it);
        ++it;
      } else {
        self.retired_invites_.try_emplace(it->id, now);
        it = self.invites_.erase(it);
      }
    }
  }

  static void Finished(void* data, EOS_EResult result) {
    std::unique_ptr<Call> call(static_cast<Call*>(data));
    Service& self = *call->self;
    self.Reply(call->seq, result == EOS_Success ? "ok" : result == EOS_NotFound ? "not_found" : "error");
  }

  EOS_HFriends friends_{};
  static constexpr char kLobbyData[] = "ssf2t_lobby";
  EOS_HPresence presence_{};
  EOS_HUserInfo userinfo_{};
  EOS_HConnect connect_{};
  EOS_HLobby lobby_{};
  EOS_EpicAccountId epic_ = nullptr;
  EOS_ProductUserId puid_ = nullptr;
  std::string product_;
  Privacy privacy_ = Privacy::kFull;
  bool can_manage_ = false;  // signed in with the friends-management permission: requests can be sent and answered
  std::function<void(const std::string&)> log_;
  Hooks hooks_;
  EOS_NotificationId friends_notify_ = EOS_INVALID_NOTIFICATIONID, presence_notify_ = EOS_INVALID_NOTIFICATIONID,
                     invite_notify_ = EOS_INVALID_NOTIFICATIONID;
  std::map<std::string, Entry> entries_;
  EOS_NotificationId invite_rejected_notify_ = EOS_INVALID_NOTIFICATIONID;
  std::vector<PendingInvite> invites_;
  std::map<std::string, std::chrono::steady_clock::time_point> retired_invites_;
  static constexpr char kClosedRoomsData[] = "SSF2TClosedInviteRooms";
  std::string owned_match_, owned_tournament_;
  std::vector<std::string> closed_rooms_;
  bool presence_dirty_ = false;
  std::chrono::steady_clock::time_point invite_query_started_{}, next_invite_query_{};
  bool invite_query_pending_ = false;
  std::vector<std::string> output_;
  std::string self_name_, last_snapshot_;
  Activity activity_;
  uint32_t revision_ = 0;
  bool friends_ok_ = false;
  bool friends_query_pending_ = false, lookup_pending_ = false;
  std::chrono::steady_clock::time_point retry_friends_{}, next_presence_{}, next_lookup_{};
};

}  // namespace social
