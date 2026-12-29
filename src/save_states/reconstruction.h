#pragma once

#include "save_states/archive.h"
#include "save_states/input_journal.h"
#include <utility>

namespace ssf2t::save_states {

// Guest-thread state machine. Storage and UI do not apply guest memory.
// The caller supplies authoritative online state and owns an exclusive session
// reservation across a frame; do not hold a service mutex through guest calls.
// Context checks alone do not arbitrate a concurrent join.
class Reconstruction {
 public:
  enum class State { kReady, kRunning, kComplete, kReleased, kCancelled, kFailed };
  explicit Reconstruction(Archive archive) : archive_(std::move(archive)), reader_(archive_.input_journal) {}
  Reconstruction(const Reconstruction&) = delete;
  Reconstruction& operator=(const Reconstruction&) = delete;
  Reconstruction(Reconstruction&&) = delete;
  Reconstruction& operator=(Reconstruction&&) = delete;

  bool Start(const Metadata& current, const Context& context) {
    if (state_ != State::kReady || !Allowed(context) || !Compatible(archive_.metadata, current) ||
        !archive_.metadata.frames || archive_.metadata.frames > kMaxFrames || archive_.checkpoints.empty() ||
        archive_.checkpoints.back().frame != archive_.metadata.frames ||
        archive_.checkpoints.back().state != archive_.metadata.final_state) return Fail();
    state_ = State::kRunning;
    return true;
  }
  bool BeginFrame(const Context& context, FrameInput& out) {
    if (state_ != State::kRunning || pending_ || !Allowed(context) || frame_ >= archive_.metadata.frames)
      return Fail();
    FrameInput next{};
    if (!reader_.Next(next)) return Fail();
    ++frame_; pending_ = true; verified_ = false; out = next;
    start_owner_ = int32_t(next[kStartOwnerField]) - 1;
    return true;
  }
  // Native menu dispatch also queries Start after the simulation step has
  // ended. Keep the accepted frame's semantic edge until the next BeginFrame;
  // cancellation/failure or releasing the completed journal restores live input.
  std::optional<int32_t> StartOwner() const {
    if ((state_ != State::kRunning && state_ != State::kComplete) || !frame_) return {};
    return start_owner_;
  }
  bool NeedsVerification() const {
    return pending_ && (frame_ == 1 || (checkpoint_ < archive_.checkpoints.size() &&
                                      archive_.checkpoints[checkpoint_].frame == frame_));
  }
  bool Verify(const Digest& current) {
    if (state_ != State::kRunning || !pending_ || verified_ || !NeedsVerification()) return Fail();
    if (frame_ == 1 && current != archive_.metadata.initial_state) return Fail();
    if (checkpoint_ < archive_.checkpoints.size() && archive_.checkpoints[checkpoint_].frame == frame_) {
      if (archive_.checkpoints[checkpoint_].state != current) return Fail();
      ++checkpoint_;
    }
    verified_ = true;
    return true;
  }
  std::optional<uint32_t> NextBarrier() const {
    return barrier_ < archive_.asset_barriers.size() ? std::optional(archive_.asset_barriers[barrier_]) : std::nullopt;
  }
  bool AcceptBarrier() {
    if (state_ != State::kRunning || !pending_ || NextBarrier() != frame_) return Fail();
    ++barrier_;
    return true;
  }
  bool EndFrame(const Context& context) {
    if (state_ != State::kRunning || !pending_ || !Allowed(context) ||
        ((frame_ == 1 || (checkpoint_ < archive_.checkpoints.size() && archive_.checkpoints[checkpoint_].frame <= frame_)) && !verified_) ||
        (NextBarrier() && *NextBarrier() <= frame_)) return Fail();
    pending_ = false;
    if (frame_ == archive_.metadata.frames) {
      if (!reader_.done() || checkpoint_ != archive_.checkpoints.size() || barrier_ != archive_.asset_barriers.size()) return Fail();
      state_ = State::kComplete;
    }
    return true;
  }
  void Cancel() { if (state_ == State::kReady || state_ == State::kRunning || state_ == State::kComplete) state_ = State::kCancelled; }
  State state() const { return state_; }
  uint32_t frame() const { return frame_; }
  const Metadata& metadata() const { return archive_.metadata; }
  const std::array<uint32_t, 33>& random_state() const { return archive_.random_state; }
  std::optional<Archive> ReleaseCompleted() {
    if (state_ != State::kComplete) return {};
    state_ = State::kReleased;
    return std::move(archive_);
  }
 private:
  bool Fail() { if (state_ != State::kCancelled) state_ = State::kFailed; return false; }
  Archive archive_;
  InputReader reader_;
  State state_ = State::kReady;
  uint32_t frame_ = 0;
  int32_t start_owner_ = -1;
  size_t checkpoint_ = 0, barrier_ = 0;
  bool pending_ = false, verified_ = false;
};

// Buffers are reserved at campaign initialization. No growth while recording.
// Creating the immutable archive is explicit work requested by Save, and its
// serialization/atomic file replacement belongs on the storage worker.
class Recorder {
 public:
  explicit Recorder(size_t bytes = 14 * 1024 * 1024) : inputs_(bytes) {
    barriers_.reserve(1024); checkpoints_.reserve(kMaxFrames / 60 + 2);
  }
  void Begin(Metadata identity, const std::array<uint32_t, 33>& random) {
    identity_ = std::move(identity); random_ = random;
    inputs_.Reset(); barriers_.clear(); checkpoints_.clear(); fault_ = initial_ = false; begun_ = true;
  }
  // Called only after verified reconstruction, before resuming live input.
  // Keep the verified prefix so another Save/Load can span multiple restores.
  bool Resume(const Archive& archive, const Metadata& current, const Context& context) {
    if (!Allowed(context) || !Compatible(archive.metadata, current) ||
        !archive.metadata.frames || archive.metadata.frames >= kMaxFrames || archive.checkpoints.empty() ||
        archive.checkpoints.size() > checkpoints_.capacity() || archive.asset_barriers.size() > barriers_.capacity() ||
        archive.checkpoints.back().frame != archive.metadata.frames ||
        archive.checkpoints.back().state != archive.metadata.final_state) return false;
    uint32_t previous = 0;
    for (const auto& checkpoint : archive.checkpoints) {
      if (checkpoint.frame <= previous || checkpoint.frame > archive.metadata.frames) return false;
      previous = checkpoint.frame;
    }
    previous = 0;
    for (const auto frame : archive.asset_barriers) {
      if (frame <= previous || frame > archive.metadata.frames) return false;
      previous = frame;
    }
    if (!inputs_.Resume(archive.input_journal, archive.metadata.frames)) return false;
    identity_ = archive.metadata; random_ = archive.random_state;
    barriers_.assign(archive.asset_barriers.begin(), archive.asset_barriers.end());
    checkpoints_.assign(archive.checkpoints.begin(), archive.checkpoints.end());
    fault_ = false; initial_ = begun_ = true;
    return true;
  }
  bool Input(const FrameInput& input, const Context& context) {
    if (!begun_ || fault_ || !Allowed(context) || inputs_.frames() == kMaxFrames || !inputs_.Append(input)) return Fail();
    return true;
  }
  bool AcceptedBarrier() {
    if (fault_ || !inputs_.frames() || barriers_.size() == barriers_.capacity() ||
        (!barriers_.empty() && barriers_.back() >= inputs_.frames())) return Fail();
    barriers_.push_back(inputs_.frames());
    return true;
  }
  bool Check(const Digest& digest) {
    if (fault_ || !inputs_.frames() || checkpoints_.size() == checkpoints_.capacity()) return Fail();
    if (!initial_) {
      if (inputs_.frames() != 1) return Fail();
      identity_.initial_state = digest; initial_ = true;
    }
    if (!checkpoints_.empty() && checkpoints_.back().frame == inputs_.frames())
      return checkpoints_.back().state == digest || Fail();
    checkpoints_.push_back({inputs_.frames(), digest});
    return true;
  }
  std::optional<Archive> Capture(Metadata current, const Digest& digest, const Context& context) const {
    if (fault_ || !initial_ || !Allowed(context) || !Compatible(identity_, current) || !inputs_.frames()) return {};
    if (!checkpoints_.empty() && checkpoints_.back().frame == inputs_.frames() && checkpoints_.back().state != digest) return {};
    Archive out;
    current.frames = inputs_.frames(); current.initial_state = identity_.initial_state; current.final_state = digest;
    out.metadata = std::move(current); out.random_state = random_;
    out.input_journal.assign(inputs_.bytes().begin(), inputs_.bytes().end());
    out.asset_barriers = barriers_; out.checkpoints = checkpoints_;
    if (out.checkpoints.empty() || out.checkpoints.back().frame != inputs_.frames()) out.checkpoints.push_back({inputs_.frames(), digest});
    return out;
  }
  uint32_t frames() const { return inputs_.frames(); }
  bool faulted() const { return fault_; }
 private:
  bool Fail() { fault_ = true; return false; }
  InputWriter inputs_;
  Metadata identity_;
  std::array<uint32_t, 33> random_{};
  std::vector<uint32_t> barriers_;
  std::vector<Checkpoint> checkpoints_;
  bool fault_ = false, initial_ = false, begun_ = false;
};
}  // namespace ssf2t::save_states
