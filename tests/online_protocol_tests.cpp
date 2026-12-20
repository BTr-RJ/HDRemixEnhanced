// Online protocol encoding and decoding: the requests and answers of the EOS menu channel, malformed input, version
// compatibility, the peer address choice and the Ranked ordering. Headless.
// Run: ssf2t_online_protocol_tests

#include <cstdio>
#include <optional>
#include <string>

#include "online/protocol.h"

using namespace ssf2t::online;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                 \
  do {                                                              \
    ++g_checks;                                                     \
    if (!(cond)) {                                                  \
      ++g_failures;                                                 \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
    }                                                               \
  } while (0)

bool Contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void TestRequestsAreWellFormed() {
  const std::string hello = EncodeHello(3, {"tu023", 1, "0.2.2", "Windows", {}});
  CHECK(hello.rfind("{\"op\":\"hello\",\"seq\":3,", 0) == 0);
  CHECK(Contains(hello, "\"proto\":3") && Contains(hello, "\"game\":\"ssf2t-hd-remix-pc\"") &&
        Contains(hello, "\"guest\":\"tu023\"") && Contains(hello, "\"build\":1") && Contains(hello, "\"version\":\"0.2.2\"") &&
        Contains(hello, "\"platform\":\"Windows\""));
  // Nothing that names the player leaves the game: the Epic account is the only identity.
  CHECK(!Contains(hello, "\"token\"") && !Contains(hello, "\"player\"") && !Contains(hello, "\"name\""));
  CHECK(EncodePlayerMatchHost(5, {{"rounds", 2}, {"timer", 1}}) ==
        "{\"op\":\"pm.host\",\"seq\":5,\"slots\":2,\"rules\":{\"rounds\":2,\"timer\":1}}");
  CHECK(EncodePlayerMatchHost(6, {}) == "{\"op\":\"pm.host\",\"seq\":6,\"slots\":2,\"rules\":{}}");
  CHECK(EncodePlayerMatchHost(6, {}, {}, {4, 2}) ==
        "{\"op\":\"pm.host\",\"seq\":6,\"slots\":4,\"private_slots\":2,\"rules\":{}}");
  CHECK(EncodePlayerMatchHost(6, {}, {}, {7, 0}).empty());
  CHECK(EncodePlayerMatchHost(6, {}, {}, {4, 4}).empty());
  CHECK(EncodePlayerMatchJoin(7, "00112233445566aa") == "{\"op\":\"pm.join\",\"seq\":7,\"session\":\"00112233445566aa\"}");
  CHECK(EncodePlayerMatchSearch(1) == "{\"op\":\"pm.search\",\"seq\":1}");
  CHECK(EncodePlayerMatchCancel(1) == "{\"op\":\"pm.cancel\",\"seq\":1}");
  const std::string endpoint = EncodeMatchEndpoint(6, "m1", 7001, {"127.0.0.1", "192.168.1.5"});
  CHECK(Contains(endpoint, "\"op\":\"match.endpoint\"") && Contains(endpoint, "\"match\":\"m1\"") &&
        Contains(endpoint, "\"port\":7001") && Contains(endpoint, "\"lan\":[\"127.0.0.1\",\"192.168.1.5\"]"));
  CHECK(!Contains(EncodeMatchLeave(1, "m1"), "keep_casual_room"));
  CHECK(Contains(EncodeMatchLeave(1, "m1", true), "\"keep_casual_room\":true"));
  CHECK(Contains(EncodeMatchReady(1, "m1", false), "\"ready\":false") && Contains(EncodeMatchLeave(1, "m1"), "match.leave") &&
        Contains(EncodeMatchResume(1, "m1"), "match.resume"));
}

void TestAnswersDecode() {
  auto ok = DecodeServerMessage("{\"re\":7,\"code\":\"ok\",\"friend_code\":\"ABCD-2345\"}");
  CHECK(ok && ok->kind == ServerMessage::Kind::kResponse && ok->seq == 7 && ok->code == "ok" && ok->friend_code == "ABCD-2345");
  auto accept = DecodeServerMessage(
      "{\"re\":9,\"code\":\"ok\",\"match\":\"m1\",\"role\":\"join\",\"guest\":\"base013\",\"build\":1,"
      "\"peer\":{\"player\":\"ABCD-2345\",\"name\":\"A\"},\"peer_lost\":false}");
  CHECK(accept && accept->match && accept->match->role == "join" && accept->match->peer_name == "A" && accept->match->build == 1);
  auto hosted = DecodeServerMessage("{\"re\":3,\"code\":\"ok\",\"session\":\"00112233445566aa\"}");
  CHECK(hosted && hosted->session == "00112233445566aa" && !hosted->match);
  auto search = DecodeServerMessage(
      "{\"re\":4,\"code\":\"ok\",\"sessions\":[{\"session\":\"00112233445566aa\",\"player\":\"ABCD-2345\",\"name\":\"A\","
      "\"guest\":\"tu023\",\"build\":1,\"slots\":2,\"rules\":{\"rounds\":2,\"timer\":1},\"platform\":\"Windows\","
      "\"version\":\"0.2.2\"}]}");
  CHECK(search && search->sessions && search->sessions->size() == 1);
  CHECK(search && (*search->sessions)[0].guest == "tu023" && (*search->sessions)[0].slots == 2 &&
        (*search->sessions)[0].rules == (PlayerMatchRules{{"rounds", 2}, {"timer", 1}}));
  CHECK(!DecodeServerMessage("{\"re\":4,\"code\":\"ok\",\"sessions\":[{\"player\":\"A\"}]}")->sessions);
  auto error = DecodeServerMessage("{\"re\":2,\"code\":\"version_mismatch\"}");
  CHECK(error && error->code == "version_mismatch" && !error->match);
  // The bridge says what it can do; one that says nothing has nothing.
  const auto greeted = DecodeServerMessage(
      "{\"re\":1,\"code\":\"ok\",\"friend_code\":\"ABCD-2345\",\"capabilities\":{\"protocol_version\":3,"
      "\"worker_build\":\"eos\",\"secret_characters\":true}}");
  CHECK(greeted && greeted->capabilities && greeted->capabilities->announced && greeted->capabilities->secret_characters);
  CHECK(greeted->capabilities->protocol_version == 3 && greeted->capabilities->worker_build == "eos");
  const auto silent = DecodeServerMessage("{\"re\":1,\"code\":\"ok\",\"friend_code\":\"ABCD-2345\"}");
  CHECK(silent && !silent->capabilities && !ServiceCapabilities{}.secret_characters);
}

// Ranked: a closer rating always lists first, whatever the ping; inside a tier the lower ping wins, unmeasured last.
void TestRankedOrderKeepsSkillAheadOfPing() {
  const auto room = [](const char* session, int tier, int ping) {
    return std::string("{\"session\":\"") + session + "\",\"player\":\"P-" + session + "\",\"name\":\"N\",\"guest\":\"tu023\",\"tier\":" +
           std::to_string(tier) + ",\"ping\":" + std::to_string(ping) + "}";
  };
  const auto ordered = DecodeServerMessage("{\"re\":4,\"code\":\"ok\",\"sessions\":[" + room("far-fast", 3, 10) + "," +
                                           room("near-slow", 0, 180) + "," + room("mid-fast", 1, 20) + "," + room("near-fast", 0, 40) +
                                           "," + room("near-unknown", 0, -1) + "]}");
  CHECK(ordered && ordered->sessions && ordered->sessions->size() == 5);
  if (ordered && ordered->sessions && ordered->sessions->size() == 5) {
    const auto& sessions = *ordered->sessions;
    CHECK(sessions[0].session == "near-fast" && sessions[1].session == "near-slow" && sessions[2].session == "near-unknown" &&
          sessions[3].session == "mid-fast" && sessions[4].session == "far-fast");
  }
  // Without a tier (Online Match) the order is by ping alone.
  const auto casual = DecodeServerMessage("{\"re\":4,\"code\":\"ok\",\"sessions\":[" + std::string("{\"session\":\"b\",\"player\":\"B\",\"guest\":\"tu023\",\"ping\":90}") +
                                          ",{\"session\":\"a\",\"player\":\"A\",\"guest\":\"tu023\",\"ping\":20}]}");
  CHECK(casual && casual->sessions && (*casual->sessions)[0].session == "a");
}

void TestEventsDecode() {
  using Kind = ServerMessage::Kind;
  auto peer = DecodeServerMessage(
      "{\"ev\":\"match.peer\",\"match\":\"m1\",\"player\":\"ABCD-2345\",\"name\":\"A\",\"role\":\"host\",\"ip\":\"203.0.113.9\","
      "\"port\":7001,\"lan\":[\"127.0.0.1\",\"192.168.1.9\"],\"same_network\":true}");
  CHECK(peer && peer->kind == Kind::kMatchPeer && peer->peer.port == 7001 && peer->peer.lan.size() == 2 && peer->peer.same_network);
  auto created = DecodeServerMessage(
      "{\"ev\":\"match.created\",\"match\":\"m1\",\"role\":\"host\",\"guest\":\"tu023\",\"build\":1,\"peer\":{\"player\":\"p\",\"name\":\"n\"}}");
  CHECK(created && created->kind == Kind::kMatchCreated && created->match && created->match->guest == "tu023");
  CHECK(DecodeServerMessage("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"left\"}")->kind == Kind::kMatchEnded);
  CHECK(DecodeServerMessage("{\"ev\":\"match.peer_lost\",\"match\":\"m1\"}")->kind == Kind::kMatchPeerLost);
  CHECK(DecodeServerMessage("{\"ev\":\"match.peer_back\",\"match\":\"m1\"}")->kind == Kind::kMatchPeerBack);
  CHECK(DecodeServerMessage("{\"ev\":\"match.ready\",\"match\":\"m1\",\"ready\":true}")->ready);
}

void TestMalformedMessagesAreRejected() {
  for (const char* text : {"", "x", "[]", "{}", "{\"re\":1}", "{\"ev\":5}", "{\"ev\":\"unknown\"}", "{\"ev\":\"match.peer\"}",
                           "{\"ev\":\"match.peer\",\"match\":\"m\",\"role\":\"join\",\"ip\":\"1.2.3.4\",\"port\":70000}",
                           "{\"ev\":\"match.peer\",\"match\":\"m\",\"role\":\"boss\",\"ip\":\"1.2.3.4\",\"port\":7001}",
                           "{\"ev\":\"match.created\",\"match\":\"m\",\"role\":\"join\"}", "{\"ev\":\"match.ended\"}",
                           // What the old service sent no longer exists here.
                           "{\"ev\":\"friend.status\",\"friend\":{\"player\":\"ABCD-2345\",\"name\":\"A\"}}",
                           "{\"ev\":\"invite\",\"invite\":{\"id\":\"i1\",\"session\":\"s\",\"player\":\"p\",\"guest\":\"tu023\"}}",
                           "{\"ev\":\"match.transport\",\"match\":\"m1\",\"transport\":\"relay\"}",
                           "{\"ev\":\"relay.closed\",\"match\":\"m1\"}"}) {
    CHECK(!DecodeServerMessage(text));
  }
}

void TestVersionCompatibility() {
  CHECK(GuestsCompatible(kGuestBase013, 1, kGuestBase013, 1));
  CHECK(GuestsCompatible(kGuestTu023, 1, kGuestTu023, 1));
  CHECK(!GuestsCompatible(kGuestBase013, 1, kGuestTu023, 1));
  CHECK(!GuestsCompatible(kGuestTu023, 1, kGuestBase013, 1));
  CHECK(!GuestsCompatible(kGuestBase013, 1, kGuestBase013, 2));
  CHECK(DescribeServiceError("version_mismatch") == "Game versions do not match.");
}

void TestPeerAddressChoice() {
  const std::vector<std::string> mine = {"127.0.0.1", "192.168.1.5"};
  PeerInfo remote;
  remote.ip = "203.0.113.9";
  remote.lan = {"127.0.0.1", "10.0.0.4"};
  CHECK(ChoosePeerAddress(mine, remote) == "203.0.113.9");
  remote.same_network = true;
  CHECK(ChoosePeerAddress(mine, remote) == "10.0.0.4");
  remote.lan = {"127.0.0.1", "192.168.1.5"};
  CHECK(ChoosePeerAddress(mine, remote) == "127.0.0.1");
  remote.lan = {"127.0.0.1"};
  CHECK(ChoosePeerAddress(mine, remote) == "127.0.0.1");
}

void TestSecretCharactersOnTheWire() {
  SecretCapabilities caps;
  caps.supports = {true, true};
  caps.enabled = {true, false};
  HelloFields fields;
  fields.guest = "base013";
  fields.secret = caps;
  const std::string hello = EncodeHello(1, fields);
  CHECK(Contains(hello, "\"secret\":{\"supports\":{\"akuma\":true,\"evil_ryu\":true,\"violent_ken\":false},\"enabled\":{\"akuma\":true,"
                        "\"evil_ryu\":false,\"violent_ken\":false}}"));
  // A client that supports nothing says so, and cannot enable what it does not support.
  CHECK(Contains(EncodeHello(1, HelloFields{}), "\"secret\":{\"supports\":{\"akuma\":false,\"evil_ryu\":false,\"violent_ken\":false},"
                                                "\"enabled\":{\"akuma\":false,\"evil_ryu\":false,\"violent_ken\":false}}"));
  SecretCapabilities lying;
  lying.enabled = {true, true};
  CHECK(Contains(EncodeHello(1, [&] { HelloFields f; f.secret = lying; return f; }()), "\"enabled\":{\"akuma\":false,"
                                                                                       "\"evil_ryu\":false,\"violent_ken\":false}"));
  CHECK(EncodeSecretUpdate(4, caps) == "{\"op\":\"secret.update\",\"seq\":4,\"secret\":{\"supports\":{\"akuma\":true,"
                                       "\"evil_ryu\":true,\"violent_ken\":false},\"enabled\":{\"akuma\":true,\"evil_ryu\":false,\"violent_ken\":false}}}");

  const auto greeting = DecodeServerMessage("{\"re\":1,\"code\":\"ok\",\"capabilities\":{\"protocol_version\":3,"
                                            "\"secret_characters\":true}}");
  CHECK(greeting && greeting->capabilities && greeting->capabilities->secret_characters);
  const auto older = DecodeServerMessage("{\"re\":1,\"code\":\"ok\",\"capabilities\":{\"protocol_version\":3}}");
  CHECK(older && older->capabilities && !older->capabilities->secret_characters);

  const auto created = DecodeServerMessage(
      "{\"ev\":\"match.created\",\"match\":\"m1\",\"role\":\"host\",\"guest\":\"base013\",\"secret\":{\"peer\":"
      "{\"supports\":{\"akuma\":true,\"evil_ryu\":true},\"enabled\":{\"akuma\":true,\"evil_ryu\":false}},"
      "\"effective\":{\"akuma\":true,\"evil_ryu\":false}}}");
  CHECK(created && created->match && created->match->secret);
  CHECK(created->match->secret->peer.supports.akuma && created->match->secret->peer.supports.evil_ryu);
  CHECK(created->match->secret->peer.enabled.akuma && !created->match->secret->peer.enabled.evil_ryu);
  CHECK(created->match->secret->effective.akuma && !created->match->secret->effective.evil_ryu);

  const auto joined = DecodeServerMessage(
      "{\"re\":2,\"code\":\"ok\",\"session\":\"s\",\"match\":\"m1\",\"role\":\"join\",\"guest\":\"base013\",\"secret\":"
      "{\"peer\":{\"supports\":{},\"enabled\":{}},\"effective\":{}}}");
  CHECK(joined && joined->match && joined->match->secret && !joined->match->secret->effective.Any());

  // A match announced without a secret answer reads as nothing available.
  const auto none = DecodeServerMessage("{\"ev\":\"match.created\",\"match\":\"m1\",\"role\":\"host\",\"guest\":\"base013\"}");
  CHECK(none && none->match && !none->match->secret);

  // Anything that is not exactly true is false, and a peer cannot enable what it does not support.
  const auto odd = DecodeServerMessage(
      "{\"ev\":\"match.created\",\"match\":\"m1\",\"role\":\"host\",\"guest\":\"base013\",\"secret\":{\"peer\":"
      "{\"supports\":{\"akuma\":\"true\",\"evil_ryu\":1},\"enabled\":{\"akuma\":true,\"evil_ryu\":true}},"
      "\"effective\":{\"akuma\":\"yes\",\"evil_ryu\":null}}}");
  CHECK(odd && odd->match && odd->match->secret);
  CHECK(!odd->match->secret->peer.supports.Any() && !odd->match->secret->peer.enabled.Any());
  CHECK(!odd->match->secret->effective.Any());
  const auto wrong = DecodeServerMessage(
      "{\"ev\":\"match.created\",\"match\":\"m1\",\"role\":\"host\",\"guest\":\"base013\",\"secret\":[1,2]}");
  CHECK(wrong && wrong->match && !wrong->match->secret);

  const auto event = DecodeServerMessage(
      "{\"ev\":\"match.secret\",\"match\":\"m1\",\"secret\":{\"peer\":{\"supports\":{\"akuma\":true},\"enabled\":"
      "{\"akuma\":true}},\"effective\":{\"akuma\":true}}}");
  CHECK(event && event->kind == ServerMessage::Kind::kMatchSecret && event->match_id == "m1" && event->secret);
  CHECK(event->secret->effective.akuma && !event->secret->effective.evil_ryu);
  CHECK(!DecodeServerMessage("{\"ev\":\"match.secret\",\"secret\":{}}"));
  CHECK(!DecodeServerMessage("{\"ev\":\"match.secret\",\"match\":\"m1\"}"));

  const auto update = DecodeServerMessage("{\"re\":5,\"code\":\"ok\",\"secret\":{\"peer\":{\"supports\":{\"akuma\":true},"
                                          "\"enabled\":{\"akuma\":true}},\"effective\":{\"akuma\":true}}}");
  CHECK(update && update->secret && update->secret->effective.akuma);
  const auto bare = DecodeServerMessage("{\"re\":5,\"code\":\"ok\"}");
  CHECK(bare && !bare->secret);
}

void TestHex() {
  CHECK(HexOf({0x00, 0xAB, 0xFF}) == "00abff");
  CHECK(BytesOfHex("00abFF") == (std::vector<uint8_t>{0x00, 0xAB, 0xFF}));
  CHECK(BytesOfHex("abc").empty() && BytesOfHex("zz").empty());
}

}  // namespace

int main() {
  std::printf("online protocol tests\n");
  TestSecretCharactersOnTheWire();
  TestRequestsAreWellFormed();
  TestAnswersDecode();
  TestRankedOrderKeepsSkillAheadOfPing();
  TestEventsDecode();
  TestMalformedMessagesAreRejected();
  TestVersionCompatibility();
  TestPeerAddressChoice();
  TestHex();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
