#pragma once

#include <eos_p2p.h>

#include <cstring>

#include "eos-lobby-voice.h"
#include "eos_casual_members.h"
#include "eos_spectator_feed.h"

namespace ssf2t::online {

// The persistent Casual room belongs to the bridge, independently of its
// existing two-player connection. All SDK calls run on the same EOS thread.
class EosCasualLobby {
 public:
  using Clock = std::chrono::steady_clock;
  struct Duel {
    CasualRoom::FightId id;
    EOS_ProductUserId peer = nullptr;
    bool first = false;
    bool operator==(const Duel&) const = default;
    std::string Token() const { return id.lobby + ':' + std::to_string(id.number); }
  };

  void Configure(EOS_HLobby service, EOS_HP2P p2p, EOS_ProductUserId local, std::string_view bucket, bool voice) {
    service_ = service;
    p2p_ = p2p;
    local_ = local;
    bucket_ = CasualLobbyBucket(bucket);
    fight_bucket_ = bucket_ + "-duel";
    voice_ = voice;
    spectator_.Configure(p2p, local);
  }

  // Attach to the one lobby created by the TU023 XSession path. It owns
  // teardown and QoS. No second search result or visible room is created.
  bool AttachPlayerMatch(std::string id, std::string bucket, PlayerMatchSlots seats, bool host) {
    if (!service_ || Busy() || !id_.empty() || !seats.Valid() || id.empty()) return false;
    native_bucket_ = std::move(bucket);
    id_ = std::move(id);
    seats_ = seats;
    capacity_ = seats.total;
    private_ = seats.InviteOnly(1);
    if (host) coordinator_.emplace(id_, tournament::ProductId(local_), capacity_);
    status_ = "in_room";
    return true;
  }
  bool Native() const { return !native_bucket_.empty(); }
  void DetachPlayerMatch() { if (Native()) Clear(); }

  bool HostPlayerMatch(PlayerMatchSlots seats) {
    if (!service_ || Busy() || !id_.empty() || !seats.Valid()) return false;
    Host(seats.total, seats.InviteOnly(1), seats.reserved);
    return true;
  }

  const std::string& Id() const { return id_; }
  bool Busy() const { return operation_ != Operation::kNone; }
  bool Public() const { return !id_.empty() && !private_; }
  bool OwnsDuel(const tournament::LobbyInfo& info) const {
    return service_ && info.bucket == fight_bucket_;
  }
  const std::string& FightBucket() const { return fight_bucket_; }

  std::optional<Duel> AssignedDuel() const {
    const auto fight = ActiveFight();
    if (!fight) return {};
    return ResolveDuel(fight->id.number, fight->players[0], fight->players[1]);
  }

  std::optional<CasualRoom::Fight> ActiveFight() const {
    if (!owner_ || id_.empty()) return {};
    if (coordinator_) return coordinator_->CurrentFight();
    const auto view = trg::update::json::Parse(room_json_);
    if (!view || !VoiceBool(*view, "authoritative")) return {};
    const auto* number = view->Find("fight");
    const auto fight = number ? number->AsInt64().value_or(0) : 0;
    const auto* fighters = view->Find("fighters");
    if (fight <= 0 || !fighters || !fighters->IsArray()) return {};
    const auto& players = fighters->AsArray();
    if (players.size() != 2 || !players[0].IsString() || !players[1].IsString()) return {};
    return CasualRoom::Fight{{id_, uint64_t(fight)}, {players[0].AsString(), players[1].AsString()}};
  }

  bool ReportLocal(const Duel& duel, unsigned outcome) {
    if (outcome > 3 || AssignedDuel() != duel) return false;
    if (coordinator_) Record(local_, duel.id.number, outcome);
    else Send(owner_, 'R', std::to_string(duel.id.number) + ':' + std::to_string(outcome));
    return true;
  }
  bool IsRoom(const tournament::LobbyInfo& info) const {
    return service_ && !info.id.empty() && info.bucket == bucket_ && info.owner && info.owner != local_ &&
           info.seats >= 2 && info.seats <= int(CasualRoom::kMaxMembers);
  }

  bool JoinInvited(tournament::Details details, EOS_UI_EventId event = EOS_UI_EVENTID_INVALID) {
    if (!id_.empty() || Busy() || !IsRoom(tournament::GetLobbyInfo(details.get()))) return false;
    overlay_event_ = event;
    Join(std::move(details));
    return true;
  }

  std::optional<std::pair<EOS_UI_EventId, EOS_EResult>> TakeOverlayCompletion() {
    return std::exchange(overlay_completion_, std::nullopt);
  }

  std::vector<EOS_ProductUserId> Members() const {
    std::vector<EOS_ProductUserId> result;
    result.reserve(members_.size());
    for (const auto& [id, _] : members_) result.push_back(id);
    return result;
  }

  // The owner may see LobbyMemberStatus before our JoinLobby callback.
  // Register now, but defer acceptance until PrepareTransport authenticates
  // both members against the joined room and its actual owner.
  bool ListenPlayerMatch(const std::string& id, EOS_ProductUserId owner) {
    if (!owner || owner == local_ || !p2p_ || !id_.empty() || Busy() ||
        connection_notify_ != EOS_INVALID_NOTIFICATIONID || !BindRoomSocket(id)) return false;
    pending_owner_ = owner;
    return true;
  }

  // EOS can reuse the spectator's room connection for the match socket.
  // Drain just this link when its established transport violates the pair's
  // policy. The room, membership, observer and all other routes stay live.
  void DrainRoomLink(EOS_ProductUserId peer, Clock::time_point until) {
    if (!Native() || !Allowed(peer, &socket_)) return;
    draining_peer_ = peer;
    drain_until_ = until;
    const EOS_P2P_CloseConnectionOptions close{EOS_P2P_CLOSECONNECTION_API_LATEST, local_, peer, &socket_};
    EOS_P2P_CloseConnection(p2p_, &close);
  }

  void StopTransport() {
    draining_peer_ = nullptr;
    pending_owner_ = nullptr;
    pending_request_ = false;
    spectator_.Stop();
    if (connection_notify_ != EOS_INVALID_NOTIFICATIONID) {
      EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p_, connection_notify_);
      connection_notify_ = EOS_INVALID_NOTIFICATIONID;
      const EOS_P2P_CloseConnectionsOptions close{EOS_P2P_CLOSECONNECTIONS_API_LATEST, local_, &socket_};
      EOS_P2P_CloseConnections(p2p_, &close);
    }
    members_.clear();
    handoff_until_ = {};
    owner_ = nullptr;
  }

  struct NativePair {
    EOS_ProductUserId first = nullptr, second = nullptr;
    bool operator==(const NativePair&) const = default;
  };

  // The initial two-player handshake already agreed these roles. Remember
  // that live pair before a third member can arrive during the fight.
  // Otherwise the first rotation has no outgoing pair to wait for, and can
  // close its transport while the outgoing fighter is still on Results.
  // Subsequent changes remain governed by the native P/R order agreement.
  void RememberNativeDuel(EOS_ProductUserId first, EOS_ProductUserId second) {
    if (!Native() || pair_.first || !first || !second || first == second ||
        (local_ != first && local_ != second)) return;
    pair_ = {first, second};
  }

  // Two survivors of a larger room are still using the room socket. Keep
  // forwarding their lobby traffic while TU023 expires the departed seat
  // and both clients agree on the new pair. Never infer seat order from EOS.
  bool RoutingNativeRoom() const {
    return Native() && (members_.size() > 2 || handoff_until_ != Clock::time_point{});
  }

  std::optional<NativePair> TakeNativePair(const EosMenuMailbox& box, Clock::time_point now,
                                           EOS_ProductUserId opponent) {
    if (handoff_until_ != Clock::time_point{}) {
      // Release the old assignment before its transport timeout. A surviving
      // pair (only the spectator left) keeps its existing socket and roles.
      if (opponent && !members_.contains(opponent)) return NativePair{};
      if (opponent || now >= handoff_until_) handoff_until_ = {};
    }
    if (!RoutingNativeRoom() || now < next_pair_) return {};
    next_pair_ = now + std::chrono::milliseconds(50);
    std::string message;
    const auto prefix = id_ + ':';
    for (int n = 0; n < 4 && box.TakeBytes("vdp-pair", message, pair_sequence_, 96); ++n) {
      if (!message.starts_with(prefix) || message.size() != prefix.size() + 16) continue;
      // The title publishes an order once. Membership in the EOS snapshot
      // can lag that publication. Retain only the latest order for this room.
      pending_order_ = message;
      resolve_until_ = now + std::chrono::seconds(5);
    }
    if (now >= resolve_until_) pending_order_.clear();
    if (!pending_order_.empty()) {
      auto resolve = [&](size_t offset) -> EOS_ProductUserId {
        uint64_t xuid = 0;
        for (size_t i = 0; i < 8; ++i) xuid = xuid * 256 + uint8_t(pending_order_[prefix.size()+offset+i]);
        EOS_ProductUserId found = nullptr;
        for (const auto& [member, _] : members_) {
          if (PlayerMatchXuid("EOS-" + RouteCode(member)) != xuid) continue;
          if (found) return nullptr;
          found = member;
        }
        return found;
      };
      NativePair pair{resolve(0), resolve(8)};
      if (pair.first && pair.second && pair.first != pair.second) {
        pending_order_.clear();
        if (pair != observed_) {
          observed_ = pair;
          next_report_ = {};
          approved_ = {};
        }
      }
    }
    // A spectator can return several seconds before both combatants leave Results.
    // A report can reach the owner before its membership snapshot, or an
    // approval before our return to the lobby. Retry until the owner echoes
    // this exact order. Existing clients already understand both P and R.
    if (!observed_.first || observed_ == pair_) return {};
    if (!coordinator_ && approved_ != observed_ && now >= next_report_) {
      Send(owner_, 'P', RouteCode(observed_.first) + RouteCode(observed_.second));
      next_report_ = now + std::chrono::milliseconds(350);
    }
    // Results can stay open longer on the other PC. Keep its existing
    // menu link alive until both the outgoing and incoming players have
    // returned to the same native lobby order. No input changes hands here.
    if (coordinator_) {
      auto ready = [&](EOS_ProductUserId player) {
        if (player == local_) return true;
        const auto it = reports_.find(player);
        return it != reports_.end() && it->second == observed_;
      };
      if (!ready(observed_.first) || !ready(observed_.second)) return {};
      if (pair_.first && (!ready(pair_.first) || !ready(pair_.second))) return {};
      const auto wire = RouteCode(observed_.first) + RouteCode(observed_.second);
      for (const auto& [member, _] : members_)
        if (member != local_) Send(member, 'R', wire);
      reports_.clear();
    } else if (approved_ != observed_) {
      return {};
    }
    pair_ = observed_;
    return pair_;
  }

  void ObserveNativeFight(const EosMenuMailbox& box, EOS_ProductUserId opponent,
                          const std::string& session, Clock::time_point now) {
    if (!owner_ || !members_.contains(opponent) || now < next_native_fight_) return;
    next_native_fight_ = now + std::chrono::milliseconds(100);
    std::string message;
    for (int n = 0; n < 4 && box.Take("vdp-fight", message, native_fights_); ++n) {
      if (message.size() != 33 || !message.starts_with(session) ||
          message.find_first_not_of("0123456789abcdef", 17) != message.npos) continue;
      const auto token = message.substr(17);
      if (!coordinator_) {
        if (pair_.first != local_ || pair_.second != opponent) continue;
        native_topic_ = message[16] == '+' ? token : std::string();
        Send(owner_, 'F', message.substr(16));
      } else if (message[16] == '+' && native_topic_ != token &&
          coordinator_->ObserveNativePair(tournament::ProductId(local_), tournament::ProductId(opponent))) {
        native_topic_ = token;
      } else if (message[16] == '-' && native_topic_ == token) {
        coordinator_->EndNativePair();
        native_topic_.clear();
      }
    }
  }

  // Carry the original Player Match VDP messages to additional seats.
  // The bridge identifies senders by EOS, never by a guest-supplied address.
  // Only the lobby owner relays packets. No GGPO data uses this path.
  void PumpNativeRoutes(const EosMenuMailbox& box, Clock::time_point now, EOS_ProductUserId opponent) {
    if ((!Native() && route_list_.empty()) || now < next_routes_) return;
    next_routes_ = now + std::chrono::milliseconds(12);
    std::string list;
    if (RoutingNativeRoom() && owner_) {
      list = id_ + ':';
      for (const auto& [peer, _] : members_) {
        if (peer != local_ && peer != opponent) list += RouteCode(peer);
      }
    }
    if (list != route_list_ && box.CanSend("vdp-members", route_lists_, 4) &&
        box.Send("vdp-members", list.empty() ? "-" : list, route_lists_)) route_list_ = list;
    if (list.empty()) return;
    std::string packet;
    const auto prefix = id_ + ':';
    for (int n = 0; n < 12 && box.TakeBytes("vdp-up", packet, route_sent_, 1200); ++n) {
      if (!packet.starts_with(prefix)) continue;
      const auto data = std::string_view(packet).substr(prefix.size());
      if (data.size() <= 16 || data.size() > 1076) continue;
      const auto to = RouteMember(data.substr(0, 12));
      if (!to || to == local_ || to == opponent) continue;
      if (coordinator_) Send(to, 'V', RouteCode(local_) + std::string(data.substr(12)));
      else Send(owner_, 'V', data);
    }
  }

  void Pump(const EosMenuMailbox& mailbox, Clock::time_point now, const Duel* source = nullptr,
            std::string_view local_match = {}) {
    if (!service_) return;
    if (now < next_tick_) {
      if (RoutingNativeRoom() && owner_ && now >= next_routes_) Receive(mailbox, now);
      return;
    }
    next_tick_ = now + std::chrono::milliseconds(200);
    std::string wire;
    if (!Native() && mailbox.Take("casual-command", wire, received_)) Dispatch(wire);
    if (!id_.empty() && !Busy()) Refresh(now);
    if (owner_ && connection_notify_ != EOS_INVALID_NOTIFICATIONID) {
      if (mailbox.Take("casual-chat-send", wire, chat_received_)) {
        const auto request = trg::update::json::Parse(wire);
        if (request && VoiceString(*request, "id") == id_) {
          const auto payload = social_wire::Quote(VoiceString(*request, "text"));
          if (DecodeLobbyChatText(payload) && chat_rate_.Allow(now)) {
            if (coordinator_) BroadcastChat(mailbox, local_, payload);
            else Send(owner_, 'M', payload);
          }
        }
      }
      Receive(mailbox, now);
      if (Native()) spectator_.Watch(true);
      if (const auto fight = ActiveFight()) {
        const auto match = source && source->first && source->id == fight->id ? local_match : std::string_view{};
        spectator_.Pump(mailbox, fight->id, FindMember(fight->players[0]), FindMember(fight->players[1]),
                        Members(), Native() ? std::string_view(native_topic_) : match, now,
                        Native() ? owner_ : nullptr, Native() ? &socket_ : nullptr);
      } else {
        spectator_.Pump(mailbox, {}, nullptr, nullptr, {}, {}, now);
      }
    }
    const std::string view = "{\"id\":" + social_wire::Quote(id_) +
                             ",\"self\":" + social_wire::Quote(tournament::ProductId(local_)) +
                             ",\"status\":" + social_wire::Quote(status_) +
                             ",\"owner\":" + (coordinator_ ? "true" : "false") +
                             ",\"rooms\":" + rooms_json_ + ",\"room\":" + room_json_ + ",\"names\":" + EncodeNames() + '}';
    if (view != last_view_ && mailbox.CanSend("casual-state", sent_, 8) && mailbox.Send("casual-state", view, sent_)) last_view_ = view;
  }

  void SetDisplayName(std::string_view name) { local_name_ = GameName(name); }

  void Leave() {
    if (id_.empty() || Busy()) return;
    operation_ = Operation::kLeave;
    if (coordinator_) {
      const EOS_Lobby_DestroyLobbyOptions opts{EOS_LOBBY_DESTROYLOBBY_API_LATEST, local_, id_.c_str()};
      EOS_Lobby_DestroyLobby(service_, &opts, this, OnLeft<EOS_Lobby_DestroyLobbyCallbackInfo>);
    } else {
      const EOS_Lobby_LeaveLobbyOptions opts{EOS_LOBBY_LEAVELOBBY_API_LATEST, local_, id_.c_str()};
      EOS_Lobby_LeaveLobby(service_, &opts, this, OnLeft<EOS_Lobby_LeaveLobbyCallbackInfo>);
    }
  }

 private:
  using Result = EOS_EResult;
  using Permission = EOS_ELobbyPermissionLevel;
  using Attributes = EOS_ELobbyAttributeVisibility;
  enum class Operation { kNone, kHost, kJoin, kFind, kLeave };

  EOS_ProductUserId FindMember(std::string_view id) const {
    for (const auto& [member, _] : members_) {
      if (tournament::ProductId(member) == id) return member;
    }
    return nullptr;
  }

  std::optional<Duel> ResolveDuel(uint64_t number, std::string_view a, std::string_view b) const {
    const auto self = tournament::ProductId(local_);
    if (a.empty() || b.empty() || a == b || (a != self && b != self)) return {};
    const bool first = a == self;
    const auto peer_id = first ? b : a;
    if (const auto member = FindMember(peer_id)) return Duel{{id_, number}, member, first};
    return {};
  }

  void Dispatch(const std::string& wire) {
    if (Busy()) return;
    const auto request = trg::update::json::Parse(wire);
    if (!request || !request->IsObject()) return;
    const auto op = VoiceString(*request, "op");
    if (id_.empty()) {
      if (op == "search") {
        Search();
      } else if (op == "host") {
        const auto* seats = request->Find("capacity");
        const auto capacity = seats ? seats->AsInt64().value_or(0) : 0;
        if (capacity >= 2 && capacity <= int64_t(CasualRoom::kMaxMembers)) Host(uint32_t(capacity), VoiceBool(*request, "private"));
      } else if (op == "join") {
        const auto found = rooms_.find(VoiceString(*request, "id"));
        if (found != rooms_.end()) Join(std::move(found->second));
        else status_ = "room_unavailable";
      }
      return;
    }
    if (VoiceString(*request, "id") != id_) return;
    if (op == "leave") Leave();
    if (op == "spectate" || op == "spectate.stop") spectator_.Watch(op == "spectate");
    if (op == "assign" && coordinator_ && coordinator_->StartNext(coordinator_->Owner())) status_ = "in_room";
    if (op == "result") {
      const auto* raw_fight = request->Find("fight");
      const auto* raw_outcome = request->Find("outcome");
      const auto fight = raw_fight ? raw_fight->AsInt64().value_or(0) : 0;
      const auto result = raw_outcome ? raw_outcome->AsInt64().value_or(-1) : -1;
      if (fight > 0 && result >= 0 && result <= 3) {
        if (coordinator_) Record(local_, uint64_t(fight), unsigned(result));
        else if (owner_) Send(owner_, 'R', std::to_string(fight) + ':' + std::to_string(result));
      }
    }
    if (op == "watch" || op == "queue" || op == "queue_again") {
      desired_seat_ = std::to_string(++seat_serial_) + ':' + op;
    }
  }

  void Host(uint32_t capacity, bool private_room, uint32_t reserved = 0) {
    seats_ = {capacity, private_room ? capacity - 1 : reserved};
    capacity_ = capacity;
    private_ = private_room;
    auto rtc = MutedLobbyAudio();
    const auto opts = MakeCasualLobbyOptions(local_, bucket_.c_str(), seats_.MemberLimit(1), private_room, voice_ ? &rtc : nullptr);
    operation_ = Operation::kHost;
    status_ = "creating";
    EOS_Lobby_CreateLobby(service_, &opts, this, OnEntered<EOS_Lobby_CreateLobbyCallbackInfo>);
  }

  void Search() {
    const EOS_Lobby_CreateLobbySearchOptions create{EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST, 24};
    if (EOS_Lobby_CreateLobbySearch(service_, &create, &search_) != Result::EOS_Success) return;
    EOS_Lobby_AttributeData filter{};
    filter.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    filter.Key = EOS_LOBBY_SEARCH_BUCKET_ID;
    filter.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
    filter.Value.AsUtf8 = bucket_.c_str();
    const EOS_LobbySearch_SetParameterOptions set{EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST, &filter,
                                                  EOS_EComparisonOp::EOS_CO_EQUAL};
    if (EOS_LobbySearch_SetParameter(search_, &set) != Result::EOS_Success) {
      EOS_LobbySearch_Release(std::exchange(search_, nullptr));
      status_ = "search_failed";
      return;
    }
    operation_ = Operation::kFind;
    status_ = "searching";
    const EOS_LobbySearch_FindOptions opts{EOS_LOBBYSEARCH_FIND_API_LATEST, local_};
    EOS_LobbySearch_Find(search_, &opts, this, OnFound);
  }

  static void EOS_CALL OnFound(const EOS_LobbySearch_FindCallbackInfo* info) {
    auto& self = *static_cast<EosCasualLobby*>(info->ClientData);
    self.rooms_.clear();
    self.rooms_json_ = '[';
    if (info->ResultCode == Result::EOS_Success) {
      const EOS_LobbySearch_GetSearchResultCountOptions opts{EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST};
      const uint32_t count = std::min(24u, EOS_LobbySearch_GetSearchResultCount(self.search_, &opts));
      for (uint32_t i = 0; i < count; ++i) {
        EOS_HLobbyDetails raw = nullptr;
        const EOS_LobbySearch_CopySearchResultByIndexOptions at{EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST, i};
        if (EOS_LobbySearch_CopySearchResultByIndex(self.search_, &at, &raw) != Result::EOS_Success || !raw) continue;
        tournament::Details details(raw);
        const auto room = tournament::GetLobbyInfo(raw);
        if (!self.IsRoom(room) || room.permissions != Permission::EOS_LPL_PUBLICADVERTISED ||
            self.rooms_.contains(room.id)) continue;
        if (!self.rooms_.empty()) self.rooms_json_ += ',';
        self.rooms_json_ += "{\"id\":" + social_wire::Quote(room.id) + ",\"capacity\":" + std::to_string(room.seats) + '}';
        self.rooms_.emplace(room.id, std::move(details));
      }
    }
    self.rooms_json_ += ']';
    EOS_LobbySearch_Release(std::exchange(self.search_, nullptr));
    self.operation_ = Operation::kNone;
    self.status_ = info->ResultCode == Result::EOS_Success ? "idle" : "search_failed";
  }

  void Join(tournament::Details details) {
    rooms_.clear();
    rooms_json_ = "[]";
    join_details_ = std::move(details);
    const auto info = tournament::GetLobbyInfo(join_details_.get());
    seats_ = {};
    capacity_ = uint32_t(info.seats);
    private_ = info.permissions != Permission::EOS_LPL_PUBLICADVERTISED;
    EOS_Lobby_JoinLobbyOptions opts{};
    opts.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
    opts.LobbyDetailsHandle = join_details_.get();
    opts.LocalUserId = local_;
    const auto rtc = MutedLobbyAudio();
    if (voice_) opts.LocalRTCOptions = &rtc;
    opts.RTCRoomJoinActionType = EOS_ELobbyRTCRoomJoinActionType::EOS_LRRJAT_ManualJoin;
    operation_ = Operation::kJoin;
    status_ = "joining";
    EOS_Lobby_JoinLobby(service_, &opts, this, OnEntered<EOS_Lobby_JoinLobbyCallbackInfo>);
  }

  template<typename Info>
  static void EOS_CALL OnEntered(const Info* info) {
    auto& self = *static_cast<EosCasualLobby*>(info->ClientData);
    const bool hosting = std::exchange(self.operation_, Operation::kNone) == Operation::kHost;
    self.join_details_.reset();
    if (self.overlay_event_ != EOS_UI_EVENTID_INVALID) {
      self.overlay_completion_ = std::pair{std::exchange(self.overlay_event_, EOS_UI_EVENTID_INVALID), info->ResultCode};
    }
    if (info->ResultCode != Result::EOS_Success || !info->LobbyId) {
      self.status_ = "room_unavailable";
      return;
    }
    self.id_ = info->LobbyId;
    if (hosting) self.coordinator_.emplace(self.id_, tournament::ProductId(self.local_), self.capacity_);
    self.status_ = "in_room";
  }

  template<typename Info>
  static void EOS_CALL OnLeft(const Info* info) {
    auto& self = *static_cast<EosCasualLobby*>(info->ClientData);
    self.operation_ = Operation::kNone;
    if (info->ResultCode == Result::EOS_Success || info->ResultCode == Result::EOS_NotFound) self.Clear();
    else self.status_ = "leave_failed";
  }

  void Clear() {
    StopTransport();
    id_.clear();
    native_bucket_.clear();
    pair_ = observed_ = approved_ = {};
    pending_order_.clear();
    resolve_until_ = next_report_ = {};
    reports_.clear();
    native_topic_.clear();
    room_json_ = "null";
    coordinator_.reset();
    last_serial_.clear();
    desired_seat_.clear();
    published_seat_.clear();
    snapshot_serial_ = 0;
    received_snapshot_ = 0;
    names_.clear();
    missing_ = 0;
    next_snapshot_ = {};
    chat_rate_ = {};
    owner_chat_rate_ = {};
    status_ = "left";
  }

  void Refresh(Clock::time_point now) {
    const EOS_Lobby_CopyLobbyDetailsHandleOptions opts{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST, id_.c_str(), local_};
    EOS_HLobbyDetails raw = nullptr;
    const auto result = EOS_Lobby_CopyLobbyDetailsHandle(service_, &opts, &raw);
    if (result != Result::EOS_Success || !raw) {
      if (result == Result::EOS_NotFound && ++missing_ >= 4) Clear();
      return;
    }
    tournament::Details details(raw);
    missing_ = 0;
    const auto info = tournament::GetLobbyInfo(raw);
    const auto& active_bucket = Native() ? native_bucket_ : bucket_;
    if (info.id != id_ || info.bucket != active_bucket || !info.owner || info.seats < 2 ||
        info.seats > int(CasualRoom::kMaxMembers)) return;
    if (coordinator_) {
      if (info.seats != int(seats_.total) && info.seats != int(seats_.PublicCapacity())) return;
    } else if (!Native()) {
      capacity_ = uint32_t(info.seats);
    }
    private_ = info.permissions != Permission::EOS_LPL_PUBLICADVERTISED;
    if (!PrepareTransport(info.owner, raw, now)) return;
    std::erase_if(names_, [&](const auto& entry) { return !members_.contains(entry.first); });
    if (!local_name_.empty()) names_[local_] = local_name_;
    else names_.erase(local_);
    if (coordinator_) {
      if (!ReadCasualMembers(raw, *coordinator_, active_bucket, uint32_t(info.seats))) return;
      RefreshSlotPolicy(info, now);
      std::erase_if(last_serial_, [&](const auto& item) { return !coordinator_->IsMember(item.first); });
      for (uint32_t i = 0; i < coordinator_->Count(); ++i) {
        const EOS_LobbyDetails_GetMemberByIndexOptions at{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, i};
        const auto member = EOS_LobbyDetails_GetMemberByIndex(raw, &at);
        ApplyCasualSeatRequest(raw, *coordinator_, member, last_serial_[tournament::ProductId(member)]);
      }
      room_json_ = Encode(*coordinator_);
      if (room_json_ != sent_room_ || now >= next_snapshot_) {
        const std::string wire = std::to_string(++snapshot_serial_) + ':' + room_json_;
        for (const auto& [member, _] : members_) {
          if (member == local_) continue;
          Send(member, 'S', wire);
          Send(member, 'N', EncodeNames());
        }
        sent_room_ = room_json_;
        next_snapshot_ = now + std::chrono::seconds(2);
      }
    } else {
      if (room_json_ == "null") {
        CasualRoom members(id_, tournament::ProductId(info.owner), capacity_);
        if (ReadCasualMembers(raw, members, active_bucket, uint32_t(info.seats))) room_json_ = Encode(members, false);
      }
      if (now >= next_snapshot_) {
        Send(owner_, 'N', social_wire::Quote(local_name_));
        next_snapshot_ = now + std::chrono::seconds(2);
      }
    }
    Write(now);
  }

  bool PrepareTransport(EOS_ProductUserId owner, EOS_HLobbyDetails details, Clock::time_point now) {
    if (owner_ && owner != owner_) {
      // Migration is disabled for these rooms. Treat any owner change as closure.
      Clear();
      return false;
    }
    const EOS_LobbyDetails_GetMemberCountOptions count{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
    const auto size = EOS_LobbyDetails_GetMemberCount(details, &count);
    if (!size || size > capacity_) return false;
    std::map<EOS_ProductUserId, LobbyChatRate> members;
    for (uint32_t i = 0; i < size; ++i) {
      const EOS_LobbyDetails_GetMemberByIndexOptions at{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, i};
      const auto member = EOS_LobbyDetails_GetMemberByIndex(details, &at);
      if (!member || members.contains(member)) return false;
      const auto prior = members_.find(member);
      members.emplace(member, prior == members_.end() ? LobbyChatRate{} : prior->second);
    }
    if (!members.contains(local_) || !members.contains(owner)) return false;
    // Only a contraction with two known survivors needs the VDP handoff.
    // A fresh guest, rejoin, or different room must use normal negotiation.
    if (!Native() || size != 2 || !members_.contains(members.begin()->first) ||
        !members_.contains(members.rbegin()->first)) {
      handoff_until_ = {};
    } else if (members_.size() > 2) {
      handoff_until_ = now + std::chrono::seconds(9);
    }
    members_ = std::move(members);
    auto stale = [&](const NativePair& p) {
      return p.first && (!members_.contains(p.first) || !members_.contains(p.second));
    };
    if (stale(pair_)) pair_ = {};
    if (stale(observed_)) observed_ = {};
    if (stale(approved_)) approved_ = {};
    std::erase_if(reports_, [&](const auto& r) { return !members_.contains(r.first) || stale(r.second); });
    if (!p2p_ || owner_) return true;
    if (pending_owner_ && pending_owner_ != owner) return false;
    owner_ = owner;
    if (connection_notify_ == EOS_INVALID_NOTIFICATIONID && !BindRoomSocket(id_)) {
      owner_ = nullptr;
      return false;
    }
    if (pending_owner_ == owner && pending_request_) AcceptRoomPeer(owner);
    pending_owner_ = nullptr;
    pending_request_ = false;
    sent_room_.clear();
    return true;
  }

  bool Draining(EOS_ProductUserId peer) const {
    return peer == draining_peer_ && Clock::now() < drain_until_;
  }
  EOS_ProductUserId draining_peer_ = nullptr;
  Clock::time_point drain_until_{};
  EOS_ProductUserId pending_owner_ = nullptr;
  bool pending_request_ = false;

  bool BindRoomSocket(const std::string& id) {
    socket_ = {};
    socket_.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    const auto name = "HDC" + id.substr(0, sizeof(socket_.SocketName) - 4);
    std::memcpy(socket_.SocketName, name.c_str(), name.size() + 1);
    const EOS_P2P_AddNotifyPeerConnectionRequestOptions notify{EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST,
                                                             local_, &socket_};
    connection_notify_ = EOS_P2P_AddNotifyPeerConnectionRequest(p2p_, &notify, this, OnConnection);
    return connection_notify_ != EOS_INVALID_NOTIFICATIONID;
  }

  void AcceptRoomPeer(EOS_ProductUserId peer) {
    const EOS_P2P_AcceptConnectionOptions accept{EOS_P2P_ACCEPTCONNECTION_API_LATEST, local_, peer, &socket_};
    EOS_P2P_AcceptConnection(p2p_, &accept);
  }

  static void EOS_CALL OnConnection(const EOS_P2P_OnIncomingConnectionRequestInfo* info) {
    auto& self = *static_cast<EosCasualLobby*>(info->ClientData);
    if (info->LocalUserId != self.local_ || !info->SocketId ||
        std::strncmp(info->SocketId->SocketName, self.socket_.SocketName, sizeof(self.socket_.SocketName))) return;
    if (self.pending_owner_ && self.pending_owner_ == info->RemoteUserId) {
      self.pending_request_ = true;
      return;
    }
    if (!self.Draining(info->RemoteUserId) && self.Allowed(info->RemoteUserId, info->SocketId))
      self.AcceptRoomPeer(info->RemoteUserId);
  }

  bool Allowed(EOS_ProductUserId remote, const EOS_P2P_SocketId* socket) const {
    return owner_ && remote != local_ && members_.contains(remote) && (coordinator_ || remote == owner_) &&
           socket && std::strncmp(socket->SocketName, socket_.SocketName, sizeof(socket_.SocketName)) == 0;
  }

  Clock::time_point handoff_until_{};
  NativePair pair_, observed_, approved_;
  std::map<EOS_ProductUserId, NativePair> reports_;
  unsigned pair_sequence_ = 1;
  Clock::time_point next_pair_{}, next_report_{}, resolve_until_{};
  std::string pending_order_;
  unsigned native_fights_ = 1;
  Clock::time_point next_native_fight_{};
  std::string native_topic_;
  unsigned route_lists_ = 1, route_sent_ = 1, route_received_ = 1;
  Clock::time_point next_routes_{};
  std::string route_list_;

  static std::string RouteCode(EOS_ProductUserId user) {
    return tournament::ProductId(user).substr(0, 12);
  }

  EOS_ProductUserId RouteMember(std::string_view code) const {
    EOS_ProductUserId result = nullptr;
    for (const auto& [member, _] : members_) {
      if (RouteCode(member) != code) continue;
      if (result) return nullptr;
      result = member;
    }
    return result;
  }

  void RouteGuest(const EosMenuMailbox& box, EOS_ProductUserId from, std::string_view data) {
    if (!RoutingNativeRoom() || data.size() <= 16 || data.size() > 1076) return;
    const auto member = RouteMember(data.substr(0, 12));
    if (!member) return;
    if (coordinator_ && member != local_) {
      if (from != member) Send(member, 'V', RouteCode(from) + std::string(data.substr(12)));
      return;
    }
    const auto sender = coordinator_ ? from : member;
    if (sender == local_ || (!coordinator_ && from != owner_)) return;
    if (box.CanSend("vdp-down", route_received_, 32))
      box.Send("vdp-down", id_ + ':' + RouteCode(sender) + std::string(data.substr(12)), route_received_);
  }

  static constexpr uint8_t kRoomChannel = 252;

  void Send(EOS_ProductUserId remote, char kind, std::string_view payload) const {
    if (!owner_ || connection_notify_ == EOS_INVALID_NOTIFICATIONID || Draining(remote)) return;
    const std::string packet = id_ + kind + std::string(payload);
    if (packet.size() > EOS_P2P_MAX_PACKET_SIZE) return;
    // Snapshots contain a complete view. A missing one can be replaced by
    // the next, without filling the reliable queue of a slow recipient.
    // VDP messages larger than the short keepalives can carry one-shot
    // result and seat updates. Preserve order across the spectator relay.
    // The envelope contains a 12-byte route and two 16-bit ports.
    const bool snapshot = kind == 'S' || kind == 'N' || (kind == 'V' && payload.size() <= 16 + 9);
    const EOS_P2P_SendPacketOptions send{EOS_P2P_SENDPACKET_API_LATEST, local_, remote, &socket_, kRoomChannel,
        uint32_t(packet.size()), packet.data(), snapshot ? EOS_FALSE : EOS_TRUE,
        snapshot ? EOS_EPacketReliability::EOS_PR_UnreliableUnordered : EOS_EPacketReliability::EOS_PR_ReliableOrdered,
        EOS_FALSE};
    EOS_P2P_SendPacket(p2p_, &send);
  }

  void BroadcastChat(const EosMenuMailbox& mailbox, EOS_ProductUserId sender, const std::string& payload) {
    const std::string line = "{\"id\":" + social_wire::Quote(id_) +
                             ",\"from\":" + social_wire::Quote(tournament::ProductId(sender)) + ",\"text\":" + payload + '}';
    if (mailbox.CanSend("casual-chat", chat_sent_, kLobbyChatHistory)) mailbox.Send("casual-chat", line, chat_sent_);
    for (const auto& [member, _] : members_) {
      if (member != local_) Send(member, 'C', line);
    }
  }

  void Receive(const EosMenuMailbox& mailbox, Clock::time_point now) {
    std::array<char, EOS_P2P_MAX_PACKET_SIZE> packet{};
    const EOS_P2P_ReceivePacketOptions opts{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, uint32_t(packet.size()), &kRoomChannel};
    for (unsigned n = 0; n < 16; ++n) {
      EOS_ProductUserId from = nullptr;
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      uint8_t channel = 0;
      uint32_t bytes = 0;
      if (EOS_P2P_ReceivePacket(p2p_, &opts, &from, &socket, &channel, packet.data(), &bytes) != Result::EOS_Success) break;
      if (!Allowed(from, &socket) || channel != kRoomChannel || bytes <= id_.size() || bytes > packet.size()) continue;
      const std::string_view wire(packet.data(), bytes);
      if (!wire.starts_with(id_)) continue;
      const char kind = wire[id_.size()];
      const auto data = wire.substr(id_.size() + 1);
      if (Native() && data.size() == 24 &&
          ((kind == 'P' && coordinator_) || (kind == 'R' && !coordinator_ && from == owner_))) {
        const NativePair seats{RouteMember(data.substr(0, 12)), RouteMember(data.substr(12))};
        if (!seats.first || !seats.second || seats.first == seats.second) continue;
        if (kind == 'P') {
          if (pair_ == seats) {
            reports_.erase(from);
            Send(from, 'R', data);
          } else {
            reports_[from] = seats;
          }
        } else if (seats == observed_) {
          approved_ = seats;
        }
      } else if (kind == 'F' && Native() && coordinator_ && from == pair_.first &&
          data.size() == 17 && data.find_first_not_of("0123456789abcdef", 1) == data.npos) {
        if (data.front() == '+' && native_topic_ != data.substr(1) &&
            coordinator_->ObserveNativePair(tournament::ProductId(from), tournament::ProductId(pair_.second)))
          native_topic_ = data.substr(1);
        else if (data.front() == '-' && native_topic_ == data.substr(1)) {
          native_topic_.clear();
          coordinator_->EndNativePair();
        }
      } else if (kind == 'V') {
        RouteGuest(mailbox, from, data);
      } else if (coordinator_ && kind == 'M' && DecodeLobbyChatText(data) && members_[from].Allow(now)) {
        BroadcastChat(mailbox, from, std::string(data));
      } else if (coordinator_ && kind == 'N' && data.size() <= 64) {
        const auto name = trg::update::json::Parse(data);
        if (name && name->IsString()) {
          const auto clean = GameName(name->AsString());
          if (clean.empty()) names_.erase(from);
          else names_[from] = clean;
        }
      } else if (!coordinator_ && kind == 'N') {
        const auto names = trg::update::json::Parse(data);
        if (!names || !names->IsObject()) continue;
        for (const auto& [member, _] : members_) {
          if (member == local_) continue;
          const auto name = GameName(VoiceString(*names, tournament::ProductId(member).c_str()));
          if (name.empty()) names_.erase(member);
          else names_[member] = name;
        }
      } else if (coordinator_ && kind == 'R' && data.size() >= 3 && data[data.size() - 2] == ':' &&
                 data.back() >= '0' && data.back() <= '3') {
        const char* end = data.data() + data.size() - 2;
        uint64_t fight = 0;
        const auto parsed = std::from_chars(data.data(), end, fight);
        if (parsed.ec == std::errc{} && parsed.ptr == end) Record(from, fight, unsigned(data.back() - '0'));
      } else if (!coordinator_ && kind == 'S') {
        const size_t delimiter = data.find(':');
        if (delimiter == std::string_view::npos) continue;
        const char* end = data.data() + delimiter;
        uint64_t serial = 0;
        const auto parsed = std::from_chars(data.data(), end, serial);
        if (parsed.ec != std::errc{} || parsed.ptr != end || serial <= received_snapshot_) continue;
        const auto view = data.substr(delimiter + 1);
        const auto state = trg::update::json::Parse(view);
        if (state && state->IsObject() && VoiceBool(*state, "authoritative")) {
          room_json_ = view;
          received_snapshot_ = serial;
        }
      } else if (!coordinator_ && kind == 'C' && owner_chat_rate_.Allow(now)) {
        const auto line = trg::update::json::Parse(data);
        if (line && VoiceString(*line, "id") == id_ &&
            DecodeLobbyChatText(social_wire::Quote(VoiceString(*line, "text"))) &&
            mailbox.CanSend("casual-chat", chat_sent_, kLobbyChatHistory)) mailbox.Send("casual-chat", data, chat_sent_);
      }
    }
  }

  std::string EncodeNames() const {
    std::string json = "{";
    for (const auto& [id, name] : names_) {
      if (json.size() > 1) json += ',';
      json += social_wire::Quote(tournament::ProductId(id)) + ':' + social_wire::Quote(name);
    }
    return json + '}';
  }

  void Record(EOS_ProductUserId fighter, uint64_t fight, unsigned outcome) {
    using Report = CasualRoom::ReportResult;
    switch (coordinator_->Report({id_, fight}, tournament::ProductId(fighter), outcome)) {
      case Report::kDisputed: status_ = "result_disputed"; break;
      case Report::kInterrupted: status_ = "fight_interrupted"; break;
      case Report::kAgreed:
        status_ = "in_room";
        coordinator_->StartNext(coordinator_->Owner());
        break;
      case Report::kIgnored:
      case Report::kWaiting:
        break;
    }
  }

  static std::string Encode(const CasualRoom& room, bool authoritative = true) {
    std::string out = "{\"capacity\":" + std::to_string(room.Capacity()) +
                      ",\"authoritative\":" + (authoritative ? "true" : "false") + ",\"members\":[";
    bool first = true;
    for (const auto& member : room.Members()) {
      if (!std::exchange(first, false)) out += ',';
      out += "{\"id\":" + social_wire::Quote(member.id) + ",\"owner\":" + (member.owner ? "true" : "false");
      if (authoritative) out += ",\"role\":" + std::to_string(int(member.role));
      out += '}';
    }
    out += "],\"queue\":[";
    first = true;
    for (const auto& id : room.Queue()) {
      if (!std::exchange(first, false)) out += ',';
      out += social_wire::Quote(id);
    }
    out += ']';
    if (const auto& fight = room.CurrentFight()) {
      out += ",\"fight\":" + std::to_string(fight->id.number) + ",\"fighters\":[" +
             social_wire::Quote(fight->players[0]) + ',' + social_wire::Quote(fight->players[1]) + ']';
    }
    return out + '}';
  }

  // EOS has a single MaxMembers value. Expose only the public quota.
  // Once it fills, change the limit and require an invitation in the SAME
  // lobby update. On departure shrink before allowing public joins again.
  void RefreshSlotPolicy(const tournament::LobbyInfo& info, Clock::time_point now) {
    if (!seats_.reserved || slot_update_ || updating_ || now < next_slot_write_) return;
    const auto count = uint32_t(coordinator_->Count());
    const auto limit = seats_.MemberLimit(count);
    const auto access = seats_.InviteOnly(count) ? Permission::EOS_LPL_INVITEONLY : Permission::EOS_LPL_PUBLICADVERTISED;
    if (info.seats == int(limit) && info.permissions == access) return;
    next_slot_write_ = now + std::chrono::milliseconds(500);
    const EOS_Lobby_UpdateLobbyModificationOptions change{EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST, local_, id_.c_str()};
    EOS_HLobbyModification mod = nullptr;
    if (EOS_Lobby_UpdateLobbyModification(service_, &change, &mod) != Result::EOS_Success || !mod) return;
    const EOS_LobbyModification_SetPermissionLevelOptions permission{EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST, access};
    const EOS_LobbyModification_SetMaxMembersOptions maximum{EOS_LOBBYMODIFICATION_SETMAXMEMBERS_API_LATEST, limit};
    if (EOS_LobbyModification_SetPermissionLevel(mod, &permission) == Result::EOS_Success &&
        EOS_LobbyModification_SetMaxMembers(mod, &maximum) == Result::EOS_Success) {
      slot_update_ = true;
      const EOS_Lobby_UpdateLobbyOptions update{EOS_LOBBY_UPDATELOBBY_API_LATEST, mod};
      EOS_Lobby_UpdateLobby(service_, &update, this, OnSlotsWritten);
    }
    EOS_LobbyModification_Release(mod);
  }

  static void EOS_CALL OnSlotsWritten(const EOS_Lobby_UpdateLobbyCallbackInfo* info) {
    // The next authoritative membership scan verifies both properties,
    // including on timeout or a concurrent leave. Do not commit stale state.
    static_cast<EosCasualLobby*>(info->ClientData)->slot_update_ = false;
  }

  std::string native_bucket_;
  PlayerMatchSlots seats_;
  bool slot_update_ = false;
  Clock::time_point next_slot_write_{};

  void Write(Clock::time_point now) {
    if (desired_seat_ == published_seat_ || slot_update_ || updating_ || now < next_write_) return;
    next_write_ = now + std::chrono::milliseconds(500);
    EOS_HLobbyModification mod = nullptr;
    const EOS_Lobby_UpdateLobbyModificationOptions modify{EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST, local_, id_.c_str()};
    if (EOS_Lobby_UpdateLobbyModification(service_, &modify, &mod) != Result::EOS_Success || !mod) return;
    EOS_Lobby_AttributeData field{};
    field.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    field.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
    // This attribute contains an action and a local serial only. Keep the
    // actual queue and fighter identities out of searchable attributes.
    field.Key = "casual_seat_v1";
    field.Value.AsUtf8 = desired_seat_.c_str();
    const EOS_LobbyModification_AddMemberAttributeOptions add{EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST,
                                                              &field, Attributes::EOS_LAT_PUBLIC};
    const bool ok = EOS_LobbyModification_AddMemberAttribute(mod, &add) == Result::EOS_Success;
    if (ok) {
      updating_ = true;
      pending_id_ = id_;
      pending_seat_ = desired_seat_;
      const EOS_Lobby_UpdateLobbyOptions update{EOS_LOBBY_UPDATELOBBY_API_LATEST, mod};
      EOS_Lobby_UpdateLobby(service_, &update, this, OnWritten);
    }
    EOS_LobbyModification_Release(mod);
  }

  static void EOS_CALL OnWritten(const EOS_Lobby_UpdateLobbyCallbackInfo* info) {
    auto& self = *static_cast<EosCasualLobby*>(info->ClientData);
    self.updating_ = false;
    if (self.pending_id_ != self.id_ || info->ResultCode != Result::EOS_Success) return;
    self.published_seat_ = std::move(self.pending_seat_);
  }

  EOS_HLobby service_ = nullptr;
  EOS_HP2P p2p_ = nullptr;
  EOS_ProductUserId local_ = nullptr;
  EOS_ProductUserId owner_ = nullptr;
  EOS_P2P_SocketId socket_{};
  EOS_NotificationId connection_notify_ = EOS_INVALID_NOTIFICATIONID;
  EOS_UI_EventId overlay_event_ = EOS_UI_EVENTID_INVALID;
  std::optional<std::pair<EOS_UI_EventId, EOS_EResult>> overlay_completion_;
  EOS_HLobbySearch search_ = nullptr;
  tournament::Details join_details_;
  std::map<std::string, tournament::Details> rooms_;
  std::map<std::string, uint64_t> last_serial_;
  std::map<EOS_ProductUserId, LobbyChatRate> members_;
  std::map<EOS_ProductUserId, std::string> names_;
  std::optional<CasualRoom> coordinator_;
  EosSpectatorFeed spectator_;
  std::string id_, bucket_, fight_bucket_, status_ = "idle", room_json_ = "null", rooms_json_ = "[]", last_view_;
  std::string desired_seat_, published_seat_, pending_id_, pending_seat_;
  std::string sent_room_;
  std::string local_name_;
  Clock::time_point next_tick_{}, next_write_{}, next_snapshot_{};
  LobbyChatRate chat_rate_, owner_chat_rate_;
  Operation operation_ = Operation::kNone;
  unsigned received_ = 1, sent_ = 1, missing_ = 0;
  unsigned chat_received_ = 1, chat_sent_ = 1;
  uint32_t capacity_ = 0;
  uint64_t seat_serial_ = 0;
  uint64_t snapshot_serial_ = 0, received_snapshot_ = 0;
  bool voice_ = false, updating_ = false, private_ = true;
};

}  // namespace ssf2t::online
