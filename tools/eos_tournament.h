#pragma once

#include <eos_lobby.h>
#include <eos_connect.h>
#include <eos_ui.h>

#include <chrono>
#include <cstdlib>
#include <map>
#include <memory>
#include <utility>

#include "online/eos_menu_link.h"
#include "online/tournament_wire.h"

namespace ssf2t::tournament {

using enum EOS_EResult;
using enum EOS_ELobbyPermissionLevel;
using enum EOS_ELobbyAttributeVisibility;
using enum EOS_ELobbyAttributeType;

struct DetailsDeleter {
  void operator()(EOS_HLobbyDetails details) const { EOS_LobbyDetails_Release(details); }
};
using Details = std::unique_ptr<std::remove_pointer_t<EOS_HLobbyDetails>, DetailsDeleter>;

inline std::string ProductId(EOS_ProductUserId user) {
  if (!user) return {};
  char text[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
  int length = sizeof(text);
  return EOS_ProductUserId_ToString(user, text, &length) == EOS_Success ? text : "";
}

inline std::string Attribute(EOS_HLobbyDetails details, const char* key, EOS_ProductUserId member = nullptr) {
  EOS_Lobby_Attribute* attribute = nullptr;
  EOS_EResult result;
  if (member) {
    const EOS_LobbyDetails_CopyMemberAttributeByKeyOptions options{
        EOS_LOBBYDETAILS_COPYMEMBERATTRIBUTEBYKEY_API_LATEST, member, key};
    result = EOS_LobbyDetails_CopyMemberAttributeByKey(details, &options, &attribute);
  } else {
    const EOS_LobbyDetails_CopyAttributeByKeyOptions options{EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, key};
    result = EOS_LobbyDetails_CopyAttributeByKey(details, &options, &attribute);
  }
  if (result != EOS_Success || !attribute) return {};
  const auto* data = attribute->Data;
  const std::string text = data && data->ValueType == EOS_AT_STRING && data->Value.AsUtf8 ? data->Value.AsUtf8 : "";
  EOS_Lobby_Attribute_Release(attribute);
  return text;
}

struct LobbyInfo {
  std::string id;
  std::string bucket;
  EOS_ProductUserId owner = nullptr;
  int seats = 0;
  EOS_ELobbyPermissionLevel permissions = EOS_LPL_INVITEONLY;
};

inline LobbyInfo GetLobbyInfo(EOS_HLobbyDetails details) {
  if (!details) return {};
  const EOS_LobbyDetails_CopyInfoOptions copy{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
  EOS_LobbyDetails_Info* info = nullptr;
  if (EOS_LobbyDetails_CopyInfo(details, &copy, &info) != EOS_Success || !info) return {};
  LobbyInfo out{info->LobbyId ? info->LobbyId : "", info->BucketId ? info->BucketId : "", info->LobbyOwnerUserId,
                int(info->MaxMembers), info->PermissionLevel};
  EOS_LobbyDetails_Info_Release(info);
  return out;
}

struct Pair {
  int series;
  int attempt;
  int game;
  bool first;
  EOS_ProductUserId peer;
  bool both_ready;
  std::string token;
};

class Lobby {
 public:
  using Clock = std::chrono::steady_clock;

  void Configure(EOS_HLobby service, EOS_ProductUserId local, std::string bucket, bool presence) {
    service_ = service;
    local_ = local;
    bucket_ = std::move(bucket) + "-tournament-v1";
    presence_ = presence;
  }

  bool enabled() const { return service_ != nullptr; }
  const std::string& id() const { return id_; }
  std::string FightBucket() const { return bucket_ + "-fight"; }
  bool Owns(const LobbyInfo& info) const {
    return service_ && !info.id.empty() && info.bucket == bucket_ && Rules{info.seats, 2}.Pilot() &&
           info.permissions == EOS_LPL_INVITEONLY;
  }
  bool owns_room() const { return owner_ && !id_.empty(); }
  bool CanInvite() const { return owns_room() && (!bracket_ || bracket_->champion() == kNoSeat); }
  bool CanInvite(EOS_ProductUserId player) const {
    return CanInvite() && (!bracket_ || (bracket_->NextFor(Seat(player)) >= 0 && !members_.contains(ProductId(player))));
  }

  std::optional<Pair> Opponent() const {
    if (!bracket_) return {};
    const int local = Seat(local_);
    const int id = bracket_->NextFor(local);
    if (id < 0) return {};
    const auto& series = bracket_->matches()[id];
    if (series.phase != Phase::kReady) return {};
    const int other = series.seats[series.seats[0] == local ? 1 : 0];
    const auto it = members_.find(roster_[other]);
    if (it == members_.end()) return {};
    const std::string ready = SlotKey(id, series.attempt);
    const auto me = members_.find(roster_[local]);
    const bool both_ready = me != members_.end() && me->second.ready == ready && it->second.ready == ready;
    return Pair{id, series.attempt, series.game, series.seats[0] == local, it->second.user, both_ready,
                id_ + ':' + ready};
  }

  bool Join(Details details, EOS_UI_EventId event = EOS_UI_EVENTID_INVALID) {
    const auto info = GetLobbyInfo(details.get());
    if (!Owns(info) || operation_ || !id_.empty()) return false;
    const std::string bracket = Attribute(details.get(), "tour_bracket");
    if (!bracket.empty() && !ParseRoster(Attribute(details.get(), "tour_roster"), info.seats).contains(ProductId(local_)))
      return false;
    capacity_ = info.seats;
    EOS_Lobby_JoinLobbyOptions join{};
    join.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
    join.LobbyDetailsHandle = details.get();
    join.LocalUserId = local_;
    join.bPresenceEnabled = presence_ ? EOS_TRUE : EOS_FALSE;
    overlay_event_ = event;
    operation_ = true;
    join_details_ = std::move(details);
    EOS_Lobby_JoinLobby(service_, &join, this, OnJoin);
    return true;
  }

  std::optional<std::pair<EOS_UI_EventId, EOS_EResult>> TakeOverlayCompletion() {
    return std::exchange(overlay_completion_, {});
  }

  void Command(std::string_view command, bool fight_busy) {
    if (operation_) return;
    if (command == "create 4" || command == "create 8") {
      if (id_.empty() && !fight_busy) Create(command.back() - '0');
      return;
    }
    if (id_.empty()) return;
    if (command == "leave") {
      if (!fight_busy && (!bracket_ || bracket_->champion() >= 0 || bracket_->NextFor(Seat(local_)) < 0 ||
                         bracket_->dropped(Seat(local_)))) Close();
      else notice_ = "withdraw_before_leave";
      return;
    }
    if (command == "start" && owner_ && !bracket_) {
      if (int(members_.size()) != capacity_) {
        notice_ = "need_players";
      } else {
        roster_.clear();
        for (const auto& [id, member] : members_) roster_.push_back(id);
        bracket_ = Bracket::Start({capacity_, 2});
        published_revision_ = 0;
      }
      return;
    }
    if (command == "ready" && !fight_busy) {
      if (const auto pair = Opponent()) pending_member_["tour_ready"] = SlotKey(pair->series, pair->attempt);
      return;
    }
    if (command == "withdraw" && bracket_) {
      if (owner_) bracket_->Withdraw(Seat(local_));
      else pending_member_["tour_withdraw"] = "1";
      return;
    }
    if (!owner_ || !bracket_) return;
    Integers reader{command.substr(command.find(' ') == command.npos ? command.size() : command.find(' ') + 1)};
    const auto n = reader.Read();
    if (!n || !reader.rest.empty()) return;
    if (command.starts_with("retry ")) bracket_->Retry(*n);
    if (command.starts_with("forfeit ")) {
      if (!members_.contains(SeatId(*n))) bracket_->Withdraw(*n);
      else notice_ = "player_still_connected";
    }
  }

  bool SeriesClosed(const Pair& pair) const {
    if (!bracket_ || pair.series >= int(bracket_->matches().size())) return true;
    const auto& series = bracket_->matches()[pair.series];
    return series.attempt != pair.attempt || series.phase != Phase::kReady;
  }

  void ReportOutcome(const Pair& room, int number, Verdict outcome) {
    if (id_.empty() || !bracket_ || number < 0 || room.series >= int(bracket_->matches().size())) return;
    const auto& current = bracket_->matches()[room.series];
    if (current.attempt != room.attempt || current.phase != Phase::kReady ||
        room.game + number < current.game || room.game + number > current.game + 1) return;
    const auto wire = EncodeReport({room.series, room.attempt, room.game + number, outcome});
    if (room.game + number == current.game) pending_member_["tour_vote"] = wire;
    else next_report_ = wire;
  }

  void Close() {
    if (id_.empty() || operation_) return;
    operation_ = true;
    if (owner_) {
      const EOS_Lobby_DestroyLobbyOptions destroy{EOS_LOBBY_DESTROYLOBBY_API_LATEST, local_, id_.c_str()};
      EOS_Lobby_DestroyLobby(service_, &destroy, this, OnClose<EOS_Lobby_DestroyLobbyCallbackInfo>);
    } else {
      const EOS_Lobby_LeaveLobbyOptions leave{EOS_LOBBY_LEAVELOBBY_API_LATEST, local_, id_.c_str()};
      EOS_Lobby_LeaveLobby(service_, &leave, this, OnClose<EOS_Lobby_LeaveLobbyCallbackInfo>);
    }
  }

  void Pump(const online::EosMenuMailbox& mailbox, bool fight_busy, bool return_to_bracket, const std::string& name, Clock::time_point now) {
    if (!service_ || now < next_poll_) return;
    next_poll_ = now + std::chrono::milliseconds(250);
    std::string request;
    for (int n = 0; n < 8 && mailbox.Take("tournament-request", request, received_); ++n) Command(request, fight_busy);
    if (!id_.empty() && !operation_) {
      Read();
      if (!id_.empty()) {
        if (!name.empty() && last_name_ != name) pending_member_["tour_name"] = name;
        if (!next_report_.empty() && bracket_) {
          const auto report = DecodeReport(next_report_);
          if (!report || report->series >= int(bracket_->matches().size()) || bracket_->matches()[report->series].attempt != report->attempt ||
              bracket_->matches()[report->series].phase != Phase::kReady ||
              bracket_->matches()[report->series].game > report->game) next_report_.clear();
          else if (bracket_->matches()[report->series].game == report->game)
            pending_member_["tour_vote"] = std::exchange(next_report_, {});
        }
        Publish(now);
      }
    }
    auto view = Snapshot(fight_busy);
    view.return_to_bracket = return_to_bracket;
    const auto state = EncodeView(view);
    if (state != last_view_ && mailbox.Send("tournament-event", state, sent_)) last_view_ = state;
  }

 private:
  struct Member {
    EOS_ProductUserId user = nullptr;
    std::string name;
    std::string ready;
    std::string vote;
    bool withdrew = false;
  };

  static std::string SlotKey(int series, int attempt) { return std::to_string(series) + ':' + std::to_string(attempt); }

  static std::map<std::string, int> ParseRoster(std::string_view wire, int count) {
    std::map<std::string, int> entries;
    for (int i = 0; i < count; ++i) {
      const size_t space = wire.find(' ');
      const auto value = wire.substr(0, space);
      if (value.size() != EOS_PRODUCTUSERID_MAX_LENGTH || value.find_first_not_of("0123456789abcdefABCDEF") != value.npos ||
          !entries.emplace(value, i).second) return {};
      wire = space == wire.npos ? std::string_view{} : wire.substr(space + 1);
    }
    return wire.empty() ? entries : std::map<std::string, int>{};
  }

  std::string EncodeRoster() const {
    std::string out;
    for (const auto& seat : roster_) {
      if (!out.empty()) out += ' ';
      out += seat;
    }
    return out;
  }

  const std::string& SeatId(int seat) const {
    static const std::string empty;
    return seat >= 0 && seat < int(roster_.size()) ? roster_[seat] : empty;
  }

  int Seat(EOS_ProductUserId user) const {
    const std::string id = ProductId(user);
    const auto it = std::find(roster_.begin(), roster_.end(), id);
    return it == roster_.end() ? kNoSeat : int(it - roster_.begin());
  }

  void Create(int seats) {
    capacity_ = seats;
    operation_ = true;
    EOS_Lobby_CreateLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    options.LocalUserId = local_;
    options.MaxLobbyMembers = seats;
    options.PermissionLevel = EOS_LPL_INVITEONLY;
    options.bDisableHostMigration = EOS_TRUE;
    options.bAllowInvites = EOS_TRUE;
    options.bPresenceEnabled = presence_ ? EOS_TRUE : EOS_FALSE;
    options.BucketId = bucket_.c_str();
    EOS_Lobby_CreateLobby(service_, &options, this, OnCreate);
  }

  static void EOS_CALL OnCreate(const EOS_Lobby_CreateLobbyCallbackInfo* info) {
    auto& self = *static_cast<Lobby*>(info->ClientData);
    self.FinishEntry(info->ResultCode, info->LobbyId, true);
  }

  static void EOS_CALL OnJoin(const EOS_Lobby_JoinLobbyCallbackInfo* info) {
    auto& self = *static_cast<Lobby*>(info->ClientData);
    self.FinishEntry(info->ResultCode, info->LobbyId, false);
    self.join_details_.reset();
    if (self.overlay_event_ != EOS_UI_EVENTID_INVALID)
      self.overlay_completion_ = std::pair{std::exchange(self.overlay_event_, EOS_UI_EVENTID_INVALID), info->ResultCode};
  }

  void FinishEntry(EOS_EResult result, const char* id, bool owner) {
    operation_ = false;
    if (result == EOS_Success && id) {
      id_ = id;
      owner_ = owner;
      notice_.clear();
    } else {
      capacity_ = 0;
      notice_ = "lobby_error";
    }
  }

  template <class Info>
  static void EOS_CALL OnClose(const Info* info) {
    auto& self = *static_cast<Lobby*>(info->ClientData);
    self.operation_ = false;
    if (info->ResultCode == EOS_Success || info->ResultCode == EOS_NotFound) self.Clear();
    else self.notice_ = "lobby_error";
  }

  void Clear() {
    id_.clear();
    owner_ = false;
    capacity_ = 0;
    misses_ = 0;
    roster_.clear();
    members_.clear();
    names_.clear();
    bracket_.reset();
    pending_member_.clear();
    last_name_.clear();
    next_report_.clear();
    published_revision_ = 0;
    notice_ = "lobby_closed";
  }

  void Read() {
    const EOS_Lobby_CopyLobbyDetailsHandleOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST, id_.c_str(), local_};
    EOS_HLobbyDetails raw = nullptr;
    const auto found = EOS_Lobby_CopyLobbyDetailsHandle(service_, &copy, &raw);
    if (found != EOS_Success || !raw) {
      if (found == EOS_NotFound && ++misses_ >= 4) Clear();
      return;
    }
    Details details(raw);
    misses_ = 0;
    const EOS_LobbyDetails_GetMemberCountOptions count_options{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
    const auto count = EOS_LobbyDetails_GetMemberCount(raw, &count_options);
    if (count > unsigned(capacity_)) return;
    std::map<std::string, Member> members;
    for (uint32_t i = 0; i < count; ++i) {
      const EOS_LobbyDetails_GetMemberByIndexOptions options{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, i};
      const auto member = EOS_LobbyDetails_GetMemberByIndex(raw, &options);
      if (const auto id = ProductId(member); !id.empty())
        members.emplace(id, Member{member, Attribute(raw, "tour_name", member), Attribute(raw, "tour_ready", member),
                                   Attribute(raw, "tour_vote", member), Attribute(raw, "tour_withdraw", member) == "1"});
      if (const auto id = ProductId(member); !id.empty()) {
        const auto& name = members.at(id).name;
        if (!name.empty()) names_[id] = name;
      }
    }
    if (!members.contains(ProductId(local_))) return;
    members_ = std::move(members);
    if (!owner_) {
      const auto state = Bracket::Decode(Attribute(raw, "tour_bracket"));
      if (!state || !state->rules().Pilot() || state->rules().seats != capacity_ ||
          (bracket_ && state->revision() <= bracket_->revision())) return;
      if (roster_.empty()) {
        const auto roster = ParseRoster(Attribute(raw, "tour_roster"), capacity_);
        if (int(roster.size()) != capacity_) return;
        roster_.resize(capacity_);
        for (const auto& [id, seat] : roster) roster_[seat] = id;
      }
      bracket_ = std::move(state);
      return;
    }
    if (!bracket_) return;
    for (int seat = 0; seat < int(roster_.size()); ++seat) {
      const auto found = members_.find(roster_[seat]);
      if (found == members_.end()) {
        bracket_->Interrupt(seat);
        continue;
      }
      const auto& member = found->second;
      if (member.withdrew) bracket_->Withdraw(seat);
      else if (const auto report = DecodeReport(member.vote)) bracket_->Vote(seat, *report);
    }
  }

  bool Add(EOS_HLobbyModification modification, const char* key, const std::string& value, bool member) {
    if (std::string_view(key).size() > EOS_LOBBYMODIFICATION_MAX_ATTRIBUTE_LENGTH || value.size() > 1000) return false;
    EOS_Lobby_AttributeData data{};
    data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    data.Key = key;
    data.ValueType = EOS_AT_STRING;
    data.Value.AsUtf8 = value.c_str();
    if (member) {
      const EOS_LobbyModification_AddMemberAttributeOptions add{
          EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST, &data, EOS_LAT_PUBLIC};
      return EOS_LobbyModification_AddMemberAttribute(modification, &add) == EOS_Success;
    }
    const EOS_LobbyModification_AddAttributeOptions add{
        EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST, &data, EOS_LAT_PUBLIC};
    return EOS_LobbyModification_AddAttribute(modification, &add) == EOS_Success;
  }

  void Publish(Clock::time_point now) {
    if (updating_ || now < update_after_) return;
    const bool publish_bracket = owner_ && bracket_ && published_revision_ != bracket_->revision();
    if (!publish_bracket && pending_member_.empty()) return;
    const EOS_Lobby_UpdateLobbyModificationOptions options{EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST, local_, id_.c_str()};
    EOS_HLobbyModification modification = nullptr;
    if (EOS_Lobby_UpdateLobbyModification(service_, &options, &modification) != EOS_Success || !modification) return;
    bool ok = true;
    if (publish_bracket) {
      ok = Add(modification, "tour_roster", EncodeRoster(), false) &&
           Add(modification, "tour_bracket", bracket_->Encode(), false);
    }
    for (const auto& [key, value] : pending_member_) ok = Add(modification, key.c_str(), value, true) && ok;
    if (ok) {
      updating_ = true;
      publishing_room_ = id_;
      publishing_revision_ = publish_bracket ? bracket_->revision() : 0;
      publishing_member_ = pending_member_;
      const EOS_Lobby_UpdateLobbyOptions update{EOS_LOBBY_UPDATELOBBY_API_LATEST, modification};
      EOS_Lobby_UpdateLobby(service_, &update, this, OnPublished);
    }
    EOS_LobbyModification_Release(modification);
    update_after_ = now + std::chrono::milliseconds(700);
  }

  static void EOS_CALL OnPublished(const EOS_Lobby_UpdateLobbyCallbackInfo* info) {
    auto& self = *static_cast<Lobby*>(info->ClientData);
    self.updating_ = false;
    if (self.id_ != self.publishing_room_) return;
    if (info->ResultCode != EOS_Success) {
      self.notice_ = "update_retry";
      return;
    }
    self.notice_.clear();
    if (self.publishing_revision_) self.published_revision_ = self.publishing_revision_;
    for (const auto& [key, value] : self.publishing_member_) {
      if (key == "tour_name") self.last_name_ = value;
      const auto pending = self.pending_member_.find(key);
      if (pending != self.pending_member_.end() && pending->second == value) self.pending_member_.erase(pending);
    }
  }

  View Snapshot(bool fight_busy) const {
    View view;
    view.room = id_;
    view.coordinator = owner_;
    view.busy = operation_ || fight_busy;
    view.capacity = capacity_;
    view.local_seat = Seat(local_);
    view.bracket = bracket_;
    view.notice = notice_;
    if (const auto pair = Opponent()) view.can_host = pair->both_ready && pair->first;
    if (bracket_) {
      for (const auto& id : roster_) {
        const auto name = names_.find(id);
        view.names.push_back(name == names_.end() ? "" : name->second);
      }
    } else {
      for (const auto& [id, member] : members_) view.names.push_back(member.name);
    }
    return view;
  }

  EOS_HLobby service_ = nullptr;
  EOS_ProductUserId local_ = nullptr;
  std::string bucket_;
  std::string id_;
  bool presence_ = false;
  bool owner_ = false;
  bool operation_ = false;
  bool updating_ = false;
  Details join_details_;
  EOS_UI_EventId overlay_event_ = EOS_UI_EVENTID_INVALID;
  std::optional<std::pair<EOS_UI_EventId, EOS_EResult>> overlay_completion_;
  int capacity_ = 0;
  int misses_ = 0;
  std::vector<std::string> roster_;
  std::map<std::string, Member> members_;
  std::map<std::string, std::string> names_;
  std::optional<Bracket> bracket_;
  std::map<std::string, std::string> pending_member_;
  std::map<std::string, std::string> publishing_member_;
  int published_revision_ = 0;
  int publishing_revision_ = 0;
  std::string publishing_room_;
  std::string last_name_;
  std::string next_report_;
  std::string last_view_;
  std::string notice_;
  Clock::time_point next_poll_{};
  Clock::time_point update_after_{};
  unsigned sent_ = 1;
  unsigned received_ = 1;
};

}  // namespace ssf2t::tournament
