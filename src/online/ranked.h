#pragma once

// Ranked rules and bookkeeping, independent of EOS and of the game: rating maths, the verdict of a fight from what both
// players reported, and the ledger that keeps a result from being counted twice. The EOS bridge supplies the facts and
// writes the stats; this file only decides. Integrity is by honour: every client computes and ingests its own stats
// (docs/ranked.md), and the ledger is each player's own record, not a proof.
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssf2t::online::ranked {

// The stats and the board of the product (Epic Developer Portal, see docs/ranked.md).
inline constexpr char kStatElo[] = "SSF2T_ELO";          // LATEST
inline constexpr char kStatWins[] = "SSF2T_WINS";        // SUM
inline constexpr char kStatLosses[] = "SSF2T_LOSSES";    // SUM
inline constexpr char kStatMatches[] = "SSF2T_MATCHES";  // SUM
inline constexpr char kBoard[] = "SSF2T_RANKED";         // over SSF2T_ELO

inline constexpr int32_t kStartElo = 1000, kMinElo = 100, kMaxElo = 4000;
// A fight interrupted before this many seconds counts for nobody (a lobby that fell apart is not a loss).
inline constexpr int kMinFightSeconds = 20;
// A submission that Epic acknowledged may still not be readable; it is read back for this long before it is doubted.
inline constexpr int kReadbackSeconds = 25;
// An unconfirmed submission is sent again at most once, and only this long after the first try.
inline constexpr int kRetryAfterSeconds = 120;
inline constexpr int kMaxAttempts = 2;

inline int64_t RatingTier(int32_t own_elo, int64_t opponent_elo) {
  if (opponent_elo < 0) return 1000;
  const int64_t distance = opponent_elo - own_elo;
  return (distance < 0 ? -distance : distance) / 150;
}

inline std::pair<int64_t, int> SearchOrder(int32_t own_elo, int64_t opponent_elo, int ping_ms) {
  return {RatingTier(own_elo, opponent_elo), ping_ms < 0 ? 100000 : ping_ms};
}

inline bool CanRecordFight(bool ranked_lobby, bool tournament_lobby) {
  return ranked_lobby && !tournament_lobby;
}

struct Record {
  int32_t elo = kStartElo, wins = 0, losses = 0, matches = 0;
  friend bool operator==(const Record&, const Record&) = default;
  bool SameCounters(const Record& o) const { return wins == o.wins && losses == o.losses && matches == o.matches; }
};

enum class Outcome { kNone, kPlayer1, kPlayer2, kDraw };  // what a game reports: '0' (interrupted), '1', '2', '3'
enum class Result { kWin, kLoss, kDraw };

inline Outcome OutcomeOf(char code) {
  return code == '1' ? Outcome::kPlayer1 : code == '2' ? Outcome::kPlayer2 : code == '3' ? Outcome::kDraw : Outcome::kNone;
}

// ---- rating -----------------------------------------------------------------------------------------------------

inline int KFactor(int32_t matches) { return matches < 10 ? 40 : matches < 40 ? 28 : 20; }

// Expected score in thousandths, from a table and integers only, so Windows and Linux always agree.
inline int32_t ExpectedPermille(int32_t own, int32_t other) {
  static constexpr int16_t kTable[] = {500, 536, 571, 606, 640, 673, 703, 733, 760, 785, 808, 830, 849, 867, 882, 896, 909,
                                       920, 930, 939, 947, 954, 960, 965, 969, 973, 977, 980, 983, 985, 987, 989, 990};  // d / 25
  const int32_t diff = std::clamp(own - other, -800, 800);
  const int32_t d = diff < 0 ? -diff : diff;
  const int32_t i = d / 25, r = d % 25;
  const int32_t value = i >= 32 ? kTable[32] : kTable[i] + (kTable[i + 1] - kTable[i]) * r / 25;
  return diff < 0 ? 1000 - value : value;
}

inline Record Apply(const Record& me, const Record& other, Result result) {
  const int32_t score = result == Result::kWin ? 1000 : result == Result::kDraw ? 500 : 0;
  const int32_t raw = KFactor(me.matches) * (score - ExpectedPermille(me.elo, other.elo));
  const int32_t delta = (raw >= 0 ? raw + 500 : raw - 500) / 1000;  // half away from zero
  Record next = me;
  next.elo = std::clamp(me.elo + delta, kMinElo, kMaxElo);
  ++next.matches;
  if (result == Result::kWin) ++next.wins;
  if (result == Result::kLoss) ++next.losses;
  return next;
}

// ---- identity of a match ----------------------------------------------------------------------------------------

// The same on both sides: the lobby, the two players (in any order) and which fight of the lobby it is.
inline std::string MatchId(std::string_view lobby, std::string_view a, std::string_view b, uint32_t fight) {
  if (b < a) std::swap(a, b);
  uint64_t hash = 1469598103934665603ull;
  for (const std::string_view part : {std::string_view("ssf2t-ranked"), lobby, a, b}) {
    for (const unsigned char c : part) hash = (hash ^ c) * 1099511628211ull;
    hash = (hash ^ '|') * 1099511628211ull;
  }
  hash = (hash ^ fight) * 1099511628211ull;
  static constexpr char kHex[] = "0123456789abcdef";
  std::string id(16, '0');
  for (int i = 15; i >= 0; --i, hash >>= 4) id[i] = kHex[hash & 15];
  return id;
}

// ---- the verdict ------------------------------------------------------------------------------------------------

struct FightFacts {
  bool ranked_lobby = false;   // both players entered through the Ranked path
  bool baseline_ok = false;    // the record each declared is the one Epic shows
  bool i_am_player1 = false;
  Outcome mine = Outcome::kNone;       // what my game reported
  bool desync_local = false;           // my game saw a checksum mismatch
  std::optional<Outcome> peer;         // what the other game reported, if it did
  bool peer_desync = false;
  bool peer_forfeit = false;           // the other bridge said it was leaving
  bool peer_gone = false;              // the connection is lost and nothing was said
  int seconds = 0;                     // how long the fight ran
};

enum class Verdict { kScore, kForfeitLoss, kWinByForfeit, kVoid };
struct Decision {
  Verdict verdict = Verdict::kVoid;
  Result result = Result::kLoss;
  const char* reason = "";
};

inline Decision Decide(const FightFacts& f) {
  const auto voided = [](const char* why) { return Decision{Verdict::kVoid, Result::kLoss, why}; };
  if (!f.ranked_lobby) return voided("casual");
  if (!f.baseline_ok) return voided("record_mismatch");
  if (f.desync_local || f.peer_desync) return voided("desync");
  const bool long_enough = f.seconds >= kMinFightSeconds;
  const auto result_of = [&](Outcome o) {
    return o == Outcome::kDraw ? Result::kDraw : (o == Outcome::kPlayer1) == f.i_am_player1 ? Result::kWin : Result::kLoss;
  };
  if (f.mine != Outcome::kNone) {
    const bool peer_left = f.peer_forfeit || (f.peer && *f.peer == Outcome::kNone);
    if (f.peer && *f.peer != Outcome::kNone) {
      if (*f.peer != f.mine) return voided("disagree");
      return {Verdict::kScore, result_of(f.mine), "confirmed"};
    }
    if (peer_left) return {Verdict::kScore, result_of(f.mine), "peer_left_after_result"};
    return voided("no_peer_result");
  }
  if (f.peer_forfeit || (f.peer && *f.peer == Outcome::kNone && !f.peer_gone)) {
    // the other player left while I stayed
    return long_enough ? Decision{Verdict::kWinByForfeit, Result::kWin, "peer_forfeit"} : voided("left_early");
  }
  if (f.peer_gone) return voided("disconnect");
  return long_enough ? Decision{Verdict::kForfeitLoss, Result::kLoss, "i_left"} : voided("left_early");
}

// ---- the ledger --------------------------------------------------------------------------------------------------

enum class State { kStarted, kAgreed, kSubmitted, kApplied, kUnresolved, kVoid };

inline constexpr std::array<std::string_view, 6> kStateNames = {"started", "agreed", "submitted", "applied", "unresolved", "void"};

struct Entry {
  std::string id;
  State state = State::kStarted;
  int attempts = 0;
  int64_t time = 0;       // when it was first agreed (seconds)
  Record base, target;    // my record before, and the one this result leads to
  int32_t opponent_elo = kStartElo;
};

inline std::string ToLine(const Entry& e) {
  std::string line = e.id + ' ' + std::string(kStateNames[size_t(e.state)]) + ' ' + std::to_string(e.attempts) + ' ' +
                     std::to_string(e.time) + ' ' + std::to_string(e.opponent_elo);
  for (const Record* r : {&e.base, &e.target}) {
    line += ' ' + std::to_string(r->elo) + ' ' + std::to_string(r->wins) + ' ' + std::to_string(r->losses) + ' ' +
            std::to_string(r->matches);
  }
  return line;
}

inline std::optional<Entry> FromLine(std::string_view line) {
  std::vector<std::string_view> words;
  for (size_t at = 0; at < line.size();) {
    const size_t end = std::min(line.find(' ', at), line.size());
    if (end > at) words.push_back(line.substr(at, end - at));
    at = end + 1;
  }
  if (words.size() != 13 || words[0].size() != 16) return {};
  Entry e;
  e.id = std::string(words[0]);
  const auto state = std::find(kStateNames.begin(), kStateNames.end(), words[1]);
  if (state == kStateNames.end()) return {};
  e.state = State(state - kStateNames.begin());
  const auto number = [&](size_t i, auto& out) {
    return std::from_chars(words[i].data(), words[i].data() + words[i].size(), out).ec == std::errc{};
  };
  if (!number(2, e.attempts) || !number(3, e.time) || !number(4, e.opponent_elo)) return {};
  for (size_t r = 0; r < 2; ++r) {
    Record& rec = r ? e.target : e.base;
    if (!number(5 + r * 4, rec.elo) || !number(6 + r * 4, rec.wins) || !number(7 + r * 4, rec.losses) ||
        !number(8 + r * 4, rec.matches))
      return {};
  }
  return e;
}

// Whose results a ledger holds: product, deployment and player (all the full ids). A ledger of another scope is never
// mixed into this one, so Dev and Live, or two players on one PC, keep separate histories.
inline std::string MakeScope(std::string_view product, std::string_view deployment, std::string_view puid) {
  return std::string(product) + '/' + std::string(deployment) + '/' + std::string(puid);
}

class Ledger {
 public:
  void Parse(std::string_view text) {
    entries_.clear();
    scope_.clear();
    for (size_t at = 0; at < text.size();) {
      const size_t end = std::min(text.find('\n', at), text.size());
      const std::string_view line = text.substr(at, end - at);
      if (line.substr(0, 7) == "#scope ") scope_ = std::string(line.substr(7));
      else if (auto entry = FromLine(line)) entries_.push_back(std::move(*entry));
      at = end + 1;
    }
  }
  // An unscoped ledger (written before scopes existed) belongs to whoever opens it first.
  bool Belongs(std::string_view scope) const { return scope_.empty() || scope_ == scope; }
  void SetScope(std::string scope) { scope_ = std::move(scope); }
  const std::string& scope() const { return scope_; }
  std::string Serialize() const {
    std::string text = scope_.empty() ? std::string() : "#scope " + scope_ + '\n';
    const size_t first = entries_.size() > kKeep ? entries_.size() - kKeep : 0;
    for (size_t i = first; i < entries_.size(); ++i) text += ToLine(entries_[i]) + '\n';
    return text;
  }
  Entry* Find(std::string_view id) {
    for (Entry& e : entries_) {
      if (e.id == id) return &e;
    }
    return nullptr;
  }
  Entry& Put(Entry entry) {
    if (Entry* old = Find(entry.id)) return *old = std::move(entry);
    entries_.push_back(std::move(entry));
    return entries_.back();
  }
  // The entries whose outcome in the stats is still not known.
  std::vector<Entry*> Pending() {
    std::vector<Entry*> out;
    for (Entry& e : entries_) {
      if (e.state == State::kStarted || e.state == State::kAgreed || e.state == State::kSubmitted) out.push_back(&e);
    }
    return out;
  }
  const std::vector<Entry>& entries() const { return entries_; }

 private:
  static constexpr size_t kKeep = 200;
  std::vector<Entry> entries_;
  std::string scope_;
};

// What the stats read back say about an entry that was agreed: Epic gives no transaction and no de-duplication, so the
// counters are compared with what they were before (not applied) and with what they should be after (applied).
enum class Observed { kNotApplied, kApplied, kUnknown };

inline Observed Reconcile(const Entry& e, const Record& seen) {
  if (seen.SameCounters(e.target)) return Observed::kApplied;
  if (seen.SameCounters(e.base)) return Observed::kNotApplied;
  return Observed::kUnknown;
}

enum class Next { kDone, kWait, kSend, kGiveUp };

// The step after a read-back. A send is repeated only when the stats still show the old counters, a safe time after the
// first try and at most once more; anything the counters cannot explain is left alone and never replayed.
inline Next NextStep(const Entry& e, Observed seen, int64_t now) {
  if (seen == Observed::kApplied) return Next::kDone;
  if (seen == Observed::kUnknown) return Next::kGiveUp;
  if (e.attempts >= kMaxAttempts) return Next::kGiveUp;
  return e.attempts == 0 || now - e.time >= kRetryAfterSeconds ? Next::kSend : Next::kWait;
}

}  // namespace ssf2t::online::ranked
