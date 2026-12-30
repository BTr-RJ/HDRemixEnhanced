#include "save_states/replay_reservation.h"
// The online service state machine over a scripted channel: what the game sends the EOS bridge, how it reads the
// answers, Online Match advertisements and searches, the match and its peer, the secret characters, the loss of the link
// and the rule that nothing is attempted without a bridge. Headless: no sockets, no threads, no window.
// Run: ssf2t_online_service_tests

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <barrier>
#include <thread>
#include <string>
#include <vector>

#include "online/online_service.h"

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

constexpr char kFriend[] = "ABCD-2345";
constexpr char kSession[] = "00112233445566aa";

struct ChannelState {
  std::deque<ChannelEvent> in;
  std::vector<std::string> sent;
  bool closed = false;
};

class FakeChannel final : public LobbyChannel {
 public:
  explicit FakeChannel(std::shared_ptr<ChannelState> state) : state_(std::move(state)) {}
  bool Poll(ChannelEvent& out) override {
    if (state_->in.empty()) return false;
    out = state_->in.front();
    state_->in.pop_front();
    return true;
  }
  void Send(const std::string& text) override { state_->sent.push_back(text); }
  void Close() override { state_->closed = true; }

 private:
  std::shared_ptr<ChannelState> state_;
};

int SeqOf(const std::string& request) {
  const size_t at = request.find("\"seq\":");
  return at == std::string::npos ? 0 : std::atoi(request.c_str() + at + 6);
}

struct Rig {
  std::vector<std::shared_ptr<ChannelState>> channels;
  std::vector<std::string> logs;
  std::unique_ptr<OnlineService> service;
  SecretCapabilities secret;
  double now = 1.0;

  explicit Rig(bool with_bridge = true, const char* guest = kGuestBase013) {
    ServiceConfig config;
    config.guest = guest;
    config.build = 1;
    config.version = "0.4.0";
    config.platform = "Windows";
    config.lan = {"127.0.0.1"};
    config.secret = [this] { return secret; };
    config.log = [this](const std::string& line) { logs.push_back(line); };
    if (with_bridge) {
      config.url = "eos-menu";
      config.open_channel = [this](const std::string&) {
        auto state = std::make_shared<ChannelState>();
        channels.push_back(state);
        return std::unique_ptr<LobbyChannel>(new FakeChannel(state));
      };
    }
    service = std::make_unique<OnlineService>(config);
  }

  ChannelState& Last() { return *channels.back(); }
  void Tick(double seconds = 0.1) {
    now += seconds;
    service->Update(now);
  }
  void Feed(const std::string& text) {
    Last().in.push_back({ChannelEvent::Kind::kText, text});
    Tick(0.01);
  }
  std::string LastRequest(const std::string& op) {
    for (auto it = Last().sent.rbegin(); it != Last().sent.rend(); ++it) {
      if (Contains(*it, "\"op\":\"" + op + "\"")) return *it;
    }
    return {};
  }
  int Count(const std::string& op) {
    int n = 0;
    for (const std::string& s : Last().sent) n += Contains(s, "\"op\":\"" + op + "\"") ? 1 : 0;
    return n;
  }
  int CountLogs(const std::string& part) const {
    int n = 0;
    for (const std::string& line : logs) n += Contains(line, part) ? 1 : 0;
    return n;
  }
  void Reply(const std::string& op, const std::string& body = {}, const char* code = "ok") {
    const std::string request = LastRequest(op);
    CHECK(!request.empty());
    Feed("{\"re\":" + std::to_string(SeqOf(request)) + ",\"code\":\"" + code + "\"" + (body.empty() ? "" : "," + body) + "}");
  }
  void SignIn(bool secret_capable = true) {
    service->Apply({true});
    Tick();
    Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
    Tick(0.01);
    Reply("hello", std::string("\"friend_code\":\"") + kFriend + "\",\"capabilities\":{\"protocol_version\":3," +
                       "\"secret_characters\":" + (secret_capable ? "true" : "false") + "}");
  }
  void Created(const char* role, const char* guest = kGuestBase013) {
    Feed(std::string("{\"ev\":\"match.created\",\"session\":\"") + kSession + "\",\"match\":\"m1\",\"role\":\"" + role +
         "\",\"guest\":\"" + guest + "\",\"build\":1,\"peer\":{\"player\":\"EFGH-6789\",\"name\":\"Rival\"}}");
  }
  void Peer(const char* role, const char* ip = "203.0.113.9") {
    Feed(std::string("{\"ev\":\"match.peer\",\"match\":\"m1\",\"player\":\"EFGH-6789\",\"name\":\"Rival\",\"role\":\"") + role +
         "\",\"ip\":\"" + ip + "\",\"port\":7002,\"lan\":[\"127.0.0.1\"],\"same_network\":false}");
  }
};

void TestNothingIsAttemptedWithoutTheBridge() {
  Rig rig(false);
  rig.service->Apply({true});
  for (int i = 0; i < 20; ++i) rig.Tick(1.0);
  CHECK(rig.channels.empty());
  CHECK(!rig.service->SignedIn() && !rig.service->Profile().signed_in);
  CHECK(rig.service->url().empty());
}

void TestDisabledNeverConnects() {
  Rig rig;
  for (int i = 0; i < 5; ++i) rig.Tick(1.0);
  CHECK(rig.channels.empty());
  rig.service->Apply({true});
  rig.Tick();
  CHECK(rig.channels.size() == 1);
}

void TestTheHelloCarriesNoIdentityOnlyTheSecretCharacters() {
  Rig rig;
  rig.secret.supports = {true, true, true};
  rig.secret.enabled = {true, false, true};
  rig.service->Apply({true});
  rig.Tick();
  rig.Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
  rig.Tick(0.01);
  const std::string hello = rig.LastRequest("hello");
  CHECK(!hello.empty() && Contains(hello, "\"guest\":\"base013\"") && Contains(hello, "\"version\":\"0.4.0\""));
  CHECK(Contains(hello, "\"secret\":{\"supports\":{\"akuma\":true,\"evil_ryu\":true,\"violent_ken\":true},\"enabled\":{\"akuma\":true,"
                        "\"evil_ryu\":false,\"violent_ken\":true}}"));
  CHECK(!Contains(hello, "\"token\"") && !Contains(hello, "\"player\"") && !Contains(hello, "\"name\""));
  CHECK(!rig.service->SignedIn());
  rig.Reply("hello", std::string("\"friend_code\":\"") + kFriend + "\"");
  CHECK(rig.service->SignedIn() && rig.service->Profile().signed_in && rig.service->Profile().friend_code == kFriend);
  CHECK(rig.service->Profile().name == kFriend);
}

void TestARefusedHelloIsNotSignedIn() {
  Rig rig;
  rig.service->Apply({true});
  rig.Tick();
  rig.Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
  rig.Tick(0.01);
  rig.Reply("hello", {}, "bad_game");
  CHECK(!rig.service->SignedIn() && rig.Last().closed);
}

void TestHostingAnAdvertisementAndCancellingIt() {
  Rig rig;
  rig.SignIn();
  rig.service->HostPlayerMatch({{"rounds", 2}, {"timer", 1}});
  CHECK(Contains(rig.LastRequest("pm.host"), "\"rules\":{\"rounds\":2,\"timer\":1}"));
  rig.Reply("pm.host", std::string("\"session\":\"") + kSession + "\"");
  CHECK(rig.CountLogs("player_match create session_id=") == 1);
  rig.service->SetPlayerMatchQos({0xAB, 0x01});
  CHECK(Contains(rig.LastRequest("pm.host"), "\"qos\":\"ab01\""));
  rig.service->CancelPlayerMatch();
  CHECK(rig.Count("pm.cancel") == 1);
  rig.service->CancelPlayerMatch();
  CHECK(rig.Count("pm.cancel") == 1);
}

void TestAdvertisingBeforeTheBridgeAnswersWaitsForIt() {
  Rig rig;
  rig.service->HostPlayerMatch({{"rounds", 2}});
  rig.service->Apply({true});
  rig.Tick();
  rig.Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
  rig.Tick(0.01);
  CHECK(rig.Count("pm.host") == 0);
  rig.Reply("hello", std::string("\"friend_code\":\"") + kFriend + "\"");
  CHECK(rig.Count("pm.host") == 1);
}

void TestRetainedCasualRoomCanStillBeCancelled() {
  Rig rig;
  rig.SignIn();
  rig.service->HostPlayerMatch({{"rounds", 2}});
  rig.Created("host");
  rig.Peer("join");
  rig.service->SetNetplayLink(NetplayLink::kConnected, 40);
  rig.service->LeaveMatch(true);
  rig.service->SetNetplayLink(NetplayLink::kNone, std::nullopt);
  CHECK(Contains(rig.LastRequest("match.leave"), "\"keep_casual_room\":true"));
  CHECK(!rig.service->Peer() && !rig.service->Assignment());
  CHECK(rig.service->WaitingInPlayerMatch());
  rig.Reply("match.leave");
  CHECK(!rig.service->TryBeginOfflineOperation());
  rig.service->CancelPlayerMatch();
  CHECK(rig.Count("pm.cancel") == 1);
  CHECK(!rig.service->WaitingInPlayerMatch());
  rig.service->CancelPlayerMatch();
  CHECK(rig.Count("pm.cancel") == 1);

  Rig guest;
  guest.SignIn();
  guest.Created("join");
  guest.service->LeaveMatch(true);
  CHECK(!Contains(guest.LastRequest("match.leave"), "keep_casual_room"));
  CHECK(!guest.service->WaitingInPlayerMatch());
  guest.service->CancelPlayerMatch();
  CHECK(guest.Count("pm.cancel") == 0);
}

void TestSearchJoinAndTheMatchThatFollows() {
  Rig rig;
  rig.SignIn();
  const auto wait = rig.service->AskPlayerMatchSearch();
  CHECK(wait.pending && rig.Count("pm.search") == 1);
  CHECK(!rig.service->JoinPlayerMatch(kSession));  // not among the results yet
  rig.Reply("pm.search", std::string("\"sessions\":[{\"session\":\"") + kSession +
                             "\",\"player\":\"EFGH-6789\",\"name\":\"Rival\",\"guest\":\"base013\",\"build\":1,\"slots\":2}]");
  CHECK(rig.service->PlayerMatchResults(wait.epoch).size() == 1 && !rig.service->PlayerMatchSearchPending(wait.epoch));
  CHECK(rig.service->JoinPlayerMatch(kSession));
  CHECK(rig.Count("pm.join") == 1);
  rig.Reply("pm.join", std::string("\"session\":\"") + kSession +
                           "\",\"match\":\"m1\",\"role\":\"join\",\"guest\":\"base013\",\"build\":1,\"peer\":{\"player\":\"EFGH-6789\",\"name\":\"Rival\"}");
  const auto peer = rig.service->Peer();
  CHECK(peer && peer->match == "m1" && peer->peer_player == "EFGH-6789" && !peer->host);
  CHECK(rig.Count("match.endpoint") == 1 && Contains(rig.LastRequest("match.endpoint"), "\"port\":7002"));
  CHECK(!rig.service->Assignment());
  rig.Peer("host");
  const auto assignment = rig.service->Assignment();
  CHECK(assignment && !assignment->host && assignment->peer_ip == "203.0.113.9" && assignment->peer_port == 7002 &&
        assignment->guest == kGuestBase013 && assignment->generation == 1);
  // The search ended with the join, and the old answers are not offered again.
  CHECK(rig.service->PlayerMatchResults(wait.epoch).empty());
}

void TestTheHostIsPairedByTheBridge() {
  Rig rig;
  rig.SignIn();
  rig.service->HostPlayerMatch({{"rounds", 2}});
  rig.Created("host");
  CHECK(rig.service->Peer() && rig.service->Peer()->host);
  CHECK(Contains(rig.LastRequest("match.endpoint"), "\"port\":7001"));
  rig.Peer("join", "198.51.100.4");
  const auto assignment = rig.service->Assignment();
  CHECK(assignment && assignment->host && assignment->peer_ip == "198.51.100.4");
  // Hosting stops once the match exists.
  const int hosts = rig.Count("pm.host");
  for (int i = 0; i < 20; ++i) rig.Tick(5.0);
  CHECK(rig.Count("pm.host") == hosts);
}

void TestAMatchOfAnotherBuildIsRefused() {
  Rig rig(true, kGuestBase013);
  rig.SignIn();
  rig.Created("host", kGuestTu023);
  CHECK(!rig.service->Peer());
  CHECK(rig.Count("match.leave") == 1);
  CHECK(!rig.service->TakeNotices().empty());
}

void TestTheOwnGuestWaitIsNeverReplaced() {
  Rig rig;
  rig.SignIn();
  rig.Created("join");
  CHECK(rig.service->GuestWaitState() == GuestWait::kUnmanaged);
  CHECK(WaitTimerExpired(kWaitForPlayerListOp, rig.service->GuestWaitState(), true));
  CHECK(!WaitTimerExpired(kWaitForPlayerListOp, rig.service->GuestWaitState(), false));
  CHECK(WaitTimerExpired(3, GuestWait::kProgressing, true) && !WaitTimerExpired(3, GuestWait::kProgressing, false));
  CHECK(!WaitTimerExpired(kWaitForPlayerListOp, GuestWait::kProgressing, true));
  CHECK(WaitTimerExpired(kWaitForPlayerListOp, GuestWait::kFailed, false));
}

void TestAMatchThatEndsBeforeTheFightLeavesAFailedPeer() {
  Rig rig;
  rig.SignIn();
  rig.Created("join");
  rig.Feed("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"left\"}");
  CHECK(!rig.service->Peer());
  const auto failed = rig.service->FailedPeer();
  CHECK(failed && failed->match == "m1" && failed->peer_player == "EFGH-6789");
  rig.Tick(60.0);
  CHECK(!rig.service->FailedPeer());
}

void TestAMatchEndingDuringTheFightWaitsForTheLink() {
  Rig rig;
  rig.SignIn();
  rig.Created("host");
  rig.Peer("join");
  rig.service->SetNetplayLink(NetplayLink::kConnected, 40);
  CHECK(Contains(rig.LastRequest("match.ready"), "\"ready\":true"));
  rig.Feed("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"left\"}");
  CHECK(rig.service->Peer());  // the fight goes on over its own UDP session
  rig.service->SetNetplayLink(NetplayLink::kNone, std::nullopt);
  CHECK(!rig.service->Peer());
  CHECK(Contains(rig.LastRequest("match.ready"), "\"ready\":false"));
  const auto info = rig.service->netplay_info();
  CHECK(info.first == NetplayLink::kNone && !info.second);
}

void TestTheLinkIsLostAndTheMatchIsResumed() {
  Rig rig;
  rig.SignIn();
  rig.Created("host");
  const size_t channels = rig.channels.size();
  rig.Last().in.push_back({ChannelEvent::Kind::kClosed, "closed"});
  rig.Tick(0.01);
  CHECK(!rig.service->SignedIn());
  CHECK(rig.service->Peer());  // the match survives the link
  rig.Tick(2.0);
  CHECK(rig.channels.size() == channels + 1);
  rig.Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
  rig.Tick(0.01);
  rig.Reply("hello", std::string("\"friend_code\":\"") + kFriend + "\"");
  CHECK(rig.Count("match.resume") == 1 && Contains(rig.LastRequest("match.resume"), "\"match\":\"m1\""));
  rig.Reply("match.resume");
  CHECK(rig.Count("match.endpoint") == 1);
}

void TestTurningOnlineOffLeavesTheMatch() {
  Rig rig;
  rig.SignIn();
  rig.Created("host");
  auto channel = rig.channels.back();
  rig.service->Apply({false});
  CHECK(!rig.service->SignedIn() && !rig.service->Peer());
  CHECK(!channel->sent.empty() && Contains(channel->sent.back(), "match.leave"));
}

void TestSecretCharactersAreVerifiedAgainstTheLocalChoice() {
  Rig rig;
  rig.secret.supports = {true, true, true};
  rig.secret.enabled = {true, true, false};
  rig.SignIn();
  CHECK(rig.service->Capabilities().secret_characters);
  rig.Created("host");
  CHECK(rig.service->SecretEffective().Bits() == 0);
  // The bridge says what the opponent has; the game never trusts a set it did not turn on itself.
  rig.Feed("{\"ev\":\"match.secret\",\"match\":\"m1\",\"secret\":{\"peer\":{\"supports\":{\"akuma\":true,\"evil_ryu\":true},"
           "\"enabled\":{\"akuma\":true,\"evil_ryu\":true}},\"effective\":{\"akuma\":true,\"evil_ryu\":true,\"violent_ken\":true}}}");
  CHECK(rig.service->SecretEffective().akuma && rig.service->SecretEffective().evil_ryu && !rig.service->SecretEffective().violent_ken);
  CHECK(rig.CountLogs("service answer overridden") == 1);
  // A change made while signed in goes to the bridge once.
  rig.secret.enabled = {true, false, false};
  rig.Tick();
  CHECK(rig.Count("secret.update") == 1);
  rig.Reply("secret.update");
  rig.Tick(10.0);
  CHECK(rig.Count("secret.update") == 1);
  CHECK(!rig.service->SecretEffective().evil_ryu && rig.service->SecretEffective().akuma);
  // A peer that dropped out leaves the room's secrets off until it is back.
  rig.Feed("{\"ev\":\"match.peer_lost\",\"match\":\"m1\"}");
  CHECK(rig.service->SecretEffective().Bits() == 0);
  rig.Feed("{\"ev\":\"match.peer_back\",\"match\":\"m1\"}");
  CHECK(rig.service->SecretEffective().akuma);
  rig.Feed("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"left\"}");
  CHECK(rig.service->SecretEffective().Bits() == 0);
}

void TestABridgeWithoutSecretCharactersIsNotAskedForThem() {
  Rig rig;
  rig.secret.supports = {true, true, true};
  rig.secret.enabled = {true, false, false};
  rig.SignIn(false);
  rig.secret.enabled = {true, true, false};
  rig.Tick();
  CHECK(rig.Count("secret.update") == 0);
}

void TestFightTelemetryIsNotSent() {
  Rig rig;
  rig.SignIn();
  rig.Created("host");
  FightReport report;
  CHECK(!rig.service->ReportFight(report));
  CHECK(rig.Count("telemetry.fight") == 0);
}

}  // namespace

void TestTheEpicDisplayNameIsTheGamertagAndTheOpponentsNameTravels() {
  Rig rig;
  rig.SignIn();  // a bridge that does not say a name: the account code is the gamertag
  CHECK(rig.service->Profile().name == std::string(kFriend).substr(0, 15));
  Rig named;
  named.service->Apply({true});
  named.Tick();
  named.Last().in.push_back({ChannelEvent::Kind::kOpen, {}});
  named.Tick(0.01);
  named.Reply("hello", std::string("\"friend_code\":\"") + kFriend + "\",\"name\":\"AVeryLongDisplayName\"");
  CHECK(named.service->Profile().name == std::string("AVeryLongDisplayName").substr(0, 15) && named.service->Profile().friend_code == kFriend);
  named.service->HostPlayerMatch({{"rounds", 2}});
  named.Created("host");
  const auto peer = named.service->Peer();
  CHECK(peer && peer->peer_name == "Rival" && peer->peer_player == "EFGH-6789");
}

void TestARoomFromTheSocialLayerCanBeJoinedLikeASearchResult() {
  Rig rig;
  rig.SignIn();
  PlayerMatchAd ad;
  ad.session = kSession;
  ad.player = "EFGH-6789";
  ad.name = "Rival";
  ad.guest = "base013";
  ad.build = 1;
  ad.slots = 2;
  CHECK(!rig.service->JoinPlayerMatch(kSession));  // unknown until the social layer says so
  const uint32_t before = rig.service->AcceptedInviteGeneration();
  rig.service->AddKnownRoom(ad);
  CHECK(rig.service->AcceptedInviteGeneration() == before + 1);
  CHECK(rig.service->JoinPlayerMatch(kSession) && rig.Count("pm.join") == 1);
  rig.Reply("pm.join", std::string("\"session\":\"") + kSession +
                           "\",\"match\":\"m1\",\"role\":\"join\",\"guest\":\"base013\",\"build\":1,\"peer\":{\"player\":\"EFGH-6789\",\"name\":\"Rival\"}");
  CHECK(rig.service->Peer() && rig.service->Peer()->peer_name == "Rival");
  rig.service->AddKnownRoom(ad);  // never while a match exists
  CHECK(rig.service->AcceptedInviteGeneration() == before + 1);
}

void TestInviteSwitchRequiresLeaveAcknowledgement() {
  using Result = OnlineService::SwitchResult;
  Rig empty;
  empty.SignIn();
  empty.service->HostPlayerMatch({{"rounds", 2}});
  CHECK(empty.service->PrepareRoomSwitch(false) == Result::kWaiting);
  empty.Created("host");  // a late event cannot revive the old host
  CHECK(!empty.service->Peer());
  CHECK(empty.service->PrepareRoomSwitch(false) == Result::kWaiting);
  CHECK(empty.Count("pm.cancel") == 1);
  empty.Reply("pm.cancel");
  CHECK(empty.service->PrepareRoomSwitch(false) == Result::kReady);
  for (auto role : {"host", "join"}) {
    Rig rig;
    rig.SignIn();
    rig.Created(role);
    CHECK(rig.service->PrepareRoomSwitch(false) == Result::kConfirm);
    CHECK(rig.Count("match.leave") == 0 && rig.service->Peer());
    CHECK(rig.service->PrepareRoomSwitch(true) == Result::kWaiting);
    CHECK(!rig.service->Peer());
    CHECK(rig.service->PrepareRoomSwitch(true) == Result::kWaiting);
    CHECK(rig.Count("match.leave") == 1 && rig.Count("pm.join") == 0);
    rig.Reply("match.leave");
    CHECK(rig.service->PrepareRoomSwitch(true) == Result::kReady);
    PlayerMatchAd next;
    next.session = "00000000000000bb";
    next.slots = 2;
    rig.service->AddKnownRoom(next);
    CHECK(rig.service->JoinPlayerMatch(next.session));
    rig.Reply("pm.join", {}, "no_player_match");
    CHECK(rig.service->PrepareRoomSwitch(false) == Result::kReady);
  }
}

void TestExternalSessionReservations() {
  using Source = OnlineService::ExternalSession;
  Rig rig;
  for (auto source : {Source::kGuestMenu, Source::kSocialRoom, Source::kInvitation, Source::kTournament}) {
    CHECK(rig.service->ReserveExternalSession(source));
    CHECK(!rig.service->TryBeginOfflineOperation());
    rig.service->ObserveExternalSession(source, false);
    const auto token = rig.service->TryBeginOfflineOperation();
    CHECK(token && rig.service->OfflineOperationValid(token));
    CHECK(!rig.service->ReserveExternalSession(source));
    CHECK(rig.service->OfflineOperationValid(token));
    rig.service->ObserveExternalSession(source, true); // Unsolicited/late bridge state.
    CHECK(!rig.service->OfflineOperationValid(token) && rig.service->OfflineOperationActive());
    rig.service->ObserveExternalSession(source, false);
    CHECK(!rig.service->OfflineOperationValid(token)); // Interruption is latched.
    rig.service->EndOfflineOperation(token);
  }
  CHECK(!rig.service->ReserveExternalSession(Source(255)));
}

void TestReplayReservationProtectsEffectsUntilUnwound() {
  using namespace ssf2t::save_states;
  Rig rig;
  const Context offline{.known_offline = true};
  { ReplayReservation unknown(*rig.service, {}); CHECK(!unknown && !PersistentEffectsSuppressed()); }
  {
    ReplayReservation original(*rig.service, offline);
    CHECK(original && original.Valid(offline) && PersistentEffectsSuppressed());
    ReplayReservation duplicate(*rig.service, offline); CHECK(!duplicate);
    ReplayReservation moved(std::move(original));
    CHECK(!original && moved.Valid(offline));
    CHECK(!moved.Valid({.known_offline = true, .queue = true}));
    rig.service->ObserveExternalSession(OnlineService::ExternalSession::kSocialRoom, true);
    CHECK(!moved.Valid(offline) && PersistentEffectsSuppressed());
    rig.service->ObserveExternalSession(OnlineService::ExternalSession::kSocialRoom, false);
    CHECK(!moved.Valid(offline) && PersistentEffectsSuppressed());
  }
  CHECK(!PersistentEffectsSuppressed() && !rig.service->OfflineOperationActive());
  CHECK(g_reconstruction_effects.Begin(999));
  { ReplayReservation occupied(*rig.service, offline); CHECK(!occupied && !rig.service->OfflineOperationActive()); }
  g_reconstruction_effects.End(999);
  { ReplayReservation fresh(*rig.service, offline); CHECK(fresh.Valid(offline)); }
  CHECK(!PersistentEffectsSuppressed());
}

void TestLateTransportInvalidatesOfflineOperation() {
  for (auto link : {NetplayLink::kConnecting, NetplayLink::kConnected, NetplayLink::kFighting}) {
    Rig rig;
    const auto token = rig.service->TryBeginOfflineOperation();
    CHECK(token && rig.service->OfflineOperationValid(token));
    rig.service->SetNetplayLink(NetplayLink::kNone, {});
    CHECK(rig.service->OfflineOperationValid(token));
    rig.service->SetNetplayLink(link, {}); // A late transport callback bypassed the UI.
    CHECK(!rig.service->OfflineOperationValid(token));
    rig.service->SetNetplayLink(NetplayLink::kNone, {});
    CHECK(!rig.service->OfflineOperationValid(token)); // Never revive a partial restore.
    CHECK(!rig.service->TryBeginOfflineOperation());
    rig.service->EndOfflineOperation(token);
    const auto fresh = rig.service->TryBeginOfflineOperation();
    CHECK(fresh && fresh != token && rig.service->OfflineOperationValid(fresh));
    rig.service->EndOfflineOperation(fresh);
  }
}

void TestOfflineOperationExcludesSessionCreation() {
  Rig rig;
  rig.SignIn();
  const auto token = rig.service->TryBeginOfflineOperation();
  CHECK(token && rig.service->OfflineOperationActive());
  CHECK(rig.service->SignedIn()); // Presence is independent of a game session.
  CHECK(!rig.service->TryBeginOfflineOperation());
  rig.service->HostPlayerMatch({{"rounds", 2}});
  rig.service->SetPlayerMatchSearch(true);
  CHECK(!rig.service->AskPlayerMatchSearch().pending);
  PlayerMatchAd ad; ad.session = kSession; ad.slots = 6;
  const auto generation = rig.service->AcceptedInviteGeneration();
  rig.service->AddKnownRoom(ad);
  CHECK(rig.service->AcceptedInviteGeneration() == generation);
  CHECK(!rig.service->JoinPlayerMatch(kSession));
  CHECK(rig.service->PrepareRoomSwitch(true) == OnlineService::SwitchResult::kUnavailable);
  CHECK(rig.Count("pm.host") == 0 && rig.Count("pm.search") == 0 && rig.Count("pm.join") == 0);
  rig.Created("join");
  CHECK(!rig.service->Peer() && !rig.service->Assignment() && rig.Count("match.leave") == 1);
  rig.service->EndOfflineOperation(token + 1);
  CHECK(rig.service->OfflineOperationActive());
  rig.service->EndOfflineOperation(token);
  CHECK(!rig.service->OfflineOperationActive());
  CHECK(!rig.service->TryBeginOfflineOperation()); // Leave acknowledgement is still pending.
  rig.Reply("match.leave");
  const auto second = rig.service->TryBeginOfflineOperation();
  CHECK(second && second != token);
  rig.service->EndOfflineOperation(token);
  CHECK(rig.service->OfflineOperationActive());
  rig.service->EndOfflineOperation(second);
  rig.service->HostPlayerMatch({{"rounds", 2}});
  CHECK(rig.Count("pm.host") == 1 && !rig.service->TryBeginOfflineOperation());

  Rig searching; searching.SignIn();
  searching.service->SetPlayerMatchSearch(true);
  CHECK(!searching.service->TryBeginOfflineOperation());
  Rig joining; joining.SignIn(); joining.service->AddKnownRoom(ad);
  CHECK(joining.service->JoinPlayerMatch(kSession) && !joining.service->TryBeginOfflineOperation());
  joining.Reply("pm.join", {}, "room_member");
  CHECK(joining.service->WaitingInPlayerMatch() && !joining.service->TryBeginOfflineOperation());
  Rig playing; playing.SignIn(); playing.Created("host");
  CHECK(!playing.service->TryBeginOfflineOperation());
  Rig connecting; connecting.service->SetNetplayLink(NetplayLink::kConnecting, {});
  CHECK(!connecting.service->TryBeginOfflineOperation());

  // The service mutex arbitrates the race, not a prior UI snapshot.
  for (int iteration = 0; iteration < 100; ++iteration) {
    Rig racing; racing.SignIn();
    std::barrier start(2);
    uint64_t acquired = 0;
    std::thread restore([&] { start.arrive_and_wait(); acquired = racing.service->TryBeginOfflineOperation(); });
    std::thread host([&] { start.arrive_and_wait(); racing.service->HostPlayerMatch({{"rounds", 2}}); });
    restore.join(); host.join();
    CHECK((acquired != 0) != (racing.Count("pm.host") != 0));
    racing.service->EndOfflineOperation(acquired);
  }
}

void TestWaitingRoomEndIsScopedAndOneShot() {
  Rig rig; rig.SignIn();
  PlayerMatchAd ad; ad.session = kSession; ad.player = "host";
  rig.service->AddKnownRoom(ad);
  CHECK(rig.service->JoinPlayerMatch(kSession));
  rig.Reply("pm.join", {}, "room_member");
  CHECK(rig.service->WaitingInPlayerMatch() && !rig.service->Assignment());
  rig.Feed("{\"ev\":\"match.ended\",\"match\":\"old\",\"reason\":\"closed\"}");
  CHECK(rig.service->TakeRoomEndReason().empty());
  const std::string event = std::string("{\"ev\":\"match.ended\",\"match\":\"") + kSession + "\",\"reason\":\"closed\"}";
  rig.Feed(event);
  CHECK(rig.service->WaitingInPlayerMatch()); // Native menu owns room teardown.
  rig.service->CancelPlayerMatch();
  CHECK(rig.service->TakeRoomEndReason() == "closed"); // Survives native SessionDelete before popup.
  CHECK(rig.service->TakeRoomEndReason().empty());
  rig.Feed(event); // Late event after leaving cannot label another error.
  CHECK(rig.service->TakeRoomEndReason().empty());
  rig.Reply("pm.cancel");
  CHECK(rig.service->JoinPlayerMatch(kSession));
  rig.Reply("pm.join", {}, "room_member");
  rig.Feed(event);
  rig.service->CancelPlayerMatch(); rig.Reply("pm.cancel");
  CHECK(rig.service->JoinPlayerMatch(kSession));
  CHECK(rig.service->TakeRoomEndReason().empty()); // New attempt clears an unshown notice.
}

void TestAuthoritativeEndIsScopedToAssignment() {
  for (const char* reason : {"left", "closed", "member_disconnected", "kicked", "disconnect", "unknown"}) {
    Rig rig; rig.SignIn(); rig.Created("host"); rig.Peer("join");
    const auto assignment = rig.service->Assignment(); CHECK(assignment.has_value());
    rig.service->SetNetplayLink(NetplayLink::kFighting, 40);
    rig.Feed(std::string("{\"ev\":\"match.ended\",\"match\":\"old\",\"reason\":\"") + reason + "\"}");
    CHECK(rig.service->AssignmentEndReason(assignment->generation).empty());
    rig.Feed(std::string("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"") + reason + "\"}");
    const bool terminal = std::string(reason) != "disconnect" && std::string(reason) != "unknown";
    CHECK(rig.service->AssignmentEndReason(assignment->generation) == (terminal ? reason : ""));
    CHECK(rig.service->AssignmentEndReason(assignment->generation + 1).empty());
    CHECK(rig.service->Peer()); // Runtime owns ordered teardown, not the service worker.
    rig.service->LeaveMatch(true);
    CHECK(rig.service->AssignmentEndReason(assignment->generation).empty());
    CHECK(rig.service->WaitingInPlayerMatch()); // Host retains its six-seat room.
  }
  Rig rig; rig.SignIn(); rig.Created("host"); rig.Peer("join");
  const auto generation = rig.service->Assignment()->generation;
  rig.service->SetNetplayLink(NetplayLink::kConnected, 40);
  rig.Feed("{\"ev\":\"match.peer_lost\",\"match\":\"m1\"}");
  CHECK(rig.service->AssignmentEndReason(generation).empty() && rig.service->Assignment());
  rig.Feed("{\"ev\":\"match.peer_back\",\"match\":\"m1\"}");
  CHECK(rig.service->AssignmentEndReason(generation).empty() && rig.service->Assignment());
  rig.Feed("{\"ev\":\"match.ended\",\"match\":\"m1\",\"reason\":\"native_rotation\"}");
  CHECK(!rig.service->Assignment() && rig.service->WaitingInPlayerMatch());
  CHECK(rig.service->AssignmentEndReason(generation).empty());
}

int main() {
  TestAuthoritativeEndIsScopedToAssignment();
  TestWaitingRoomEndIsScopedAndOneShot();
  TestExternalSessionReservations();
  TestLateTransportInvalidatesOfflineOperation();
  TestReplayReservationProtectsEffectsUntilUnwound();
  TestOfflineOperationExcludesSessionCreation();
  TestInviteSwitchRequiresLeaveAcknowledgement();
  std::printf("online service tests\n");
  TestNothingIsAttemptedWithoutTheBridge();
  TestDisabledNeverConnects();
  TestTheHelloCarriesNoIdentityOnlyTheSecretCharacters();
  TestARefusedHelloIsNotSignedIn();
  TestHostingAnAdvertisementAndCancellingIt();
  TestRetainedCasualRoomCanStillBeCancelled();
  TestAdvertisingBeforeTheBridgeAnswersWaitsForIt();
  TestSearchJoinAndTheMatchThatFollows();
  TestTheHostIsPairedByTheBridge();
  TestAMatchOfAnotherBuildIsRefused();
  TestTheOwnGuestWaitIsNeverReplaced();
  TestAMatchThatEndsBeforeTheFightLeavesAFailedPeer();
  TestAMatchEndingDuringTheFightWaitsForTheLink();
  TestTheLinkIsLostAndTheMatchIsResumed();
  TestTurningOnlineOffLeavesTheMatch();
  TestSecretCharactersAreVerifiedAgainstTheLocalChoice();
  TestABridgeWithoutSecretCharactersIsNotAskedForThem();
  TestFightTelemetryIsNotSent();
  TestTheEpicDisplayNameIsTheGamertagAndTheOpponentsNameTravels();
  TestARoomFromTheSocialLayerCanBeJoinedLikeASearchResult();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
