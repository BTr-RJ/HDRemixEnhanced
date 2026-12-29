#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "online/secret_characters.h"
#include "online/player_match_slots.h"

namespace trg::update::json {
class Value;
}

namespace ssf2t::online {

inline constexpr int kLobbyProtocol = 3;
// Build value in EOS bridge match metadata. The rollback handshake versions its snapshots separately.
// EOS discovery keeps its existing schema; the native Hello rejects incompatible
// simulation builds before frame zero or any fight inputs (netplay/packet.h).
inline constexpr uint16_t kLobbyMatchBuild = 3;
inline constexpr char kGameId[] = "ssf2t-hd-remix-pc";
inline constexpr char kGuestBase013[] = "base013";
inline constexpr char kGuestTu023[] = "tu023";

// The game's Player Match settings that both sides must agree on, as small named integers.
using PlayerMatchRules = std::vector<std::pair<std::string, int>>;

// A friend's advertised Player Match, as a search returns it.
struct PlayerMatchAd {
  std::string session;
  std::string player;
  std::string name;
  std::string guest;
  int build = 0;
  int slots = 2;
  PlayerMatchRules rules;
  std::string qos;  // the host's QoS listen data, lower-case hex
  int ping_ms = -1;  // measured by a probe of this room; -1 without a valid measurement
  int tier = 0;      // skill distance in steps (Ranked): a room in a lower tier is listed before any in a higher one
  std::string platform;
  std::string version;
};

struct MatchInfo {
  std::string match;
  std::string session;  // the Player Match it came from
  std::string role;     // "host" (Player 1, the Player Match owner) or "join" (Player 2)
  std::string guest;
  int build = 0;
  std::string peer_player;
  std::string peer_name;
  std::optional<MatchSecrets> secret;  // the room's secret characters; empty from a service that does not say
  bool tournament = false;
  bool casual_duel = false;
};

// What the service says it can do, in its hello answer.
struct ServiceCapabilities {
  bool announced = false;
  int protocol_version = 0;
  std::string worker_build;
  bool tournament = false;
  bool secret_characters = false;  // the bridge negotiates secret characters (hello secret, secret.update)
};

struct PeerInfo {
  std::string match;
  std::string player;
  std::string name;
  std::string role;
  std::string ip;
  uint16_t port = 0;
  std::vector<std::string> lan;
  bool same_network = false;
};

struct ServerMessage {
  enum class Kind {
    kResponse,
    kMatchCreated,
    kMatchPeer,
    kMatchEnded,
    kMatchReady,
    kMatchPeerLost,
    kMatchPeerBack,
    kMatchSecret,
  };
  Kind kind = Kind::kResponse;

  int seq = 0;
  std::string code;  // responses: "ok" or an error code
  std::string friend_code;  // the player's own code on the service; the EOS bridge answers with its Epic account
  std::string name;         // the Epic display name, when the bridge knows it and the player allows it to be shown
  std::string session;  // pm.host
  std::optional<std::vector<PlayerMatchAd>> sessions;  // pm.search
  std::optional<MatchInfo> match;

  std::string reason;  // match.ended
  std::string match_id;
  bool ready = false;
  PeerInfo peer;
  std::optional<ServiceCapabilities> capabilities;  // hello
  std::optional<MatchSecrets> secret;               // match.secret, and the answer to secret.update inside a match
};

// Nothing for text that is not a known, well-formed server message.
std::optional<ServerMessage> DecodeServerMessage(std::string_view text);
// One room as the bridge describes it (search results, and the room a friend's invitation or presence leads to).
std::optional<PlayerMatchAd> DecodePlayerMatchAd(const trg::update::json::Value& row);

struct HelloFields {
  std::string guest;
  int build = 0;
  std::string version;
  std::string platform;
  SecretCapabilities secret;  // the secret characters this client understands and has turned on
};

std::string EncodeHello(int seq, const HelloFields& hello);
// The same capabilities again after the player changed an option while signed in.
std::string EncodeSecretUpdate(int seq, const SecretCapabilities& secret);
std::string EncodePlayerMatchHost(int seq, const PlayerMatchRules& rules, const std::string& qos_hex = {}, PlayerMatchSlots slots = {});
std::string EncodePlayerMatchCancel(int seq);
std::string EncodePlayerMatchSearch(int seq);
std::string EncodePlayerMatchJoin(int seq, const std::string& session);
// `port` is the gameplay socket's local port.
std::string EncodeMatchEndpoint(int seq, const std::string& match, uint16_t port, const std::vector<std::string>& lan);
std::string EncodeMatchReady(int seq, const std::string& match, bool ready);
std::string EncodeMatchLeave(int seq, const std::string& match, bool keep_casual_room = false);
std::string EncodeMatchResume(int seq, const std::string& match);

std::string HexOf(const std::vector<uint8_t>& bytes);
std::vector<uint8_t> BytesOfHex(std::string_view hex);

// User-facing sentence for a service error code.
std::string DescribeServiceError(const std::string& code);

// The same rule the fight handshake enforces: same recompiled image and same netplay build.
bool GuestsCompatible(const std::string& guest_a, int build_a, const std::string& guest_b, int build_b);

// The address the joiner uses for the host's gameplay port. `mine` are this PC's own LAN candidates.
std::string ChoosePeerAddress(const std::vector<std::string>& mine, const PeerInfo& peer);

}  // namespace ssf2t::online
