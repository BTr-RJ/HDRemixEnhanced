#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "online/fight_telemetry.h"
#include "online/lobby_channel.h"
#include "online/protocol.h"
#include "online/secret_characters.h"

namespace ssf2t::online {

struct ServiceConfig {
  std::string url;  // empty: no service. The only channel is the EOS bridge ("eos-menu"); there is no default server.
  std::string guest = kGuestBase013;
  int build = 1;
  std::string version;   // the port version the opponent sees
  std::string platform;  // Windows or Linux
  uint16_t host_port = 7001;
  uint16_t join_port = 7002;
  std::vector<std::string> lan;  // this PC's own addresses, offered to a peer on the same network
  std::function<void(const std::string&)> log;
  ChannelFactory open_channel;
  // The secret characters this client understands and has turned on, read again every update. Empty: none.
  std::function<SecretCapabilities()> secret;
};

struct UserSettings {
  bool enabled = false;
};

enum class Connection { kOff, kChecking, kOnline, kOffline, kError };

// How the existing fight session should connect, once the peer's endpoint is known.
struct NetplayAssignment {
  bool host = false;
  std::string peer_ip;
  uint16_t peer_port = 0;
  std::string guest;
  bool relay = false;  // the EOS bridge carries the path itself: a match is never relayed through a service
  uint32_t generation = 0;  // this process's count of matches; a session never outlives its match
};

// What the game's WAIT_FOR_PLAYER_LIST timer should do while a match is being established. The EOS bridge establishes
// the path before the match is announced, so the game's own timer is never replaced.
enum class GuestWait { kUnmanaged, kProgressing, kFailed };

inline constexpr uint32_t kWaitForPlayerListOp = 6;

// The game's op timer check (its answer is `game_expired`) as it applies to the lobby's wait for the host's player list.
inline bool WaitTimerExpired(uint32_t current_op, GuestWait wait, bool game_expired) {
  if (current_op != kWaitForPlayerListOp || wait == GuestWait::kUnmanaged) return game_expired;
  return wait == GuestWait::kFailed;
}

// What the fight runtime reports about its UDP session.
enum class NetplayLink { kNone, kConnecting, kConnected, kFighting };

// Who this player is on the service right now, for the game's title-local LIVE profile. `name` is what the game shows
// for the local gamertag: the same account code the opponent sees, cut to what the game's name buffer holds.
struct OnlineProfile {
  bool signed_in = false;
  std::string friend_code;
  std::string name;
};

// The other player of the current Player Match, once the service has paired the two.
struct ActivePeer {
  std::string match;
  std::string peer_player;
  bool host = false;
  std::string peer_name;  // the opponent's Epic display name; empty when the bridge did not give one
  bool tournament = false;
  bool casual_duel = false;
};

// The player's connection to the online service, which today is the EOS bridge: Player Match advertisements and the
// match two players are paired into. It signals; fights never pass through it. Thread-safe.
class OnlineService {
 public:
  explicit OnlineService(ServiceConfig config);
  ~OnlineService();
  OnlineService(const OnlineService&) = delete;
  OnlineService& operator=(const OnlineService&) = delete;

  void SetGuest(const std::string& guest, int build);
  void Apply(const UserSettings& settings);
  // Every frame, from whichever thread is presenting.
  void Update(double now);

  // Advertises this player's Player Match until cancelled or joined.
  void HostPlayerMatch(const PlayerMatchRules& rules, PlayerMatchSlots slots = {});
  void CancelPlayerMatch();
  // The game's QoS listen data for its hosted Player Match; QoS probes of other players return it.
  void SetPlayerMatchQos(const std::vector<uint8_t>& data);
  // While on, the open Player Matches are fetched again every few seconds; PlayerMatchResults() holds the last answer.
  void SetPlayerMatchSearch(bool on);
  std::vector<PlayerMatchAd> PlayerMatchResults() const;
  // One guest search call. The service is asked again when its last answer is no longer fresh and no search is under
  // way; while `pending`, the answer for `epoch` is on its way and the guest must not be told "no match" yet.
  struct PlayerMatchSearchWait {
    uint32_t epoch = 0;
    bool pending = false;
  };
  PlayerMatchSearchWait AskPlayerMatchSearch();
  bool PlayerMatchSearchPending(uint32_t epoch) const;
  // Empty once `epoch` was left, joined or replaced by a newer search.
  std::vector<PlayerMatchAd> PlayerMatchResults(uint32_t epoch) const;
  // False when the session is not among the last results or this player is not connected.
  bool JoinPlayerMatch(const std::string& session);
  // A room the Epic social layer made joinable (an accepted invitation, a friend's open room): it becomes the only
  // result, so JoinPlayerMatch() takes it like a room found by a search.
  void AddKnownRoom(const PlayerMatchAd& ad);
  enum class SwitchResult { kReady, kConfirm, kWaiting, kUnavailable };
  SwitchResult PrepareRoomSwitch(bool confirmed);
  // The game's own invite flow counts accepted invitations: one more with every room added this way.
  uint32_t AcceptedInviteGeneration() const;
  bool SignedIn() const;
  OnlineProfile Profile() const;
  std::optional<ActivePeer> Peer() const;
  bool WaitingInPlayerMatch() const;
  bool PlayingPlayerMatchSeats() const;
  // The peer of the last match that ended because no connection could be made, for a while after it ended.
  std::optional<ActivePeer> FailedPeer() const;
  ServiceCapabilities Capabilities() const;
  // The secret characters both players of the current match have, or none outside one. Lock-free: read by game hooks.
  SecretSet SecretEffective() const { return SecretSet::FromBits(secret_effective_.load(std::memory_order_relaxed)); }
  // Never replaces the game's own lobby wait (see GuestWait).
  GuestWait GuestWaitState() const { return GuestWait::kUnmanaged; }
  void NoteGuestWaitComplete(bool connected) { (void)connected; }
  void LeaveMatch(bool keep_casual_room = false);
  // A line from the launcher page, in the same log.
  void LogLine(const std::string& line) { Log(line); }
  // From the fight runtime, every frame while it owns a session.
  void SetNetplayLink(NetplayLink link, std::optional<int> rtt_ms);
  // Fight telemetry went with the old service: nothing is kept, nothing is sent.
  bool ReportFight(const FightReport&) { return false; }

  // The fight session's link and measured round trip, without the cost of a full snapshot.
  std::pair<NetplayLink, std::optional<int>> netplay_info() const;
  std::vector<std::string> TakeNotices();
  std::optional<NetplayAssignment> Assignment() const;
  // Authoritative EOS membership termination for this exact assignment.
  // Temporary signaling/P2P loss is deliberately not terminal here.
  std::string AssignmentEndReason(uint32_t generation) const;
  // One-shot presentation reason for a spectator/waiting room without a duel.
  std::string TakeRoomEndReason();
  const std::string& url() const { return config_.url; }

  // Excludes session creation for an offline reconstruction. Sign-in/presence
  // may stay connected. The caller must also exclude guest and social-room
  // transitions; this lease covers this service, not the entire application.
  // Zero means busy. An old token cannot release a later operation.
  uint64_t TryBeginOfflineOperation();
  void EndOfflineOperation(uint64_t token);
  bool OfflineOperationActive() const;
  enum class ExternalSession : uint8_t { kGuestMenu, kSocialRoom, kInvitation, kTournament };
  // Reserve before sending a command from another online subsystem. Publish
  // observed lifetime changes separately; a late arrival invalidates a restore.
  bool ReserveExternalSession(ExternalSession source);
  void ObserveExternalSession(ExternalSession source, bool active);
  bool OfflineOperationValid(uint64_t token) const;

 private:
  enum class Step { kIdle, kOpening, kGreeting, kOnline };
  enum class Purpose {
    kHello, kPlayerMatchHost, kPlayerMatchCancel, kPlayerMatchSearch, kPlayerMatchJoin, kEndpoint, kReady, kLeave,
    kResume, kSecretUpdate
  };
  struct Pending {
    Purpose purpose = Purpose::kHello;
    std::string player;
    uint32_t search_epoch = 0;
    double sent_at = 0;
  };

  void OpenChannel(double now);
  void PumpChannel(double now);
  void OnEvent(const ChannelEvent& event, double now);
  void OnText(const std::string& text, double now);
  void OnResponse(const ServerMessage& message, double now);
  void OnServerEvent(const ServerMessage& message, double now);
  void OnGreeted(const ServerMessage& message, double now);
  void OnLinkLost(const std::string& why, double now);
  void OnMatchStarted(const MatchInfo& info);
  void OnPeer(const PeerInfo& peer);
  void OnMatchEnded(const std::string& reason);
  void PumpPlayerMatch();
  void SendPlayerMatchHost();
  void SendPlayerMatchSearch();
  void BeginPlayerMatchSearch();
  void StopPlayerMatchSearch();
  bool PlayerMatchSearchInFlight(double* sent_at) const;
  void ClearMatch();
  void Send(Purpose purpose, const std::function<std::string(int)>& encode, const std::string& player = {});
  void SendLocked(const std::string& text);
  SecretCapabilities CurrentSecret() const;
  void PumpSecret();
  void SetMatchSecret(const std::optional<MatchSecrets>& secret);
  void PublishSecret();
  bool Connected() const { return step_ == Step::kOnline; }
  void Notice(const std::string& text);
  void Log(const std::string& line);
  void Disable();
  void SendEndpoint();
  void MarkMatchFailed(const std::string& reason);
  void ReportNetplayEdge(NetplayLink before, NetplayLink after);

  ServiceConfig config_;
  mutable std::mutex mutex_;
  UserSettings settings_;
  uint64_t offline_operation_ = 0, offline_sequence_ = 0;
  uint8_t external_sessions_ = 0;
  bool offline_interrupted_ = false;

  Connection connection_ = Connection::kOff;
  std::string connection_text_;
  std::shared_ptr<LobbyChannel> channel_;
  std::shared_ptr<LobbyChannel> leaving_;
  ServiceCapabilities capabilities_;
  double leaving_deadline_ = 0;
  double now_ = 0;
  double step_deadline_ = 0;
  Step step_ = Step::kIdle;
  double retry_at_ = 0;
  double retry_delay_ = 1.0;
  int next_seq_ = 1;
  std::map<int, Pending> pending_;

  std::string display_name_;  // the Epic display name, when the service gave one
  uint32_t invite_generation_ = 0;
  std::string friend_code_;  // this player's code on the service
  std::optional<PlayerMatchRules> hosting_;
  PlayerMatchSlots hosting_slots_;
  std::string hosting_session_;
  std::string hosting_qos_;
  double next_host_refresh_ = 0;
  bool searching_ = false;
  double next_search_ = 0;
  std::vector<PlayerMatchAd> results_;
  int search_generation_ = 0;
  uint32_t search_epoch_ = 0;
  double search_answered_at_ = -1e9;
  bool joining_ = false;
  bool in_waiting_room_ = false;
  std::string waiting_session_, room_end_reason_;
  double notice_at_ = 0;
  std::vector<std::string> notices_;

  SecretCapabilities local_secret_;      // this client's capabilities as of the last update
  SecretCapabilities announced_secret_;  // the ones the service has been told
  SecretCapabilities secret_sent_;       // the update awaiting its answer
  bool secret_in_flight_ = false;
  double secret_retry_at_ = 0;
  std::optional<MatchSecrets> match_secret_;
  std::atomic<uint8_t> secret_effective_{0};
  bool secret_logged_ = false;
  SecretCapabilities logged_local_;
  std::optional<SecretCapabilities> logged_peer_;
  SecretSet logged_effective_;

  std::optional<MatchInfo> match_;
  std::optional<PeerInfo> peer_;
  std::optional<NetplayAssignment> assignment_;
  uint32_t match_generation_ = 0;
  bool peer_lost_ = false;
  bool signaling_ended_ = false;
  std::string assignment_end_reason_;
  NetplayLink link_ = NetplayLink::kNone;
  std::optional<int> rtt_ms_;
  std::optional<ActivePeer> failed_peer_;
  double failed_at_ = 0;
};

}  // namespace ssf2t::online
