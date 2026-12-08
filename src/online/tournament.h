#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssf2t::tournament {

inline constexpr int kNoSeat = -1;
inline constexpr int kMaxSeats = 32;
inline constexpr int kMaxWins = 9;
// Reserved arguments to the TU023 menu script native GetIsReady. Stock callers only use player slots.
inline constexpr int kOpenFightSettings = 64;
inline constexpr int kCreateFight = 65;
inline constexpr int kReturnToBracket = 66;

struct Rules {
  int seats = 4;
  int wins = 2;

  bool Valid() const {
    return seats >= 2 && seats <= kMaxSeats && std::has_single_bit(unsigned(seats)) && wins >= 1 && wins <= kMaxWins;
  }
  bool Pilot() const { return (seats == 4 || seats == 8) && wins == 2; }
};

enum class Phase { kWaiting, kReady, kDisputed, kInterrupted, kComplete };
enum class Verdict { kDraw, kFirst, kSecond, kInterrupted };

struct Report {
  int series = -1;
  int attempt = 0;
  int game = 0;
  Verdict verdict = Verdict::kInterrupted;

  bool operator==(const Report&) const = default;
};

struct Series {
  std::array<int, 2> seats{kNoSeat, kNoSeat};
  std::array<int, 2> score{};
  int attempt = 1;
  int game = 1;
  Phase phase = Phase::kWaiting;
  int winner = kNoSeat;
};

struct Integers {
  std::string_view rest;

  std::optional<int> Read() {
    if (rest.empty()) return {};
    const size_t space = rest.find(' ');
    const auto word = rest.substr(0, space);
    rest = space == rest.npos ? std::string_view{} : rest.substr(space + 1);
    int value = 0;
    const auto parsed = std::from_chars(word.data(), word.data() + word.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != word.data() + word.size()) return {};
    return value;
  }
};

inline void AppendInteger(std::string& wire, int value) { wire += ' ' + std::to_string(value); }

inline std::string EncodeReport(const Report& report) {
  std::string wire = std::to_string(report.series);
  AppendInteger(wire, report.attempt);
  AppendInteger(wire, report.game);
  AppendInteger(wire, int(report.verdict));
  return wire;
}

inline std::optional<Report> DecodeReport(std::string_view wire) {
  Integers reader{wire};
  const auto series = reader.Read(), attempt = reader.Read(), game = reader.Read(), verdict = reader.Read();
  if (!series || *series < 0 || *series >= kMaxSeats - 1 || !attempt || *attempt <= 0 || !game || *game <= 0 ||
      !verdict || *verdict < int(Verdict::kDraw) || *verdict > int(Verdict::kInterrupted) || !reader.rest.empty())
    return {};
  return Report{*series, *attempt, *game, Verdict(*verdict)};
}

class Bracket {
 public:
  static std::optional<Bracket> Start(Rules rules) {
    if (!rules.Valid()) return {};
    return Bracket(rules);
  }

  const std::vector<Series>& matches() const { return matches_; }
  const Rules& rules() const { return rules_; }
  int revision() const { return revision_; }
  int champion() const { return matches_.back().winner; }
  bool dropped(int seat) const { return seat >= 0 && seat < rules_.seats && (withdrawn_ & (uint32_t{1} << seat)); }

  int NextFor(int seat) const {
    if (seat == kNoSeat || dropped(seat)) return -1;
    for (int i = 0; i < int(matches_.size()); ++i) {
      const auto& match = matches_[i];
      if (match.phase != Phase::kWaiting && match.phase != Phase::kComplete && Side(match, seat) >= 0) return i;
    }
    return -1;
  }

  // A newer report cannot replace a vote for the same game. Old attempts are rejected.
  bool Vote(int seat, const Report& report) {
    if (!Index(report.series)) return false;
    auto& match = matches_[report.series];
    const int side = Side(match, seat);
    if (side < 0 || match.phase != Phase::kReady || report.attempt != match.attempt || report.game != match.game ||
        report.verdict < Verdict::kDraw || report.verdict > Verdict::kInterrupted) return false;
    auto& votes = votes_[report.series];
    if (votes[side]) return *votes[side] == report.verdict;
    votes[side] = report.verdict;
    if (report.verdict == Verdict::kInterrupted) return Interrupt(seat);
    if (!votes[0] || !votes[1]) return true;
    if (votes[0] != votes[1]) {
      match.phase = Phase::kDisputed;
    } else {
      if (*votes[0] != Verdict::kDraw) {
        const int winner = *votes[0] == Verdict::kFirst ? 0 : 1;
        if (++match.score[winner] == rules_.wins) Complete(report.series, match.seats[winner]);
      }
      ++match.game;
      votes = {};
    }
    ++revision_;
    return true;
  }

  bool Interrupt(int seat) {
    const int id = NextFor(seat);
    if (!Index(id) || matches_[id].phase != Phase::kReady) return false;
    matches_[id].phase = Phase::kInterrupted;
    ++revision_;
    return true;
  }

  bool Retry(int id) {
    if (!Index(id)) return false;
    auto& match = matches_[id];
    if (match.phase != Phase::kDisputed && match.phase != Phase::kInterrupted) return false;
    match.phase = Phase::kReady;
    ++match.attempt;
    votes_[id] = {};
    ++revision_;
    return true;
  }

  bool Withdraw(int seat) {
    if (seat < 0 || seat >= rules_.seats || dropped(seat) || champion() != kNoSeat) return false;
    const int id = NextFor(seat);
    const bool alive = id >= 0 || std::any_of(matches_.begin(), matches_.end(), [&](const Series& match) {
      return match.phase == Phase::kWaiting && Side(match, seat) >= 0;
    });
    if (!alive) return false;
    withdrawn_ |= uint32_t{1} << seat;
    if (id >= 0) Complete(id, matches_[id].seats[1 - Side(matches_[id], seat)]);
    ++revision_;
    return true;
  }

  // The coordinator publishes an immutable roster separately. This wire contains only seat numbers.
  std::string Encode() const {
    std::string out = "1";
    AppendInteger(out, rules_.seats);
    AppendInteger(out, rules_.wins);
    AppendInteger(out, revision_);
    for (const auto& m : matches_) {
      for (int seat : m.seats) AppendInteger(out, seat);
      for (int score : m.score) AppendInteger(out, score);
      AppendInteger(out, m.attempt);
      AppendInteger(out, m.game);
      AppendInteger(out, int(m.phase));
      AppendInteger(out, m.winner);
    }
    return out;
  }

  static std::optional<Bracket> Decode(std::string_view wire) {
    if (wire.size() > 4096) return {};
    Integers reader{wire};
    const auto version = reader.Read(), seats = reader.Read(), wins = reader.Read(), revision = reader.Read();
    if (version != 1 || !seats || !wins || !revision || *revision < 1) return {};
    auto bracket = Start({*seats, *wins});
    if (!bracket) return {};
    bracket->revision_ = *revision;
    for (int i = 0; i < int(bracket->matches_.size()); ++i) {
      const auto first = reader.Read(), second = reader.Read(), s1 = reader.Read(), s2 = reader.Read(),
                 attempt = reader.Read(), game = reader.Read(), phase = reader.Read(), winner = reader.Read();
      if (!first || !second || !s1 || !s2 || !attempt || !game || !phase || !winner ||
          *first < kNoSeat || *first >= *seats || *second < kNoSeat || *second >= *seats ||
          (*first == *second && *first != kNoSeat) || *s1 < 0 || *s1 > *wins || *s2 < 0 || *s2 > *wins ||
          *attempt < 1 || *game < 1 || *phase < int(Phase::kWaiting) || *phase > int(Phase::kComplete) ||
          *winner < kNoSeat || *winner >= *seats) return {};
      if (*phase == int(Phase::kWaiting) ? (*first >= 0 && *second >= 0) : (*first < 0 || *second < 0)) return {};
      if (*phase == int(Phase::kComplete) ? (*winner != *first && *winner != *second) : (*winner != kNoSeat)) return {};
      if (*phase != int(Phase::kComplete) && (*s1 == *wins || *s2 == *wins)) return {};
      if (i < *seats / 2) {
        if (*first != i * 2 || *second != i * 2 + 1) return {};
      } else {
        const size_t child = size_t((i - *seats / 2) * 2);
        if (*first != bracket->matches_[child].winner || *second != bracket->matches_[child + 1].winner) return {};
      }
      bracket->matches_[i] = {{*first, *second}, {*s1, *s2}, *attempt, *game, Phase(*phase), *winner};
    }
    if (!reader.rest.empty()) return {};
    return bracket;
  }

 private:
  explicit Bracket(Rules rules) : rules_(rules), matches_(rules.seats - 1), votes_(rules.seats - 1) {
    for (int i = 0; i < rules_.seats / 2; ++i) {
      matches_[i].seats = {i * 2, i * 2 + 1};
      matches_[i].phase = Phase::kReady;
    }
  }

  bool Index(int id) const { return id >= 0 && id < int(matches_.size()); }

  static int Side(const Series& match, int seat) {
    if (seat == kNoSeat) return -1;
    if (match.seats[0] == seat) return 0;
    return match.seats[1] == seat ? 1 : -1;
  }

  void Complete(int id, int winner) {
    auto& match = matches_[id];
    match.phase = Phase::kComplete;
    match.winner = winner;
    votes_[id] = {};
    if (id == int(matches_.size()) - 1) return;
    const int parent_id = rules_.seats / 2 + id / 2;
    auto& parent = matches_[parent_id];
    parent.seats[id % 2] = winner;
    if (parent.seats[0] == kNoSeat || parent.seats[1] == kNoSeat) return;
    if (dropped(parent.seats[0])) Complete(parent_id, parent.seats[1]);
    else if (dropped(parent.seats[1])) Complete(parent_id, parent.seats[0]);
    else parent.phase = Phase::kReady;
  }

  Rules rules_;
  std::vector<Series> matches_;
  std::vector<std::array<std::optional<Verdict>, 2>> votes_;
  uint32_t withdrawn_ = 0;
  int revision_ = 1;
};

}  // namespace ssf2t::tournament
