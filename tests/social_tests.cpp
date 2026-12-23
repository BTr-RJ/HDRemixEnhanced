// The Epic social layer without EOS: what a friend row shows, what crosses the social mailbox, and what the game does
// with an invitation. Headless.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "online/social.h"
#include "online/social_client.h"

namespace {

using namespace ssf2t::online;
namespace fs = std::filesystem;
namespace json = trg::update::json;

int g_failures = 0;
int g_checks = 0;

#define CHECK(condition)                                                         \
  do {                                                                           \
    ++g_checks;                                                                  \
    if (!(condition)) {                                                          \
      ++g_failures;                                                              \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);           \
    }                                                                            \
  } while (0)

bool Contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

SocialSnapshot Sample() {
  SocialSnapshot s;
  s.ready = true;
  s.self_name = "Me \"quoted\"";
  s.friends = {{"a1", "Zed", SocialState::kMenu, false, false},
               {"a2", "Amy", SocialState::kLobby, false, true},
               {"a3", "Bob", SocialState::kOffline, false, false},
               {"a4", "Cat", SocialState::kMatch, true, false},
               {"a5", "Dan", SocialState::kOnline, false, false}};
  s.incoming = {{"r1", "Eve"}};
  s.outgoing = {{"r2", "Fay"}};
  s.invites = {{"i1", "a2", "Amy"}, {"i2", "a2", "Amy", true}};
  return s;
}

void TestPresenceTextsRoundTripAndForeignTextIsNeverShown() {
  for (const SocialState state : {SocialState::kMenu, SocialState::kLobby, SocialState::kMatch}) {
    for (const bool ranked : {false, true}) {
      if (state == SocialState::kMenu && ranked) continue;  // the menus have no Ranked variant
      const SocialFriend f = ReadPresenceText(PresenceText(state, ranked), true);
      CHECK(f.state == state && f.ranked == ranked);
    }
  }
  CHECK(ReadPresenceText("In menus", false).state == SocialState::kOnline);       // another game's text with ours
  CHECK(ReadPresenceText("Playing with my secret", true).state == SocialState::kOnline);  // free text: just online
  CHECK(ReadPresenceText("", true).state == SocialState::kOnline);
  CHECK(std::string(PresenceText(SocialState::kOffline, false)).empty());
}

void TestNamesFitTheGameBuffer() {
  CHECK(GameName("Ryu") == "Ryu");
  CHECK(GameName("AVeryLongDisplayName") == "AVeryLongDispla");
  CHECK(GameName("Zé").size() == 3 && GameName("Zé")[0] == 'Z');      // not ASCII: the bytes become '?'
  CHECK(GameName("a|b") == "a?b");
  CHECK(GameName("ab   ") == "ab" && GameName("").empty());
}

void TestFriendRowsAndTheInvitePickerOrder() {
  const SocialSnapshot s = Sample();
  CHECK(FriendStatusLine(s.friends[0]) == "In menus" && FriendStatusLine(s.friends[2]) == "Offline");
  CHECK(FriendStatusLine(s.friends[3]) == "In a Ranked match" && FriendStatusLine(s.friends[4]) == "Online");
  const auto rows = InviteChoices(s);
  CHECK(rows.size() == 5);
  CHECK(rows[0].name == "Amy" && rows[1].name == "Cat");
  CHECK(rows[2].name == "Dan" && rows[3].name == "Zed");
  CHECK(rows[0].selectable && rows[1].selectable && rows[2].selectable && rows[3].selectable);
  CHECK(rows[4].name == "Bob" && !rows[4].selectable);
}

void TestTheSnapshotCrossesTheWireIntact() {
  const SocialSnapshot s = Sample();
  const auto parsed = json::Parse(EncodeSocialSnapshot(s));
  CHECK(parsed.has_value());
  const auto back = parsed ? DecodeSocialSnapshot(*parsed) : std::nullopt;
  CHECK(back.has_value());
  if (!back) return;
  CHECK(back->ready && back->self_name == s.self_name && back->friends.size() == 5);
  CHECK(back->friends[1].id == "a2" && back->friends[1].joinable && back->friends[1].state == SocialState::kLobby);
  CHECK(back->friends[3].ranked && back->friends[3].state == SocialState::kMatch);
  CHECK(back->incoming.size() == 1 && back->incoming[0].name == "Eve" && back->outgoing[0].id == "r2");
  CHECK(back->invites.size() == 2 && back->invites[0].id == "i1" && back->invites[0].from == "a2");
  CHECK(!back->invites[0].tournament && back->invites[1].tournament);
  const auto other = json::Parse("{\"re\":3,\"code\":\"ok\"}");
  CHECK(other && !DecodeSocialSnapshot(*other));  // a reply is not a snapshot
}

void TestNothingBeyondTheModelCrossesTheWire() {
  // Privacy: the snapshot has the names, ids and activities a friend list needs, nothing of the player's own device.
  const std::string text = EncodeSocialSnapshot(Sample());
  CHECK(!Contains(text, "ip") || !Contains(text, "\"ip\""));
  CHECK(!Contains(text, "puid") && !Contains(text, "address") && !Contains(text, "token"));
  const std::string request = EncodeSocialRequest(7, "friend.request", {}, "Some \"Name\"");
  const auto parsed = json::Parse(request);
  CHECK(parsed && parsed->Find("op") && parsed->Find("op")->AsString() == "friend.request");
  CHECK(parsed && parsed->Find("name") && parsed->Find("name")->AsString() == "Some \"Name\"" && !parsed->Find("id"));
}

void WriteFile(const fs::path& path, const std::string& text) {
  std::ofstream(path, std::ios::binary) << text << '\n';
}

void TestTheClientReadsEventsAndSendsRequests() {
  const fs::path base = fs::temp_directory_path() / "ssf2t-social-test";
  std::error_code ignored;
  fs::remove_all(base, ignored);
  fs::create_directories(base / "social");
  SocialClient client(base);
  client.Poll();
  CHECK(!client.Active());  // the bridge has not said anything
  WriteFile(base / "social" / "event-1", EncodeSocialSnapshot(Sample()));
  client.Poll();
  CHECK(client.Active() && client.Snapshot().friends.size() == 5 && !fs::exists(base / "social" / "event-1"));

  const int seq = client.Send("invite.accept", "i1");
  CHECK(seq == 1);
  std::ifstream request(base / "social" / "request-1");
  std::string line;
  std::getline(request, line);
  const auto parsed = json::Parse(line);
  CHECK(parsed && parsed->Find("op")->AsString() == "invite.accept" && parsed->Find("id")->AsString() == "i1");
  CHECK(client.Send("refresh") == 2 && fs::exists(base / "social" / "request-2"));

  CHECK(!client.TakeReply(seq));
  WriteFile(base / "social" / "event-2",
            "{\"re\":1,\"code\":\"ok\",\"ad\":{\"session\":\"S1\",\"player\":\"EOS-abc\",\"name\":\"Amy\",\"guest\":\"base013\","
            "\"build\":3,\"slots\":2}}");
  WriteFile(base / "social" / "event-3", "{\"re\":2,\"code\":\"expired\"}");
  client.Poll();
  const auto accepted = client.TakeReply(1);
  CHECK(accepted && accepted->code == "ok" && accepted->ad && accepted->ad->session == "S1" && accepted->ad->name == "Amy");
  const auto expired = client.TakeReply(2);
  CHECK(expired && expired->code == "expired" && !expired->ad);
  CHECK(!client.TakeReply(1));  // taken once
  fs::remove_all(base, ignored);
}

void TestLobbyChat() {
  const std::string phrase = "Ol\xc3\xa1 \"Ryu\"!";
  CHECK(DecodeLobbyChatText(social_wire::Quote(phrase)) == phrase);
  CHECK(!DecodeLobbyChatText(social_wire::Quote("line\nbreak")));
  CHECK(!DecodeLobbyChatText(social_wire::Quote("   ")));
  CHECK(!DecodeLobbyChatText(social_wire::Quote(std::string(kLobbyChatTextBytes + 1, 'x'))));
  CHECK(!DecodeLobbyChatText(social_wire::Quote(std::string(1, char(0xff)))));
  CHECK(DecodeLobbyChatText(social_wire::Quote(std::string(kLobbyChatTextBytes, '\\'))).has_value());

  LobbyChatRate rate;
  const auto now = LobbyChatRate::Clock::time_point{};
  CHECK(rate.Allow(now));
  CHECK(!rate.Allow(now + std::chrono::milliseconds(999)));
  CHECK(rate.Allow(now + std::chrono::seconds(1)));

  LobbyChatHistory history;
  CHECK(!history.Add(false, "before joining"));
  CHECK(history.SetRoom("room-a"));
  for (size_t i = 0; i <= kLobbyChatHistory; ++i) history.Add(false, std::to_string(i));
  CHECK(history.Lines().size() == kLobbyChatHistory && history.Lines().front().text == "1");
  CHECK(history.Unread());
  history.MarkRead();
  CHECK(!history.Unread());
  history.SetMuted(true);
  CHECK(!history.Add(false, "muted") && history.Add(true, "my message") && !history.Unread());
  CHECK(!history.SetRoom("room-a") && history.Muted());
  CHECK(history.SetRoom("room-b") && history.Lines().empty() && !history.Muted());

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto base = fs::temp_directory_path() / ("ssf2t-lobby-chat-" + std::to_string(stamp));
  const auto folder = base / "social";
  fs::create_directories(folder);
  SocialClient client(base);
  CHECK(!client.SendChat(phrase));
  WriteFile(folder / "chat-event-1", "room \"room-a\"");
  client.Poll();
  CHECK(client.SendChat(phrase));
  std::ifstream request(folder / "chat-send-1");
  std::string line;
  CHECK(std::getline(request, line) && line == "room-a " + social_wire::Quote(phrase));
  request.close();
  client.Chat().SetMuted(true);
  WriteFile(folder / "chat-event-2", "peer \"muted\"");
  WriteFile(folder / "chat-event-3", "local \"visible\"");
  client.Poll();
  CHECK(client.Chat().Lines().size() == 1 && client.Chat().Lines().front().local);
  CHECK(!client.Chat().Unread());
  WriteFile(folder / "chat-event-4", "room \"\"");
  client.Poll();
  CHECK(client.Chat().Lines().empty() && !client.SendChat(phrase));
  std::error_code ignored;
  fs::remove_all(base, ignored);
}

}  // namespace

int main(int argc, char** argv) {
  TestLobbyChat();
  if (argc == 2 && std::string_view(argv[1]) == "--chat") {
    std::printf("%d lobby chat checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
  }
  std::printf("social tests\n");
  TestPresenceTextsRoundTripAndForeignTextIsNeverShown();
  TestNamesFitTheGameBuffer();
  TestFriendRowsAndTheInvitePickerOrder();
  TestTheSnapshotCrossesTheWireIntact();
  TestNothingBeyondTheModelCrossesTheWire();
  TestTheClientReadsEventsAndSendsRequests();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
