// Ranked rules: rating maths, the verdict of a fight, match ids, the ledger and the read-back that keeps a result from
// being counted twice. Headless; no EOS and no game.
#include <cstdio>
#include <string>

#include "online/ranked.h"

namespace {
using namespace ssf2t::online::ranked;

int g_checks = 0, g_failures = 0;
#define CHECK(condition)                                                    \
  do {                                                                      \
    ++g_checks;                                                             \
    if (!(condition)) {                                                     \
      ++g_failures;                                                         \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);      \
    }                                                                       \
  } while (0)

void TestRating() {
  CHECK(ExpectedPermille(1000, 1000) == 500);
  CHECK(ExpectedPermille(1400, 1000) == 909 && ExpectedPermille(1000, 1400) == 91);
  CHECK(ExpectedPermille(1012, 1000) == 500 + (536 - 500) * 12 / 25);  // between table points
  CHECK(ExpectedPermille(5000, 100) == 990 && ExpectedPermille(100, 5000) == 10);  // clamped
  for (int d = -900; d <= 900; d += 7) CHECK(ExpectedPermille(1000 + d, 1000) + ExpectedPermille(1000, 1000 + d) == 1000);
  Record a, b;
  const Record win = Apply(a, b, Result::kWin), loss = Apply(b, a, Result::kLoss);
  CHECK(win.elo == 1020 && win.wins == 1 && win.losses == 0 && win.matches == 1);   // K 40, even match
  CHECK(loss.elo == 980 && loss.wins == 0 && loss.losses == 1 && loss.matches == 1);
  CHECK(Apply(a, b, Result::kDraw).elo == 1000 && Apply(a, b, Result::kDraw).matches == 1);
  Record favourite{1400, 0, 0, 50}, underdog{1000, 0, 0, 50};
  CHECK(Apply(favourite, underdog, Result::kWin).elo - 1400 < Apply(underdog, favourite, Result::kWin).elo - 1000);
  CHECK(Apply(favourite, underdog, Result::kWin).elo >= 1400 && Apply(underdog, favourite, Result::kLoss).elo <= 1000);
  CHECK(KFactor(0) == 40 && KFactor(10) == 28 && KFactor(40) == 20);
  Record top{kMaxElo, 0, 0, 100}, floor{kMinElo, 0, 0, 100};
  CHECK(Apply(top, floor, Result::kWin).elo == kMaxElo && Apply(floor, top, Result::kLoss).elo == kMinElo);
}

void TestMatchId() {
  const std::string id = MatchId("lobby-1", "puid-a", "puid-b", 0);
  CHECK(id.size() == 16 && id.find_first_not_of("0123456789abcdef") == std::string::npos);
  CHECK(id == MatchId("lobby-1", "puid-b", "puid-a", 0));  // the same on both sides
  CHECK(id != MatchId("lobby-1", "puid-a", "puid-b", 1) && id != MatchId("lobby-2", "puid-a", "puid-b", 0));
  CHECK(id != MatchId("lobby-1", "puid-a", "puid-c", 0));
}

FightFacts Agreed() {
  FightFacts f;
  f.ranked_lobby = f.baseline_ok = f.i_am_player1 = true;
  f.mine = Outcome::kPlayer1;
  f.peer = Outcome::kPlayer1;
  f.seconds = 90;
  return f;
}

void TestVerdicts() {
  auto d = Decide(Agreed());
  CHECK(d.verdict == Verdict::kScore && d.result == Result::kWin);
  FightFacts loser = Agreed();
  loser.i_am_player1 = false;
  CHECK(Decide(loser).verdict == Verdict::kScore && Decide(loser).result == Result::kLoss);
  FightFacts draw = Agreed();
  draw.mine = Outcome::kDraw;
  draw.peer = Outcome::kDraw;
  CHECK(Decide(draw).result == Result::kDraw);

  FightFacts f = Agreed();
  f.ranked_lobby = false;
  CHECK(Decide(f).verdict == Verdict::kVoid && std::string(Decide(f).reason) == "casual");
  f = Agreed();
  f.baseline_ok = false;
  CHECK(std::string(Decide(f).reason) == "record_mismatch");
  f = Agreed();
  f.peer = Outcome::kPlayer2;
  CHECK(Decide(f).verdict == Verdict::kVoid && std::string(Decide(f).reason) == "disagree");
  f = Agreed();
  f.desync_local = true;
  CHECK(std::string(Decide(f).reason) == "desync");
  f = Agreed();
  f.peer_desync = true;
  CHECK(Decide(f).verdict == Verdict::kVoid);
  f = Agreed();
  f.peer.reset();
  CHECK(Decide(f).verdict == Verdict::kVoid && std::string(Decide(f).reason) == "no_peer_result");  // no confirmation
  f.peer_forfeit = true;  // the other one left after my result
  CHECK(Decide(f).verdict == Verdict::kScore);

  // abandon: my game reports no result
  FightFacts left = Agreed();
  left.mine = Outcome::kNone;
  left.peer.reset();
  CHECK(Decide(left).verdict == Verdict::kForfeitLoss && Decide(left).result == Result::kLoss);  // I left a real fight
  left.seconds = kMinFightSeconds - 1;
  CHECK(Decide(left).verdict == Verdict::kVoid);  // a lobby that fell apart
  FightFacts stayed = Agreed();
  stayed.mine = Outcome::kNone;
  stayed.peer.reset();
  stayed.peer_forfeit = true;
  CHECK(Decide(stayed).verdict == Verdict::kWinByForfeit && Decide(stayed).result == Result::kWin);
  stayed.seconds = 5;
  CHECK(Decide(stayed).verdict == Verdict::kVoid);
  FightFacts dropped = Agreed();
  dropped.mine = Outcome::kNone;
  dropped.peer.reset();
  dropped.peer_gone = true;  // the line died with nothing said: nobody is punished
  CHECK(Decide(dropped).verdict == Verdict::kVoid && std::string(Decide(dropped).reason) == "disconnect");
}

Entry Sample() {
  Entry e;
  e.id = MatchId("l", "a", "b", 3);
  e.state = State::kAgreed;
  e.time = 1000;
  e.opponent_elo = 1100;
  e.base = {1000, 4, 3, 7};
  e.target = Apply(e.base, Record{1100, 0, 0, 10}, Result::kWin);
  return e;
}

void TestLedger() {
  Entry e = Sample();
  const auto parsed = FromLine(ToLine(e));
  CHECK(parsed && parsed->id == e.id && parsed->state == State::kAgreed && parsed->base == e.base && parsed->target == e.target &&
        parsed->opponent_elo == 1100 && parsed->time == 1000);
  CHECK(!FromLine("") && !FromLine("short line") && !FromLine(ToLine(e) + " 9") && !FromLine("zzzzzzzzzzzzzzzz bogus 0 0 0 1 2 3 4 1 2 3 4"));
  Ledger ledger;
  ledger.Put(e);
  Entry second = Sample();
  second.id = MatchId("l", "a", "b", 4);
  second.state = State::kApplied;
  ledger.Put(second);
  CHECK(ledger.Pending().size() == 1 && ledger.Find(e.id) == ledger.Pending()[0]);
  Ledger again;
  again.Parse(ledger.Serialize() + "garbage line\n");
  CHECK(again.entries().size() == 2 && again.Find(second.id)->state == State::kApplied);
  e.state = State::kSubmitted;
  ledger.Put(e);  // the same id is the same entry: a repeat can never add a second one
  CHECK(ledger.entries().size() == 2 && ledger.Find(e.id)->state == State::kSubmitted);
  for (uint32_t i = 0; i < 300; ++i) {
    Entry more = Sample();
    more.id = MatchId("l", "a", "b", 100 + i);
    ledger.Put(more);
  }
  Ledger kept;
  kept.Parse(ledger.Serialize());
  CHECK(kept.entries().size() == 200 && kept.Find(MatchId("l", "a", "b", 399)));
}

void TestReadback() {
  const Entry e = Sample();
  CHECK(Reconcile(e, e.target) == Observed::kApplied);
  CHECK(Reconcile(e, e.base) == Observed::kNotApplied);
  Record other = e.base;
  other.matches += 2;  // two games on another PC meanwhile
  CHECK(Reconcile(e, other) == Observed::kUnknown);
  Record sum_twice = e.target;
  sum_twice.wins += 1;
  sum_twice.matches += 1;  // a SUM replayed
  CHECK(Reconcile(e, sum_twice) == Observed::kUnknown);

  Entry fresh = e;
  fresh.attempts = 0;
  CHECK(NextStep(fresh, Observed::kNotApplied, e.time) == Next::kSend);  // never sent
  CHECK(NextStep(fresh, Observed::kApplied, e.time) == Next::kDone);
  CHECK(NextStep(fresh, Observed::kUnknown, e.time) == Next::kGiveUp);   // never replayed on a guess
  Entry sent = e;
  sent.attempts = 1;
  CHECK(NextStep(sent, Observed::kNotApplied, e.time + 30) == Next::kWait);                       // may still appear
  CHECK(NextStep(sent, Observed::kNotApplied, e.time + kRetryAfterSeconds) == Next::kSend);        // one more try
  CHECK(NextStep(sent, Observed::kApplied, e.time + 5) == Next::kDone);                            // it appeared: no resend
  sent.attempts = kMaxAttempts;
  CHECK(NextStep(sent, Observed::kNotApplied, e.time + 100000) == Next::kGiveUp);                  // at most two tries
}

void TestLedgerScope() {
  const std::string dev = MakeScope("prod", "dev-deployment", "puid-a");
  Entry e;
  e.id = "0123456789abcdef";
  e.state = State::kAgreed;
  e.attempts = 1;
  e.time = 1000;
  Ledger ledger;
  ledger.Put(e);
  CHECK(ledger.Belongs(dev));  // unscoped: adopts whoever opens it
  ledger.SetScope(dev);
  Ledger again;
  again.Parse(ledger.Serialize());
  CHECK(again.scope() == dev && again.entries().size() == 1 && again.Belongs(dev));
  CHECK(!again.Belongs(MakeScope("prod", "live-deployment", "puid-a")));  // another deployment: kept apart
  CHECK(!again.Belongs(MakeScope("prod", "dev-deployment", "puid-b")));   // another player: kept apart
  CHECK(again.Find(e.id)->state == State::kAgreed && again.Pending().size() == 1);  // a restart still reconciles it
}

}  // namespace

int main() {
  TestRating();
  TestMatchId();
  TestVerdicts();
  TestLedger();
  TestLedgerScope();
  TestReadback();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
