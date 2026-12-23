#include "online/protocol.h"

#include <algorithm>

#include "localization/ui_text.h"
#include "updater/json.h"

namespace ssf2t::online {
namespace json = trg::update::json;
namespace {

constexpr char kLoopback[] = "127.0.0.1";

std::string Quote(std::string_view text) {
  std::string out = "\"";
  for (const char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          static constexpr char kHex[] = "0123456789abcdef";
          out += "\\u00";
          out += kHex[(c >> 4) & 0x0F];
          out += kHex[c & 0x0F];
        } else {
          out += c;
        }
    }
  }
  return out + "\"";
}

std::string Envelope(const char* op, int seq, const std::string& fields = {}) {
  return std::string("{\"op\":") + Quote(op) + ",\"seq\":" + std::to_string(seq) + fields + "}";
}

std::string WithMatch(const char* op, int seq, const std::string& match, const std::string& more = {}) {
  return Envelope(op, seq, ",\"match\":" + Quote(match) + more);
}

std::string StringOf(const json::Value* v) { return v && v->IsString() ? v->AsString() : std::string(); }
bool BoolOf(const json::Value* v, bool fallback) { return v && v->IsBool() ? v->AsBool() : fallback; }
int IntOf(const json::Value* v) {
  const auto n = v && v->IsNumber() ? v->AsInt64() : std::nullopt;
  return n ? int(*n) : 0;
}

std::optional<PlayerMatchAd> ReadPlayerMatch(const json::Value& row) {
  if (!row.IsObject()) return std::nullopt;
  PlayerMatchAd ad;
  ad.session = StringOf(row.Find("session"));
  ad.player = StringOf(row.Find("player"));
  ad.name = StringOf(row.Find("name"));
  ad.guest = StringOf(row.Find("guest"));
  ad.build = IntOf(row.Find("build"));
  ad.slots = IntOf(row.Find("slots"));
  ad.platform = StringOf(row.Find("platform"));
  ad.qos = StringOf(row.Find("qos"));
  if (const json::Value* ping = row.Find("ping"); ping && ping->IsNumber()) ad.ping_ms = std::max(IntOf(ping), -1);
  if (const json::Value* tier = row.Find("tier"); tier && tier->IsNumber()) ad.tier = std::max(IntOf(tier), 0);
  ad.version = StringOf(row.Find("version"));
  if (const json::Value* rules = row.Find("rules"); rules && rules->IsObject()) {
    for (const auto& [key, value] : rules->AsObject()) {
      if (value.IsNumber()) ad.rules.emplace_back(key, IntOf(&value));
    }
  }
  if (ad.session.empty() || ad.player.empty() || ad.guest.empty()) return std::nullopt;
  return ad;
}

std::optional<std::vector<PlayerMatchAd>> ReadPlayerMatches(const json::Value* v) {
  if (!v || !v->IsArray()) return std::nullopt;
  std::vector<PlayerMatchAd> out;
  for (const json::Value& row : v->AsArray()) {
    std::optional<PlayerMatchAd> ad = ReadPlayerMatch(row);
    if (!ad) return std::nullopt;
    out.push_back(std::move(*ad));
  }
  // Closest skill tier first (Ranked; 0 for every room otherwise), then lowest ping (the order of the Custom Match list
  // and of Find Match); an unmeasured room goes last in its tier. The tier is never overridden by the ping.
  std::stable_sort(out.begin(), out.end(), [](const PlayerMatchAd& a, const PlayerMatchAd& b) {
    if (a.tier != b.tier) return a.tier < b.tier;
    return a.ping_ms >= 0 && (b.ping_ms < 0 || a.ping_ms < b.ping_ms);
  });
  return out;
}

SecretSet ReadSecretSet(const json::Value* v) {
  SecretSet set;
  if (!v || !v->IsObject()) return set;
  set.akuma = BoolOf(v->Find(SecretKey(SecretCharacter::kAkuma)), false);
  set.evil_ryu = BoolOf(v->Find(SecretKey(SecretCharacter::kEvilRyu)), false);
  set.violent_ken = BoolOf(v->Find(SecretKey(SecretCharacter::kViolentKen)), false);
  return set;
}

std::optional<MatchSecrets> ReadMatchSecrets(const json::Value* v) {
  if (!v || !v->IsObject()) return std::nullopt;
  const json::Value* peer = v->Find("peer");
  MatchSecrets secrets;
  if (peer && peer->IsObject()) {
    secrets.peer.supports = ReadSecretSet(peer->Find("supports"));
    secrets.peer.enabled = ReadSecretSet(peer->Find("enabled"));
    secrets.peer = secrets.peer.Normalized();
  }
  secrets.effective = ReadSecretSet(v->Find("effective"));
  return secrets;
}

std::string SecretSetJson(const SecretSet& set) {
  return std::string("{\"") + SecretKey(SecretCharacter::kAkuma) + "\":" + (set.akuma ? "true" : "false") + ",\"" +
         SecretKey(SecretCharacter::kEvilRyu) + "\":" + (set.evil_ryu ? "true" : "false") + ",\"" +
         SecretKey(SecretCharacter::kViolentKen) + "\":" + (set.violent_ken ? "true" : "false") + "}";
}

std::string SecretJson(const SecretCapabilities& secret) {
  return "{\"supports\":" + SecretSetJson(secret.supports) + ",\"enabled\":" + SecretSetJson(secret.enabled) + "}";
}

ServiceCapabilities ReadCapabilities(const json::Value& v) {
  ServiceCapabilities caps;
  caps.announced = true;
  caps.protocol_version = IntOf(v.Find("protocol_version"));
  caps.worker_build = StringOf(v.Find("worker_build"));
  caps.tournament = BoolOf(v.Find("tournament"), false);
  caps.secret_characters = BoolOf(v.Find("secret_characters"), false);
  return caps;
}

bool ReadMatch(const json::Value& v, MatchInfo& out) {
  out.match = StringOf(v.Find("match"));
  out.session = StringOf(v.Find("session"));
  out.role = StringOf(v.Find("role"));
  out.guest = StringOf(v.Find("guest"));
  out.build = IntOf(v.Find("build"));
  if (const json::Value* peer = v.Find("peer"); peer && peer->IsObject()) {
    out.peer_player = StringOf(peer->Find("player"));
    out.peer_name = StringOf(peer->Find("name"));
  }
  out.tournament = BoolOf(v.Find("tournament"), false);
  out.casual_duel = BoolOf(v.Find("casual_duel"), false);
  out.secret = ReadMatchSecrets(v.Find("secret"));
  return !out.match.empty() && (out.role == "host" || out.role == "join") && !out.guest.empty();
}

bool IsLoopback(const std::string& ip) { return ip.rfind("127.", 0) == 0; }

}  // namespace

std::optional<PlayerMatchAd> DecodePlayerMatchAd(const json::Value& row) { return ReadPlayerMatch(row); }

std::optional<ServerMessage> DecodeServerMessage(std::string_view text) {
  const std::optional<json::Value> root = json::Parse(text);
  if (!root || !root->IsObject()) return std::nullopt;
  ServerMessage message;
  if (root->Find("re")) {
    message.kind = ServerMessage::Kind::kResponse;
    message.seq = IntOf(root->Find("re"));
    message.code = StringOf(root->Find("code"));
    if (message.code.empty()) return std::nullopt;
    message.friend_code = StringOf(root->Find("friend_code"));
    message.name = StringOf(root->Find("name"));
    message.sessions = ReadPlayerMatches(root->Find("sessions"));
    if (!root->Find("role")) message.session = StringOf(root->Find("session"));
    if (const json::Value* caps = root->Find("capabilities"); caps && caps->IsObject()) {
      message.capabilities = ReadCapabilities(*caps);
    }
    if (root->Find("match") && root->Find("role")) {
      MatchInfo info;
      if (!ReadMatch(*root, info)) return std::nullopt;
      message.match = info;
    } else {
      message.secret = ReadMatchSecrets(root->Find("secret"));
    }
    return message;
  }
  const std::string event = StringOf(root->Find("ev"));
  using Kind = ServerMessage::Kind;
  if (event == "match.created") {
    MatchInfo info;
    if (!ReadMatch(*root, info)) return std::nullopt;
    message.kind = Kind::kMatchCreated;
    message.match = info;
    return message;
  }
  if (event == "match.ended" || event == "match.ready" || event == "match.peer_lost" || event == "match.peer_back") {
    message.match_id = StringOf(root->Find("match"));
    if (message.match_id.empty()) return std::nullopt;
    message.kind = event == "match.ended" ? Kind::kMatchEnded
                   : event == "match.ready" ? Kind::kMatchReady
                   : event == "match.peer_lost" ? Kind::kMatchPeerLost : Kind::kMatchPeerBack;
    message.reason = StringOf(root->Find("reason"));
    message.ready = BoolOf(root->Find("ready"), false);
    return message;
  }
  if (event == "match.secret") {
    message.kind = Kind::kMatchSecret;
    message.match_id = StringOf(root->Find("match"));
    message.secret = ReadMatchSecrets(root->Find("secret"));
    return message.match_id.empty() || !message.secret ? std::nullopt : std::optional<ServerMessage>(message);
  }
  if (event == "match.peer") {
    message.kind = Kind::kMatchPeer;
    PeerInfo& peer = message.peer;
    peer.match = StringOf(root->Find("match"));
    peer.player = StringOf(root->Find("player"));
    peer.name = StringOf(root->Find("name"));
    peer.role = StringOf(root->Find("role"));
    peer.ip = StringOf(root->Find("ip"));
    const int port = IntOf(root->Find("port"));
    if (peer.match.empty() || port < 1 || port > 65535 || (peer.role != "host" && peer.role != "join") ||
        peer.ip.empty()) {
      return std::nullopt;
    }
    peer.port = uint16_t(port);
    peer.same_network = BoolOf(root->Find("same_network"), false);
    if (const json::Value* lan = root->Find("lan"); lan && lan->IsArray()) {
      for (const json::Value& ip : lan->AsArray()) {
        if (ip.IsString()) peer.lan.push_back(ip.AsString());
      }
    }
    return message;
  }
  return std::nullopt;
}

std::string EncodeHello(int seq, const HelloFields& hello) {
  return Envelope("hello", seq,
                 ",\"proto\":" + std::to_string(kLobbyProtocol) + ",\"game\":" + Quote(kGameId) +
                     ",\"guest\":" + Quote(hello.guest) + ",\"build\":" + std::to_string(hello.build) +
                     ",\"version\":" + Quote(hello.version) + ",\"platform\":" + Quote(hello.platform) +
                     ",\"secret\":" + SecretJson(hello.secret.Normalized()));
}

std::string EncodeSecretUpdate(int seq, const SecretCapabilities& secret) {
  return Envelope("secret.update", seq, ",\"secret\":" + SecretJson(secret.Normalized()));
}

std::string EncodePlayerMatchHost(int seq, const PlayerMatchRules& rules, const std::string& qos_hex, PlayerMatchSlots slots) {
  if (!slots.Valid()) return {};
  std::string object = "{";
  for (size_t i = 0; i < rules.size(); ++i) {
    object += (i ? "," : "") + Quote(rules[i].first) + ":" + std::to_string(rules[i].second);
  }
  const std::string qos = qos_hex.empty() ? std::string() : ",\"qos\":" + Quote(qos_hex);
  const std::string reserved = slots.reserved ? ",\"private_slots\":" + std::to_string(slots.reserved) : "";
  return Envelope("pm.host", seq, ",\"slots\":" + std::to_string(slots.total) + reserved + ",\"rules\":" + object + "}" + qos);
}

std::string EncodePlayerMatchCancel(int seq) { return Envelope("pm.cancel", seq); }
std::string EncodePlayerMatchSearch(int seq) { return Envelope("pm.search", seq); }
std::string EncodePlayerMatchJoin(int seq, const std::string& session) {
  return Envelope("pm.join", seq, ",\"session\":" + Quote(session));
}

std::string EncodeMatchEndpoint(int seq, const std::string& match, uint16_t port, const std::vector<std::string>& lan) {
  std::string list = "[";
  for (size_t i = 0; i < lan.size(); ++i) list += (i ? "," : "") + Quote(lan[i]);
  return WithMatch("match.endpoint", seq, match, ",\"port\":" + std::to_string(port) + ",\"lan\":" + list + "]");
}

std::string EncodeMatchReady(int seq, const std::string& match, bool ready) {
  return WithMatch("match.ready", seq, match, std::string(",\"ready\":") + (ready ? "true" : "false"));
}

std::string EncodeMatchLeave(int seq, const std::string& match, bool keep_casual_room) {
  return WithMatch("match.leave", seq, match, keep_casual_room ? ",\"keep_casual_room\":true" : "");
}
std::string EncodeMatchResume(int seq, const std::string& match) { return WithMatch("match.resume", seq, match); }

std::string HexOf(const std::vector<uint8_t>& bytes) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string text;
  for (const uint8_t b : bytes) {
    text += kHex[b >> 4];
    text += kHex[b & 0xF];
  }
  return text;
}

std::vector<uint8_t> BytesOfHex(std::string_view hex) {
  const auto digit = [](char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
  };
  std::vector<uint8_t> bytes;
  if (hex.size() % 2) return bytes;
  for (size_t i = 0; i < hex.size(); i += 2) {
    const int hi = digit(hex[i]), lo = digit(hex[i + 1]);
    if (hi < 0 || lo < 0) return {};
    bytes.push_back(uint8_t(hi << 4 | lo));
  }
  return bytes;
}

std::string DescribeServiceError(const std::string& code) {
  if (code == "peer_timeout") return Tr("The opponent did not finish connecting.");
  if (code == "no_player_match") return Tr("The lobby is no longer available.");
  if (code == "version_mismatch") return Tr("Game versions do not match.");
  if (code == "busy") return Tr("One of you is already in a match.");
  if (code == "rate_limited" || code == "limit") return Tr("Too many requests. Try again in a moment.");
  if (code == "proto") return Tr("The online service needs a different version of the game.");
  if (code == "unauthorized" || code == "bad_game" || code == "bad_guest") return Tr("The online service did not accept this game.");
  if (code == "unreachable" || code == "link_lost" || code == "timeout") return Tr("Unable to reach online service.");
  return std::string(Tr("The online service refused the request (")) + code + ").";
}

bool GuestsCompatible(const std::string& guest_a, int build_a, const std::string& guest_b, int build_b) {
  return guest_a == guest_b && build_a == build_b;
}

std::string ChoosePeerAddress(const std::vector<std::string>& mine, const PeerInfo& peer) {
  if (!peer.same_network) return peer.ip;
  std::vector<std::string> remote_private;
  for (const std::string& ip : peer.lan) {
    if (!IsLoopback(ip)) remote_private.push_back(ip);
  }
  for (const std::string& ip : remote_private) {
    if (std::find(mine.begin(), mine.end(), ip) != mine.end()) return kLoopback;
  }
  return remote_private.empty() ? kLoopback : remote_private.front();
}

}  // namespace ssf2t::online
