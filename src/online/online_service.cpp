#include "online/online_service.h"

#include <algorithm>

#include "localization/ui_text.h"
#include "netplay/udp_transport.h"
#include "online/net_addr.h"

namespace ssf2t::online {
namespace {

constexpr double kStepTimeoutSeconds = 15.0;
constexpr double kMaxRetrySeconds = 20.0;
constexpr double kFatalRetrySeconds = 60.0;
constexpr double kLeaveFlushSeconds = 2.0;
constexpr double kSecretRetrySeconds = 5.0;
constexpr double kHostRefreshSeconds = 60.0;
constexpr double kSearchSeconds = 3.0;
constexpr double kSearchFreshSeconds = 1.0;
constexpr double kSearchTimeoutSeconds = 5.0;
constexpr double kFailedPeerSeconds = 30.0;

bool Fatal(const std::string& code) {
  return code == "proto" || code == "bad_game" || code == "bad_guest" || code == "unauthorized";
}

const char* RoleName(bool host) { return host ? "host" : "join"; }

}  // namespace

OnlineService::OnlineService(ServiceConfig config) : config_(std::move(config)) {}

OnlineService::~OnlineService() = default;

uint64_t OnlineService::TryBeginOfflineOperation() {
  std::lock_guard lock(mutex_);
  if (offline_operation_ || external_sessions_ || hosting_ || !hosting_session_.empty() || searching_ || joining_ ||
      in_waiting_room_ || match_ || peer_ || assignment_ || link_ != NetplayLink::kNone || leaving_) return 0;
  for (const auto& [seq, request] : pending_) {
    if (request.purpose != Purpose::kHello && request.purpose != Purpose::kSecretUpdate) return 0;
  }
  if (++offline_sequence_ == 0) ++offline_sequence_;
  offline_interrupted_ = false;
  return offline_operation_ = offline_sequence_;
}

void OnlineService::EndOfflineOperation(uint64_t token) {
  std::lock_guard lock(mutex_);
  if (token && token == offline_operation_) offline_operation_ = 0;
}

bool OnlineService::OfflineOperationActive() const {
  std::lock_guard lock(mutex_);
  return offline_operation_ != 0;
}

bool OnlineService::ReserveExternalSession(ExternalSession source) {
  const auto bit = uint8_t(source);
  if (bit > uint8_t(ExternalSession::kTournament)) return false;
  std::lock_guard lock(mutex_);
  if (offline_operation_) return false;
  external_sessions_ |= uint8_t(1u << bit);
  return true;
}

void OnlineService::ObserveExternalSession(ExternalSession source, bool active) {
  const auto bit = uint8_t(source);
  if (bit > uint8_t(ExternalSession::kTournament)) return;
  std::lock_guard lock(mutex_);
  if (active) {
    external_sessions_ |= uint8_t(1u << bit);
    if (offline_operation_) offline_interrupted_ = true;
  } else {
    external_sessions_ &= uint8_t(~(1u << bit));
  }
}

bool OnlineService::OfflineOperationValid(uint64_t token) const {
  std::lock_guard lock(mutex_);
  return token && offline_operation_ == token && !offline_interrupted_;
}

void OnlineService::SetGuest(const std::string& guest, int build) {
  std::lock_guard<std::mutex> lock(mutex_);
  config_.guest = guest;
  config_.build = build;
}

void OnlineService::Apply(const UserSettings& settings) {
  std::lock_guard<std::mutex> lock(mutex_);
  const bool was_enabled = settings_.enabled;
  settings_ = settings;
  if (was_enabled && !settings.enabled) Disable();
}

void OnlineService::Disable() {
  if (Connected() && channel_) {
    if (match_) SendLocked(EncodeMatchLeave(next_seq_++, match_->match));
    leaving_ = std::move(channel_);
    leaving_deadline_ = now_ + kLeaveFlushSeconds;
  }
  if (channel_) channel_->Close();
  channel_.reset();
  step_ = Step::kIdle;
  pending_.clear();
  ClearMatch();
  hosting_.reset();
  hosting_session_.clear();
  StopPlayerMatchSearch();
  results_.clear();
  joining_ = false;
  in_waiting_room_ = false;
  friend_code_.clear();
  display_name_.clear();
  connection_ = Connection::kOff;
  connection_text_.clear();
  notices_.clear();
  retry_at_ = 0;
  retry_delay_ = 1.0;
  link_ = NetplayLink::kNone;
  rtt_ms_.reset();
  secret_in_flight_ = false;
  secret_retry_at_ = 0;
}

void OnlineService::Update(double now) {
  std::lock_guard<std::mutex> lock(mutex_);
  now_ = now;
  if (leaving_) {
    ChannelEvent event;
    bool done = now >= leaving_deadline_;
    while (!done && leaving_->Poll(event)) done = event.kind != ChannelEvent::Kind::kOpen;
    if (done) {
      leaving_->Close();
      leaving_.reset();
    }
  }
  if (!settings_.enabled) return;
  if (step_ == Step::kIdle && !channel_ && now >= retry_at_) OpenChannel(now);
  PumpChannel(now);
  const bool opening = step_ == Step::kOpening || step_ == Step::kGreeting;
  if (opening && now > step_deadline_) OnLinkLost("timeout", now);
  if (step_ != Step::kOnline) return;
  PumpPlayerMatch();
  PumpSecret();
}

void OnlineService::OpenChannel(double now) {
  if (config_.url.empty() || !config_.open_channel) {  // no address, no connection, and no fallback to another server
    connection_ = Connection::kError;
    retry_at_ = now + kFatalRetrySeconds;
    return;
  }
  channel_ = config_.open_channel(config_.url);
  step_ = Step::kOpening;
  step_deadline_ = now + kStepTimeoutSeconds;
  if (connection_ != Connection::kChecking) {
    connection_ = Connection::kChecking;
    connection_text_ = Tr("Connecting");
  }
}

void OnlineService::PumpChannel(double now) {
  ChannelEvent event;
  while (channel_ && channel_->Poll(event)) OnEvent(event, now);
}

void OnlineService::OnEvent(const ChannelEvent& event, double now) {
  switch (event.kind) {
    case ChannelEvent::Kind::kOpen:
      Log("online worker connected");
      step_ = Step::kGreeting;
      step_deadline_ = now + kStepTimeoutSeconds;
      Send(Purpose::kHello, [this](int seq) {
        local_secret_ = announced_secret_ = CurrentSecret();
        secret_in_flight_ = false;
        PublishSecret();
        return EncodeHello(seq, {config_.guest, config_.build, config_.version, config_.platform, local_secret_});
      });
      break;
    case ChannelEvent::Kind::kText:
      OnText(event.text, now);
      break;
    case ChannelEvent::Kind::kBinary:
      break;
    case ChannelEvent::Kind::kClosed:
      OnLinkLost(event.text.empty() ? "closed" : event.text, now);
      break;
  }
}

void OnlineService::OnText(const std::string& text, double now) {
  const std::optional<ServerMessage> message = DecodeServerMessage(text);
  if (!message) {
    Log("online error malformed server message");
    return;
  }
  if (message->kind == ServerMessage::Kind::kResponse) OnResponse(*message, now);
  else OnServerEvent(*message, now);
}

void OnlineService::OnResponse(const ServerMessage& message, double now) {
  const auto found = pending_.find(message.seq);
  if (found == pending_.end()) return;
  const Pending pending = found->second;
  pending_.erase(found);
  const bool ok = message.code == "ok";

  switch (pending.purpose) {
    case Purpose::kHello:
      if (!ok) {
        Log("online sign-in refused code=" + message.code);
        connection_ = Fatal(message.code) ? Connection::kError : Connection::kOffline;
        connection_text_ = DescribeServiceError(message.code);
        if (channel_) channel_->Close();
        channel_.reset();
        step_ = Step::kIdle;
        retry_at_ = now + (Fatal(message.code) ? kFatalRetrySeconds : retry_delay_);
        return;
      }
      OnGreeted(message, now);
      break;
    case Purpose::kPlayerMatchHost:
      if (!hosting_) break;
      if (!ok) {
        Log("player_match advertise failed code=" + message.code);
        break;
      }
      if (message.session != hosting_session_) {
        hosting_session_ = message.session;
        Log("player_match create session_id=" + hosting_session_);
        Log("player_match advertise");
      }
      break;
    case Purpose::kPlayerMatchSearch:
      if (!searching_ || pending.search_epoch != search_epoch_) {
        Log("player_match search ignored stale");
        break;
      }
      if (!ok || !message.sessions) {
        Log("player_match search failed code=" + message.code);
        break;
      }
      if (message.sessions->size() != results_.size() || search_generation_ == 0) {
        Log("player_match search results=" + std::to_string(message.sessions->size()));
        for (const PlayerMatchAd& ad : *message.sessions) {
          Log("player_match search result friend=" + ad.player + " session=" + ad.session);
        }
      }
      results_ = *message.sessions;
      ++search_generation_;
      search_answered_at_ = now_;
      break;
    case Purpose::kPlayerMatchJoin:
      if (!joining_) break;
      joining_ = false;
      in_waiting_room_ = message.code == "room_member";
      waiting_session_ = in_waiting_room_ ? pending.player : std::string{};
      if (in_waiting_room_) {
        Log("player_match joined waiting seat");
        break;
      }
      if (!ok || !message.match) {
        Notice(DescribeServiceError(ok ? "bad_request" : message.code));
        Log("player_match join failed code=" + message.code);
      } else {
        Log("player_match join service complete session=" + message.match->session);
        OnMatchStarted(*message.match);
      }
      break;
    case Purpose::kSecretUpdate:
      secret_in_flight_ = false;
      if (!ok) {
        secret_retry_at_ = now + kSecretRetrySeconds;
        Log("online secret-cap update refused code=" + message.code);
        break;
      }
      announced_secret_ = secret_sent_;
      if (match_ && message.secret) SetMatchSecret(message.secret);
      break;
    case Purpose::kPlayerMatchCancel:
    case Purpose::kEndpoint:
    case Purpose::kReady:
    case Purpose::kLeave:
      if (!ok) Log("online request failed code=" + message.code);
      break;
    case Purpose::kResume:
      if (!ok) {
        Log("online match resume failed code=" + message.code);
        if (link_ == NetplayLink::kNone || link_ == NetplayLink::kConnecting) {
          MarkMatchFailed("resume_failed");
          ClearMatch();
          Notice(Tr("The match was closed."));
        }
      } else {
        peer_lost_ = message.match ? false : peer_lost_;
        Log("online match resumed");
        if (match_ && link_ >= NetplayLink::kConnected) {
          Send(Purpose::kReady, [this](int seq) { return EncodeMatchReady(seq, match_->match, true); });
        }
        if (match_) SendEndpoint();
      }
      break;
  }
}

void OnlineService::OnGreeted(const ServerMessage& message, double now) {
  const bool was_reconnecting = connection_ == Connection::kChecking && !friend_code_.empty();
  step_ = Step::kOnline;
  connection_ = Connection::kOnline;
  connection_text_ = Tr("Online");
  retry_delay_ = 1.0;
  friend_code_ = message.friend_code;
  display_name_ = message.name;
  Log(std::string("online signed in") + (was_reconnecting ? " (reconnected)" : "") + " code=" + friend_code_);
  capabilities_ = message.capabilities.value_or(ServiceCapabilities{});
  Log(std::string("online secret-cap service supported=") + (capabilities_.secret_characters ? "true" : "false"));
  PublishSecret();
  if (match_) {
    const std::string id = match_->match;
    Send(Purpose::kResume, [id](int seq) { return EncodeMatchResume(seq, id); });
  } else if (hosting_) {
    SendPlayerMatchHost();
  }
  (void)now;
}

void OnlineService::OnServerEvent(const ServerMessage& message, double now) {
  using Kind = ServerMessage::Kind;
  (void)now;
  switch (message.kind) {
    case Kind::kMatchCreated:
      for (const auto& [seq, request] : pending_) {
        if (request.purpose == Purpose::kLeave || request.purpose == Purpose::kPlayerMatchCancel) return;
      }
      if (message.match) OnMatchStarted(*message.match);
      break;
    case Kind::kMatchPeer:
      OnPeer(message.peer);
      break;
    case Kind::kMatchEnded:
      if (match_ && match_->match == message.match_id) OnMatchEnded(message.reason);
      else if (in_waiting_room_ && !waiting_session_.empty() && waiting_session_ == message.match_id &&
               message.reason == "closed") {
        room_end_reason_ = "closed";
        Log("online waiting room ended reason=closed");
      }
      break;
    case Kind::kMatchPeerLost:
      if (match_ && match_->match == message.match_id) {
        peer_lost_ = true;
        PublishSecret();
      }
      break;
    case Kind::kMatchPeerBack:
      if (match_ && match_->match == message.match_id) {
        peer_lost_ = false;
        PublishSecret();
      }
      break;
    case Kind::kMatchReady:
      Log(std::string("online peer ready=") + (message.ready ? "true" : "false"));
      break;
    case Kind::kMatchSecret:
      if (match_ && match_->match == message.match_id) SetMatchSecret(message.secret);
      break;
    default:
      break;
  }
}

void OnlineService::PumpPlayerMatch() {
  if (match_) return;
  if (hosting_ && now_ >= next_host_refresh_) SendPlayerMatchHost();
  if (searching_ && now_ >= next_search_) {
    SendPlayerMatchSearch();
  }
}

void OnlineService::SendPlayerMatchSearch() {
  next_search_ = now_ + kSearchSeconds;
  Send(Purpose::kPlayerMatchSearch, [](int seq) { return EncodePlayerMatchSearch(seq); });
}

void OnlineService::SendPlayerMatchHost() {
  next_host_refresh_ = now_ + kHostRefreshSeconds;
  const PlayerMatchRules rules = *hosting_;
  const std::string qos = hosting_qos_;
  Send(Purpose::kPlayerMatchHost, [&rules, &qos, slots = hosting_slots_](int seq) { return EncodePlayerMatchHost(seq, rules, qos, slots); });
}

void OnlineService::HostPlayerMatch(const PlayerMatchRules& rules, PlayerMatchSlots slots) {
  if (!slots.Valid()) return;
  std::lock_guard<std::mutex> lock(mutex_);
  if (offline_operation_ || match_) return;
  const bool fresh = !hosting_;
  if (fresh) room_end_reason_.clear();
  hosting_ = rules;
  hosting_slots_ = slots;
  if (fresh) Log("player_match create begin");
  if (Connected()) SendPlayerMatchHost();
}

void OnlineService::CancelPlayerMatch() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!hosting_ && !in_waiting_room_ && !joining_) return;
  in_waiting_room_ = joining_ = false;
  waiting_session_.clear();
  hosting_.reset();
  hosting_session_.clear();
  hosting_qos_.clear();
  Log("player_match advertisement removed");
  if (Connected()) Send(Purpose::kPlayerMatchCancel, [](int seq) { return EncodePlayerMatchCancel(seq); });
}

void OnlineService::SetPlayerMatchQos(const std::vector<uint8_t>& data) {
  std::lock_guard<std::mutex> lock(mutex_);
  const std::string hex = HexOf(data);
  if (hex == hosting_qos_) return;
  hosting_qos_ = hex;
  Log("player_match qos listen bytes=" + std::to_string(data.size()));
  if (hosting_ && Connected()) SendPlayerMatchHost();
}

void OnlineService::SetPlayerMatchSearch(bool on) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (on) BeginPlayerMatchSearch();
  else StopPlayerMatchSearch();
}

void OnlineService::BeginPlayerMatchSearch() {
  if (offline_operation_ || searching_) return;
  searching_ = true;
  ++search_epoch_;
  next_search_ = 0;
  results_.clear();
  search_generation_ = 0;
  search_answered_at_ = -1e9;
  Log("player_match search begin");
}

void OnlineService::StopPlayerMatchSearch() {
  if (!searching_) return;
  searching_ = false;
  ++search_epoch_;
  next_search_ = 0;
}

bool OnlineService::PlayerMatchSearchInFlight(double* sent_at) const {
  bool found = false;
  for (const auto& [seq, request] : pending_) {
    if (request.purpose != Purpose::kPlayerMatchSearch || request.search_epoch != search_epoch_) continue;
    if (!found || request.sent_at < *sent_at) *sent_at = request.sent_at;
    found = true;
  }
  return found;
}

OnlineService::PlayerMatchSearchWait OnlineService::AskPlayerMatchSearch() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (offline_operation_) return {search_epoch_, false};
  BeginPlayerMatchSearch();
  PlayerMatchSearchWait wait;
  wait.epoch = search_epoch_;
  if (!Connected()) return wait;
  double sent_at = 0;
  const bool fresh = now_ - search_answered_at_ < kSearchFreshSeconds;
  if (!fresh && !PlayerMatchSearchInFlight(&sent_at)) {
    SendPlayerMatchSearch();
    Log("player_match search requested for guest");
    sent_at = now_;
  }
  const bool nothing_to_show = results_.empty();
  wait.pending = nothing_to_show && !fresh && now_ - sent_at < kSearchTimeoutSeconds;
  if (wait.pending) Log("player_match search pending");
  return wait;
}

bool OnlineService::PlayerMatchSearchPending(uint32_t epoch) const {
  std::lock_guard<std::mutex> lock(mutex_);
  double sent_at = 0;
  if (!searching_ || epoch != search_epoch_ || !PlayerMatchSearchInFlight(&sent_at)) return false;
  return now_ - sent_at < kSearchTimeoutSeconds;
}

std::vector<PlayerMatchAd> OnlineService::PlayerMatchResults(uint32_t epoch) const {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!searching_ || epoch != search_epoch_) return {};
  }
  return PlayerMatchResults();
}

std::vector<PlayerMatchAd> OnlineService::PlayerMatchResults() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return results_;
}

// A switch has to wait for the bridge's reply, not just for the local
// assignment to disappear. Keep the destination outside search results until then.
OnlineService::SwitchResult OnlineService::PrepareRoomSwitch(bool confirmed) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (offline_operation_) return SwitchResult::kUnavailable;
  if (!Connected()) return SwitchResult::kUnavailable;
  if (joining_ || link_ == NetplayLink::kFighting) return SwitchResult::kWaiting;
  if ((match_ || in_waiting_room_) && !confirmed) return SwitchResult::kConfirm;
  for (const auto& [seq, request] : pending_) {
    if (request.purpose == Purpose::kLeave || request.purpose == Purpose::kPlayerMatchCancel)
      return SwitchResult::kWaiting;
  }
  StopPlayerMatchSearch();
  if (!hosting_ && !in_waiting_room_ && !match_) return SwitchResult::kReady;
  std::erase_if(pending_, [](const auto& item) {
    const auto purpose = item.second.purpose;
    return purpose == Purpose::kPlayerMatchHost || purpose == Purpose::kPlayerMatchJoin ||
           purpose == Purpose::kResume || purpose == Purpose::kReady || purpose == Purpose::kEndpoint;
  });
  if (match_) {
    const auto id = match_->match;
    Send(Purpose::kLeave, [&id](int seq) { return EncodeMatchLeave(seq, id); });
    ClearMatch();
  } else {
    Send(Purpose::kPlayerMatchCancel, [](int seq) { return EncodePlayerMatchCancel(seq); });
  }
  hosting_.reset();
  hosting_session_.clear();
  hosting_qos_.clear();
  in_waiting_room_ = false;
  link_ = NetplayLink::kNone;
  rtt_ms_.reset();
  Log("invite transition waiting for previous lobby");
  return SwitchResult::kWaiting;
}

void OnlineService::AddKnownRoom(const PlayerMatchAd& ad) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (offline_operation_ || match_ || joining_) return;
  results_.clear();
  results_.push_back(ad);
  ++invite_generation_;
  Log("player_match room added by social session=" + ad.session);
}

uint32_t OnlineService::AcceptedInviteGeneration() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return invite_generation_;
}

bool OnlineService::JoinPlayerMatch(const std::string& session) {
  std::lock_guard<std::mutex> lock(mutex_);
  const bool known = std::any_of(results_.begin(), results_.end(),
                                 [&](const PlayerMatchAd& ad) { return ad.session == session; });
  if (offline_operation_ || !Connected() || !known || match_ || joining_) {
    Log("player_match join refused session=" + session);
    return false;
  }
  for (const auto& ad : results_) {
    if (ad.session == session) {
      hosting_slots_ = {uint32_t(ad.slots), 0};
      break;
    }
  }
  joining_ = true;
  room_end_reason_.clear();
  StopPlayerMatchSearch();
  Log("player_match join begin session=" + session);
  Send(Purpose::kPlayerMatchJoin, [&session](int seq) { return EncodePlayerMatchJoin(seq, session); }, session);
  return true;
}

bool OnlineService::SignedIn() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return settings_.enabled && Connected();
}

bool OnlineService::PlayingPlayerMatchSeats() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return match_ && !match_->tournament && !match_->casual_duel &&
         hosting_slots_.Valid() && hosting_slots_.total > 2;
}

bool OnlineService::WaitingInPlayerMatch() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return in_waiting_room_ && !match_;
}

std::optional<ActivePeer> OnlineService::Peer() const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!match_) return std::nullopt;
  return ActivePeer{match_->match, match_->peer_player, match_->role == "host", match_->peer_name, match_->tournament, match_->casual_duel};
}

std::optional<ActivePeer> OnlineService::FailedPeer() const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (match_ || !failed_peer_ || now_ - failed_at_ > kFailedPeerSeconds) return std::nullopt;
  return failed_peer_;
}

ServiceCapabilities OnlineService::Capabilities() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return capabilities_;
}

OnlineProfile OnlineService::Profile() const {
  std::lock_guard<std::mutex> lock(mutex_);
  OnlineProfile profile;
  profile.signed_in = settings_.enabled && Connected();
  profile.friend_code = friend_code_;
  // What the game shows as this player's gamertag: the Epic display name, or the account code when it is not shared.
  profile.name = display_name_.empty() ? friend_code_.substr(0, 15) : display_name_.substr(0, 15);
  return profile;
}

void OnlineService::OnMatchStarted(const MatchInfo& info) {
  if (offline_operation_) {
    // A delayed bridge event cannot acquire the simulation during a restore.
    Send(Purpose::kLeave, [&info](int seq) { return EncodeMatchLeave(seq, info.match); });
    Log("online match refused during offline reconstruction");
    return;
  }
  if (!GuestsCompatible(info.guest, info.build, config_.guest, config_.build)) {
    Log("online match refused: game versions differ");
    Send(Purpose::kLeave, [&info](int seq) { return EncodeMatchLeave(seq, info.match); });
    Notice(Tr("Game versions do not match."));
    return;
  }
  match_ = info;
  waiting_session_.clear();
  room_end_reason_.clear();
  ++match_generation_;
  match_secret_ = info.secret;
  PublishSecret();
  peer_.reset();
  assignment_.reset();
  peer_lost_ = false;
  failed_peer_.reset();
  hosting_.reset();
  hosting_session_.clear();
  StopPlayerMatchSearch();
  joining_ = false;
  in_waiting_room_ = false;
  signaling_ended_ = false;
  assignment_end_reason_.clear();
  Log(std::string("online match created role=") + RoleName(info.role == "host") + " guest=" + info.guest);
  Log(std::string("player_match ") + (info.role == "host" ? "host" : "join") + " ready peer=" + info.peer_player);
  Notice(Tr("Connecting to ") + info.peer_name + "...");
  SendEndpoint();
}

void OnlineService::OnPeer(const PeerInfo& peer) {
  if (!match_ || peer.match != match_->match || peer.role == match_->role) return;
  NetplayAssignment assignment;
  assignment.host = match_->role == "host";
  assignment.peer_ip = ChoosePeerAddress(config_.lan, peer);
  assignment.peer_port = peer.port;
  assignment.guest = config_.guest;
  assignment.generation = match_generation_;
  const bool changed = !assignment_ || assignment_->peer_ip != assignment.peer_ip ||
                       assignment_->peer_port != assignment.peer_port;
  peer_ = peer;
  assignment_ = assignment;
  if (!changed) return;
  Log(std::string("online signaling complete role=") + RoleName(assignment.host) +
      " same_network=" + (peer.same_network ? "true" : "false") + " peer_port=" + std::to_string(peer.port));
  Log("signaling peer raw_address=" + peer.ip + " raw_port=" + std::to_string(peer.port));
  uint32_t parsed_address = 0;
  const netplay::PeerAddressKind kind = netplay::ParsePeerAddress(assignment.peer_ip, parsed_address);
  Log(std::string("signaling peer parsed family=") + netplay::PeerAddressKindName(kind));
  Log("signaling peer endpoint=" +
      (netplay::UsableAddress(kind) ? net::IpText(parsed_address) + ":" + std::to_string(assignment.peer_port) : "none"));
  Notice(Tr("Connected with ") + peer.name + ".");
}

void OnlineService::OnMatchEnded(const std::string& reason) {
  Log("online match ended reason=" + reason);
  if (reason == "native_rotation" && match_ && !match_->tournament && !match_->casual_duel) {
    waiting_session_ = match_->match;
    ClearMatch();
    in_waiting_room_ = true;
    return;
  }
  if (link_ == NetplayLink::kConnected || link_ == NetplayLink::kFighting) {
    // Existing signaling messages can also describe a failed signaling path.
    // Only explicit authoritative membership reasons terminate live gameplay.
    if (reason == "left" || reason == "closed" || reason == "member_disconnected" || reason == "kicked")
      assignment_end_reason_ = reason;
    signaling_ended_ = true;
    return;
  }
  const std::string name = match_ ? match_->peer_name : std::string();
  MarkMatchFailed("match_ended_" + reason);
  ClearMatch();
  Notice(reason == "disconnect" ? name + Tr(" disconnected.") : name + Tr(" left the match."));
}

void OnlineService::ClearMatch() {
  match_.reset();
  match_secret_.reset();
  PublishSecret();
  peer_.reset();
  assignment_.reset();
  peer_lost_ = false;
  signaling_ended_ = false;
  assignment_end_reason_.clear();
}

void OnlineService::OnLinkLost(const std::string& why, double now) {
  Log("online worker disconnected reason=" + why);
  if (channel_) channel_->Close();
  channel_.reset();
  pending_.clear();
  const bool was_online = step_ == Step::kOnline;
  step_ = Step::kIdle;
  hosting_session_.clear();
  joining_ = false;
  in_waiting_room_ = false;
  if (was_online) Notice(Tr("Connection lost. Reconnecting..."));
  const bool known = !friend_code_.empty();
  connection_ = known ? Connection::kChecking : Connection::kOffline;
  connection_text_ = known ? Tr("Reconnecting") : DescribeServiceError("unreachable");
  retry_at_ = now + retry_delay_;
  retry_delay_ = std::min(retry_delay_ * 2, kMaxRetrySeconds);
}

void OnlineService::LeaveMatch(bool keep_casual_room) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!match_) return;
  const std::string id = match_->match;
  const bool keep = keep_casual_room && match_->role == "host" && !match_->tournament && !match_->casual_duel;
  if (Connected()) Send(Purpose::kLeave, [&id, keep](int seq) { return EncodeMatchLeave(seq, id, keep); });
  ClearMatch();
  // The bridge kept this Casual room. Remember membership until the player
  // leaves it, so native SessionDelete can still send pm.cancel.
  in_waiting_room_ = keep;
}

void OnlineService::SetNetplayLink(NetplayLink link, std::optional<int> rtt_ms) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (offline_operation_ && link != NetplayLink::kNone) offline_interrupted_ = true;
  const NetplayLink before = link_;
  link_ = link;
  rtt_ms_ = rtt_ms;
  if (before == link) return;
  ReportNetplayEdge(before, link);
}

void OnlineService::ReportNetplayEdge(NetplayLink before, NetplayLink after) {
  const bool was_up = before >= NetplayLink::kConnected;
  const bool is_up = after >= NetplayLink::kConnected;
  if (match_ && Connected() && was_up != is_up) {
    const std::string id = match_->match;
    Send(Purpose::kReady, [&id, is_up](int seq) { return EncodeMatchReady(seq, id, is_up); });
  }
  if (after == NetplayLink::kNone && signaling_ended_) ClearMatch();
}

void OnlineService::Send(Purpose purpose, const std::function<std::string(int)>& encode, const std::string& player) {
  if (!channel_ || step_ == Step::kIdle || step_ == Step::kOpening) return;
  const int seq = next_seq_++;
  pending_[seq] = {purpose, player, search_epoch_, now_};
  channel_->Send(encode(seq));
}

void OnlineService::SendLocked(const std::string& text) {
  if (channel_) channel_->Send(text);
}

// The match's ports and this PC's addresses, for a service that tells the peer; the EOS bridge answers with its own.
void OnlineService::SendEndpoint() {
  if (!match_) return;
  const uint16_t port = match_->role == "host" ? config_.host_port : config_.join_port;
  Send(Purpose::kEndpoint, [this, port](int seq) { return EncodeMatchEndpoint(seq, match_->match, port, config_.lan); });
}

void OnlineService::MarkMatchFailed(const std::string& reason) {
  if (!match_) return;
  failed_peer_ = ActivePeer{match_->match, match_->peer_player, match_->role == "host", match_->peer_name, match_->tournament, match_->casual_duel};
  failed_at_ = now_;
  (void)reason;
}

void OnlineService::Notice(const std::string& text) {
  notices_.push_back(text);
  notice_at_ = now_;
}

void OnlineService::Log(const std::string& line) {
  if (config_.log) config_.log(line);
}

SecretCapabilities OnlineService::CurrentSecret() const {
  return config_.secret ? config_.secret().Normalized() : SecretCapabilities{};
}

void OnlineService::PumpSecret() {
  const SecretCapabilities current = CurrentSecret();
  if (!(current == local_secret_)) {
    local_secret_ = current;
    PublishSecret();
  }
  if (current == announced_secret_ || secret_in_flight_ || now_ < secret_retry_at_ || !capabilities_.secret_characters) {
    return;
  }
  secret_in_flight_ = true;
  secret_sent_ = current;
  Send(Purpose::kSecretUpdate, [&current](int seq) { return EncodeSecretUpdate(seq, current); });
}

void OnlineService::SetMatchSecret(const std::optional<MatchSecrets>& secret) {
  match_secret_ = secret;
  PublishSecret();
}

// A peer that dropped out leaves the room's secrets off until it is back; a match that ended leaves none at all.
void OnlineService::PublishSecret() {
  const bool live = match_ && !peer_lost_ && match_secret_;
  const SecretSet effective = live ? VerifiedSecrets(local_secret_, *match_secret_) : SecretSet{};
  secret_effective_.store(effective.Bits(), std::memory_order_relaxed);
  std::optional<SecretCapabilities> peer;
  if (match_ && match_secret_) peer = match_secret_->peer;
  if (secret_logged_ && local_secret_ == logged_local_ && peer == logged_peer_ && effective == logged_effective_) return;
  const auto flag = [](bool value) { return value ? 1 : 0; };
  if (!secret_logged_ || !(local_secret_ == logged_local_)) {
    Log("online secret-cap local akuma=" + std::to_string(flag(local_secret_.enabled.akuma)) +
        " evil=" + std::to_string(flag(local_secret_.enabled.evil_ryu)) +
        " violent=" + std::to_string(flag(local_secret_.enabled.violent_ken)));
  }
  if (peer && !(peer == logged_peer_)) {
    Log("online secret-cap peer akuma=" + std::to_string(flag(peer->enabled.akuma)) +
        " evil=" + std::to_string(flag(peer->enabled.evil_ryu)) +
        " violent=" + std::to_string(flag(peer->enabled.violent_ken)) +
        " supports=" + std::to_string(peer->supports.Bits()));
  }
  if (live && !(match_secret_->effective == effective)) {
    Log("online secret-cap service answer overridden service=" + std::to_string(match_secret_->effective.Bits()) +
        " verified=" + std::to_string(effective.Bits()));
  }
  if (!secret_logged_ || !(effective == logged_effective_)) {
    Log("online secret-cap effective akuma=" + std::to_string(flag(effective.akuma)) +
        " evil=" + std::to_string(flag(effective.evil_ryu)) +
        " violent=" + std::to_string(flag(effective.violent_ken)));
  }
  secret_logged_ = true;
  logged_local_ = local_secret_;
  logged_peer_ = peer;
  logged_effective_ = effective;
}

std::pair<NetplayLink, std::optional<int>> OnlineService::netplay_info() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return {link_, rtt_ms_};
}

std::vector<std::string> OnlineService::TakeNotices() {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::string> out;
  out.swap(notices_);
  return out;
}

std::string OnlineService::TakeRoomEndReason() {
  std::lock_guard<std::mutex> lock(mutex_);
  std::string result;
  result.swap(room_end_reason_);
  return result;
}

std::string OnlineService::AssignmentEndReason(uint32_t generation) const {
  std::lock_guard<std::mutex> lock(mutex_);
  return assignment_ && assignment_->generation == generation ? assignment_end_reason_ : std::string{};
}

std::optional<NetplayAssignment> OnlineService::Assignment() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return assignment_;
}

}  // namespace ssf2t::online
