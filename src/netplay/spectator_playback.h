#pragma once

#include <deque>

#include "netplay/determinism.h"
#include "netplay/rollback_core.h"
#include "netplay/spectator_stream.h"
#include "online/eos_menu_link.h"

namespace ssf2t::netplay {

class SpectatorPlayback {
 public:
  using FightId = SpectatorInputBuffer::FightId;
  enum class Tick { kWaiting, kAdvanced, kMismatch };
  enum class Failure { kNone, kSequence, kChecksumChain, kSave, kChecksum, kAdvance };
  explicit SpectatorPlayback(FightId fight) : fight_(std::move(fight)) {}

  // This runs only on the viewer. The output mailbox and this queue each have
  // a separate limit. A paused renderer stops draining without losing frames.
  void Poll(const online::EosMenuMailbox& mailbox, unsigned& received) {
    if (failed_) return;
    std::string wire;
    for (size_t n = 0; n < 8 && queue_.size() < SpectatorStream::kWindow &&
                       mailbox.TakeBytes("spectator-receive", wire, received, 61 + SpectatorStream::kMaxPacket); ++n) {
      const auto room_bytes = fight_.lobby.size();
      if (!wire.starts_with(fight_.lobby) || wire.size() <= room_bytes || wire[room_bytes]) continue;
      const auto packet = SpectatorStream::Decode(std::string_view(wire).substr(room_bytes + 1));
      if (!packet || packet->fight != fight_.number || !packet->block || packet->first < next_block_) continue;
      if (packet->first != next_block_ || (!queue_.empty() && queue_.back().end_checksum != packet->block->start_checksum)) {
        failure_ = packet->first != next_block_ ? Failure::kSequence : Failure::kChecksumChain;
        failed_ = true;
        return;
      }
      queue_.push_back(*packet->block);
      next_block_ += SpectatorStream::kInterval;
    }
  }

  const SpectatorBlock* InitialBlock() const {
    return !failed_ && !frame_ && !queue_.empty() ? &queue_.front() : nullptr;
  }

  Tick Advance(Simulation& sim) {
    if (failed_) return Tick::kMismatch;
    if (queue_.empty()) return Tick::kWaiting;
    // A viewer never rolls back, but the next step can still consume the
    // last two VS ticks. Wait for the local loader before consuming its
    // confirmed input, including in the middle of a catch-up batch.
    constexpr uint32_t kNextStep = 1;
    // Render the last frame of a bounded batch. Normal observation advances
    // once per tick; lag can consume at most four confirmed frames per tick.
    const uint32_t available = next_block_ - frame_;
    const uint32_t budget = available > 2 * SpectatorStream::kInterval ? 4 : 1;
    for (uint32_t i = 0; i < budget && !queue_.empty(); ++i) {
      if (sim.NextFrameWaits(kNextStep)) return i ? Tick::kAdvanced : Tick::kWaiting;
      const auto& block = queue_.front();
      const uint32_t position = frame_ - block.first;
      if (position == 0 && !Check(sim, block.start_checksum)) return Fail();
      const auto pair = block.inputs[position];
      const InputWord inputs[kPlayers] = {pair[0], pair[1]};
      if (!sim.Advance(inputs, i + 1 != budget)) { failure_ = Failure::kAdvance; return Fail(); }
      ++frame_;
      if (position + 1 == SpectatorStream::kInterval) {
        if (!Check(sim, block.end_checksum)) return Fail();
        queue_.pop_front();
      }
    }
    return Tick::kAdvanced;
  }

  uint32_t Frame() const { return frame_; }
  Failure FailureKind() const { return failure_; }
  uint32_t ExpectedChecksum() const { return expected_; }
  uint32_t ActualChecksum() const { return actual_; }
  const std::vector<uint8_t>& FailureState() const { return state_; }

 private:
  bool Check(Simulation& sim, uint32_t expected) {
    if (!sim.Save(state_)) { failure_ = Failure::kSave; return false; }
    const auto hash = Fnv1a64(state_.data(), state_.size());
    const auto actual = uint32_t(hash ^ (hash >> 32));
    if (actual == expected) return true;
    failure_ = Failure::kChecksum;
    expected_ = expected;
    actual_ = actual;
    return false;
  }

  Tick Fail() {
    failed_ = true;
    return Tick::kMismatch;
  }

  FightId fight_;
  std::deque<SpectatorBlock> queue_;
  std::vector<uint8_t> state_;
  uint32_t frame_ = 0, next_block_ = 0;
  bool failed_ = false;
  Failure failure_ = Failure::kNone;
  uint32_t expected_ = 0, actual_ = 0;
};

}  // namespace ssf2t::netplay
