#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "online/player_match_slots.h"

namespace ssf2t::online {

// One coordinator per EOS lobby. The bridge owns it on the EOS callback thread
// and passes identities from EOS membership, never from chat or UI payloads.
class CasualRoom {
 public:
  static constexpr uint32_t kProtocol = 1;
  static constexpr size_t kMaxMembers = PlayerMatchSlots::kMaximum;

  struct FightId {
    std::string lobby;
    uint64_t number = 0;
    bool operator==(const FightId&) const = default;
  };

  struct Fight {
    FightId id;
    std::array<std::string, 2> players;
  };

  enum class JoinResult { kJoined, kAlreadyMember, kFull, kClosed, kInvalid };
  enum class Role { kWatching, kQueued, kFighting, kWaitingForChallenger };
  enum class ReportResult { kIgnored, kWaiting, kAgreed, kDisputed, kInterrupted };

  struct MemberView {
    std::string id;
    Role role;
    bool owner;
  };

  CasualRoom(std::string lobby, std::string owner, size_t capacity)
      : lobby_(std::move(lobby)), owner_(std::move(owner)),
        capacity_(std::clamp(capacity, size_t{2}, kMaxMembers)) {
    if (!lobby_.empty() && !owner_.empty()) members_.push_back({owner_});
  }

  bool Open() const { return !members_.empty(); }
  const std::string& LobbyId() const { return lobby_; }
  const std::string& Owner() const { return owner_; }
  size_t Count() const { return members_.size(); }
  size_t Capacity() const { return capacity_; }
  const std::vector<std::string>& Queue() const { return queue_; }
  const std::optional<Fight>& CurrentFight() const { return fight_; }
  std::vector<MemberView> Members() const {
    std::vector<MemberView> view;
    view.reserve(Count());
    for (const auto& member : members_) {
      auto role = Role::kWatching;
      if (IsFighter(member.id)) role = Role::kFighting;
      else if (member.id == incumbent_) role = Role::kWaitingForChallenger;
      else if (std::ranges::find(queue_, member.id) != queue_.end()) role = Role::kQueued;
      view.push_back({member.id, role, member.id == owner_});
    }
    return view;
  }
  bool IsMember(std::string_view id) const {
    return std::ranges::any_of(members_, [id](const Member& member) { return member.id == id; });
  }

  // Only explicit opt-in adds a member to the queue. A late joiner can just watch.
  JoinResult Join(std::string_view id) {
    if (!Open()) return JoinResult::kClosed;
    if (id.empty()) return JoinResult::kInvalid;
    if (IsMember(id)) return JoinResult::kAlreadyMember;
    if (Count() == Capacity()) return JoinResult::kFull;
    members_.push_back({std::string(id)});
    return JoinResult::kJoined;
  }

  bool SetQueued(std::string_view member, bool queued) {
    if (!IsMember(member) || IsFighter(member)) return false;
    if (member == incumbent_) {
      if (!queued) incumbent_.clear();
      return true;
    }
    const auto entry = std::ranges::find(queue_, member);
    if (queued && entry == queue_.end()) queue_.emplace_back(member);
    if (!queued && entry != queue_.end()) queue_.erase(entry);
    return true;
  }

  bool SetRequeueOnLoss(std::string_view member, bool enabled) {
    const auto entry = std::ranges::find(members_, member, &Member::id);
    if (entry == members_.end()) return false;
    entry->requeue_on_loss = enabled;
    return true;
  }

  // EOS host migration stays disabled. Once the owner leaves, no callback can
  // reopen this room. A fighter leaving invalidates just that fight.
  bool Leave(std::string_view member) {
    if (member.empty() || !IsMember(member)) return false;
    if (member == owner_) {
      members_.clear();
      queue_.clear();
      incumbent_.clear();
      fight_.reset();
      return true;
    }
    const auto fighter = IsFighter(member);
    if (fighter) {
      const auto& players = fight_->players;
      incumbent_ = players[players[0] == member ? 1 : 0];
    }
    const auto entry = std::ranges::find(members_, member, &Member::id);
    const auto queued = std::ranges::find(queue_, member);
    if (incumbent_ == member) incumbent_.clear();
    if (queued != queue_.end()) queue_.erase(queued);
    members_.erase(entry);
    if (fighter) ResetFight();
    return true;
  }

  // Mirror the pair selected by TU023. Do not apply the separate
  // coordinator's queue or winner policy to a native Player Match.
  bool ObserveNativePair(std::string_view first, std::string_view second) {
    if (!Open() || first == second || !IsMember(first) || !IsMember(second)) return false;
    ResetFight();
    fight_ = Fight{{lobby_, ++next_fight_}, {std::string(first), std::string(second)}};
    return true;
  }

  void EndNativePair() { ResetFight(); }

  bool StartNext(std::string_view caller) {
    const size_t needed = incumbent_.empty() ? 2 : 1;
    if (caller != owner_ || !Open() || fight_ || queue_.size() < needed) return false;
    std::array<std::string, 2> players{needed == 2 ? queue_[0] : incumbent_, queue_[needed - 1]};
    queue_.erase(queue_.begin(), queue_.begin() + needed);
    incumbent_.clear();
    fight_ = Fight{{lobby_, ++next_fight_}, std::move(players)};
    return true;
  }

  // Outcomes are numbered from the host's fighter assignment. Only the two
  // authenticated fighters can agree on a result. Zero interrupts the fight.
  ReportResult Report(const FightId& id, std::string_view fighter, unsigned outcome) {
    if (!Matches(id) || !IsFighter(fighter) || outcome > 3) return ReportResult::kIgnored;
    if (outcome == 0) {
      Cancel(id);
      return ReportResult::kInterrupted;
    }
    const size_t slot = fight_->players[0] == fighter ? 0 : 1;
    if (results_[slot]) return ReportResult::kIgnored;
    results_[slot] = outcome;
    if (!results_[1 - slot]) return ReportResult::kWaiting;
    if (results_[1 - slot] != outcome) {
      Cancel(id);
      return ReportResult::kDisputed;
    }
    if (outcome == 3) Cancel(id);
    else Finish(id, fight_->players[outcome - 1]);
    return ReportResult::kAgreed;
  }

  // Consume a result validated by the coordinator. Reject results for old rooms,
  // fights, and non-combatants before doing anything to the queue.
  bool Finish(const FightId& id, std::string_view winner) {
    if (!Matches(id) || !IsFighter(winner)) return false;
    const auto& players = fight_->players;
    const std::string& loser = players[players[0] == winner ? 1 : 0];
    const auto entry = std::ranges::find(members_, loser, &Member::id);
    if (entry != members_.end() && entry->requeue_on_loss) queue_.push_back(loser);
    incumbent_.assign(winner);
    ResetFight();
    return true;
  }

  // A failed assignment releases its fight ID and restores queue order. The
  // caller can retry after resolving the condition that prevented the start.
  bool Cancel(const FightId& id) {
    if (!Matches(id)) return false;
    const auto& players = fight_->players;
    queue_.insert(queue_.begin(), players.begin(), players.end());
    ResetFight();
    return true;
  }

 private:
  struct Member {
    std::string id;
    bool requeue_on_loss = false;
  };

  bool IsFighter(std::string_view id) const {
    return fight_ && (fight_->players[0] == id || fight_->players[1] == id);
  }
  bool Matches(const FightId& id) const { return fight_ && fight_->id == id; }
  void ResetFight() {
    fight_.reset();
    results_ = {};
  }

  std::string lobby_, owner_;
  size_t capacity_;
  uint64_t next_fight_ = 0;
  std::vector<Member> members_;
  std::vector<std::string> queue_;
  std::optional<Fight> fight_;
  std::array<unsigned, 2> results_{};
  std::string incumbent_;
};

}  // namespace ssf2t::online
