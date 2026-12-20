#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "online/casual_room.h"

namespace ssf2t::netplay {

// The viewer consumes confirmed inputs only. A full window requests a new
// verified starting point for that viewer and has no effect on the fighters.
class SpectatorInputBuffer {
 public:
  using FightId = online::CasualRoom::FightId;
  using FrameInputs = std::array<uint16_t, 2>;
  enum class Receive { kAccepted, kOldFight, kNeedStartingPoint, kConflict };

  static constexpr size_t kWindow = 512;
  static constexpr size_t kMaxBatch = 120;

  void Begin(FightId fight, uint32_t frame) {
    fight_ = std::move(fight);
    next_ = frame;
    frames_.fill({});
  }

  uint64_t NextFrame() const { return next_; }

  Receive Insert(const FightId& fight, uint32_t first, std::span<const FrameInputs> confirmed) {
    if (!fight_ || *fight_ != fight) return Receive::kOldFight;
    if (confirmed.empty() || confirmed.size() > kMaxBatch) return Receive::kConflict;
    const uint64_t end = uint64_t(first) + confirmed.size();
    if (end > next_ + kWindow || end > uint64_t(UINT32_MAX) + 1) return Receive::kNeedStartingPoint;
    for (size_t i = 0; i < confirmed.size(); ++i) {
      const uint64_t frame = uint64_t(first) + i;
      if (frame < next_) continue;
      const auto& slot = frames_[frame % kWindow];
      if (slot && *slot != confirmed[i]) return Receive::kConflict;
    }
    for (size_t i = 0; i < confirmed.size(); ++i) {
      const uint64_t frame = uint64_t(first) + i;
      if (frame >= next_) frames_[frame % kWindow] = confirmed[i];
    }
    return Receive::kAccepted;
  }

  std::optional<FrameInputs> Pop() {
    auto& slot = frames_[next_ % kWindow];
    if (!slot) return std::nullopt;
    ++next_;
    return std::exchange(slot, std::nullopt);
  }

 private:
  std::optional<FightId> fight_;
  uint64_t next_ = 0;
  std::array<std::optional<FrameInputs>, kWindow> frames_{};
};

}  // namespace ssf2t::netplay
