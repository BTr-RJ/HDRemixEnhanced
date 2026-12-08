#include <algorithm>
#include <array>
#include <cassert>

#include "online/ranked.h"
#include "online/tournament.h"

namespace rk = ssf2t::online::ranked;
namespace tour = ssf2t::tournament;

int main() {
  struct Candidate { int id, elo, ping; };
  std::array<Candidate, 7> candidates{{
      {0, 1150, 9}, {1, 1002, 70}, {2, 1149, 30}, {3, 999, -1}, {4, 1010, 30}, {5, -1, 5}, {6, 850, 8},
  }};
  std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
    return rk::SearchOrder(1000, a.elo, a.ping) < rk::SearchOrder(1000, b.elo, b.ping);
  });
  const std::array<int, 7> order{2, 4, 1, 3, 6, 0, 5};
  for (std::size_t i = 0; i < order.size(); ++i) assert(candidates[i].id == order[i]);
  assert(!rk::CanRecordFight(false, false));
  assert(!rk::CanRecordFight(false, true));
  assert(!rk::CanRecordFight(true, true));
  assert(rk::CanRecordFight(true, false));

  auto bracket = tour::Bracket::Start({4, 2}).value();
  assert(bracket.NextFor(0) == 0 && bracket.NextFor(2) == 1 && bracket.champion() == tour::kNoSeat);
  const auto agree = [&](int series, tour::Verdict verdict) {
    const auto match = bracket.matches()[series];
    const tour::Report report{series, match.attempt, match.game, verdict};
    assert(bracket.Vote(match.seats[0], report));
    assert(bracket.Vote(match.seats[0], report));  // retransmission before the opponent votes
    assert(bracket.Vote(match.seats[1], report));
    assert(!bracket.Vote(match.seats[1], report));  // a completed game never increments twice
  };
  const tour::Report first{0, 1, 1, tour::Verdict::kFirst};
  assert(bracket.Vote(0, first));
  assert(bracket.Vote(1, {0, 1, 1, tour::Verdict::kSecond}));
  assert(bracket.matches()[0].phase == tour::Phase::kDisputed);
  assert(bracket.Retry(0));
  assert(!bracket.Vote(0, first));
  agree(0, tour::Verdict::kFirst);
  agree(0, tour::Verdict::kFirst);
  assert(bracket.matches()[0].winner == 0);
  assert(bracket.Interrupt(2));
  assert(bracket.Retry(1));
  agree(1, tour::Verdict::kSecond);
  agree(1, tour::Verdict::kSecond);
  assert(bracket.NextFor(0) == 2 && bracket.NextFor(3) == 2);
  agree(2, tour::Verdict::kDraw);
  agree(2, tour::Verdict::kFirst);
  agree(2, tour::Verdict::kFirst);
  assert(bracket.champion() == 0);
  const auto replica = tour::Bracket::Decode(bracket.Encode());
  assert(replica && replica->champion() == 0 && replica->revision() == bracket.revision());
  auto withdrawn = tour::Bracket::Start({4, 2}).value();
  assert(withdrawn.Withdraw(0) && withdrawn.dropped(0));
  assert(withdrawn.matches()[0].winner == 1 && !withdrawn.Withdraw(0));
}
