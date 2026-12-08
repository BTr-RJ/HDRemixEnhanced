#include "online/tournament_wire.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace ssf2t::tournament;

#define CHECK(value) do { if (!(value)) { std::cerr << __LINE__ << ": " << #value << '\n'; std::exit(1); } } while (false)

void CompleteBracket(int entrants) {
  auto bracket = Bracket::Start({entrants, 2}).value();
  for (int id = 0; id < entrants - 1; ++id) {
    const auto series = bracket.matches()[id];
    CHECK(series.phase == Phase::kReady);
    for (int game = 1; game <= 2; ++game) {
      const Report win{id, 1, game, Verdict::kFirst};
      CHECK(DecodeReport(EncodeReport(win)) == win);
      CHECK(!bracket.Vote(kNoSeat, win));
      CHECK(bracket.Vote(series.seats[0], win));
      CHECK(bracket.Vote(series.seats[0], win));
      CHECK(bracket.matches()[id].score[0] == game - 1);
      const int revision = bracket.revision();
      CHECK(bracket.Vote(series.seats[1], win));
      CHECK(bracket.revision() == revision + 1);
      CHECK(!bracket.Vote(series.seats[0], win));
      const auto snapshot = Bracket::Decode(bracket.Encode());
      CHECK(snapshot && snapshot->Encode() == bracket.Encode());
    }
    CHECK(bracket.matches()[id].winner == series.seats[0]);
  }
  CHECK(bracket.champion() == 0);
  CHECK(bracket.NextFor(0) == -1);
}

void Recovery() {
  auto bracket = Bracket::Start({4, 2}).value();
  CHECK(bracket.Vote(1, {0, 1, 1, Verdict::kFirst}));
  CHECK(!bracket.Vote(1, {0, 1, 1, Verdict::kSecond}));
  CHECK(bracket.Vote(0, {0, 1, 1, Verdict::kSecond}));
  CHECK(bracket.matches()[0].phase == Phase::kDisputed);
  CHECK(!bracket.Vote(1, {0, 1, 1, Verdict::kSecond}));
  CHECK(bracket.Retry(0));
  CHECK(!bracket.Vote(0, {0, 1, 1, Verdict::kSecond}));
  CHECK(bracket.Vote(0, {0, 2, 1, Verdict::kInterrupted}));
  CHECK(bracket.matches()[0].phase == Phase::kInterrupted);
  CHECK(bracket.Retry(0));
  CHECK(bracket.Vote(1, {0, 3, 1, Verdict::kDraw}));
  CHECK(bracket.Vote(0, {0, 3, 1, Verdict::kDraw}));
  CHECK(bracket.matches()[0].game == 2);
  CHECK(bracket.matches()[0].score[0] == 0 && bracket.matches()[0].score[1] == 0);
  CHECK(bracket.Withdraw(0));
  CHECK(bracket.matches()[0].winner == 1);
  CHECK(bracket.Withdraw(3));
  CHECK(bracket.matches()[1].winner == 2);
  CHECK(bracket.NextFor(1) == 2);
  CHECK(bracket.Interrupt(1));
  CHECK(bracket.Retry(2));
  CHECK(bracket.Vote(1, {2, 2, 1, Verdict::kSecond}));
  CHECK(bracket.Vote(2, {2, 2, 1, Verdict::kSecond}));
  CHECK(bracket.Interrupt(2));
  CHECK(bracket.Retry(2));
  CHECK(!bracket.Vote(1, {2, 2, 2, Verdict::kSecond}));
  CHECK(bracket.Vote(2, {2, 3, 2, Verdict::kSecond}));
  CHECK(bracket.Vote(1, {2, 3, 2, Verdict::kSecond}));
  CHECK(bracket.champion() == 2);
}

int main() {
  for (int entrants : {4, 8, 16, 32}) CompleteBracket(entrants);
  Recovery();
  View view;
  view.room = "local-test-room";
  view.coordinator = true;
  view.capacity = 4;
  view.names = {"BTr", "Guest \"two\"", "", "Other"};
  view.bracket = Bracket::Start({4, 2});
  const auto clone = DecodeView(EncodeView(view));
  CHECK(clone && clone->names == view.names && clone->bracket->Encode() == view.bracket->Encode());
  view.capacity = 8;
  CHECK(!DecodeView(EncodeView(view)));
  CHECK(!Bracket::Start({6, 2}));
  CHECK(!Bracket::Decode("1 4 2 1"));
  CHECK(!DecodeReport("0 1 1 5"));
  CHECK(!DecodeReport("0 1 1 1 0"));
  std::cout << "Tournament bracket: full 4, 8, 16, 32 seat simulations and recovery passed\n";
}
