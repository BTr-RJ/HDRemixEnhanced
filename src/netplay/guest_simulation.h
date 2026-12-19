#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

#include <rex/hook.h>

#include "character/select_mode.h"
#include "diagnostics/input_latency.h"
#include "guest_memory.h"
#include "netplay/guest_netplay.h"
#include "netplay/host_state.h"
#include "netplay/input_model.h"
#include "netplay/rollback_core.h"

namespace ssf2t::netplay {

struct GuestCalls {
  PPCFunc* callback;
  PPCFunc* step;
  PPCFunc* input_repeat = nullptr;
};

inline bool PointerUsable(uint32_t address) { return address >= 0x10000; }

// Set true for the duration of a replayed (resimulated) step, so the effects-gate hook suppresses audiovisual
// side effects; false for the one step that is allowed to present. Thread-local: one guest simulation thread.
inline thread_local bool g_suppress_effects_flag = false;
inline void SetSuppressEffects(bool value) { g_suppress_effects_flag = value; }
inline bool SuppressEffects() { return g_suppress_effects_flag; }

// True while the game's step command runs a frame for the rollback core: the sim step it calls is then the original.
inline thread_local bool g_in_rollback_frame = false;
inline thread_local int g_trace_frame = -1;  // frame being simulated, for the read-only ring diagnostic
// What the last new (not replayed) frame added to the game's pace counter; -1 when none ran since it was cleared.
inline thread_local int g_new_frame_pace = -1;
inline bool InRollbackFrame() { return g_in_rollback_frame; }

inline thread_local int g_frame_pump_depth = 0;
inline bool InFramePump() { return g_frame_pump_depth > 0; }

enum class FrameKind {
  kSimStep,        // the sim step alone, as the fight loop calls it
  kRollbackFrame,  // the game's step command: the sim step and the frame tail's simulation work
};

// The fade task lives outside the guest's arena copy and globals snapshot (addresses in guest_netplay.h).
inline constexpr uint32_t kFadeTaskDelay = 4;
inline constexpr uint32_t kFadeTaskCallback = 12;
inline constexpr uint32_t kFadeGlobalsBytes = 3;  // kFadeAlpha through kFadeActive
inline constexpr uint32_t kFadeSnapshotBytes = 1 + kFadeGlobalsBytes + 2 * sizeof(uint32_t);

// The fight work object's phase and countdown halfwords (see VsCountdownTooClose).
inline constexpr uint32_t kPhaseCountdownOffset = 12;

// Guest stack below the caller's frame, for the callback's argument buffers.
class StackScratch {
 public:
  explicit StackScratch(PPCContext& ctx) : ctx_(ctx), saved_(ctx.r1.u32) { ctx.r1.u32 = (saved_ - 64) & ~15u; }
  ~StackScratch() { ctx_.r1.u32 = saved_; }
  StackScratch(const StackScratch&) = delete;
  StackScratch& operator=(const StackScratch&) = delete;
  uint32_t address() const { return ctx_.r1.u32; }

 private:
  PPCContext& ctx_;
  uint32_t saved_;
};

// Drives one guest image's fight simulation through the game's own rollback callback and step function, for the
// RollbackCore to save, load and advance. `history_` (the previous-input edges) lives in this object, so it must
// persist across calls for as long as the fight it belongs to is running: do not reconstruct it mid-fight.
template <typename G>
class GuestSimulation final : public Simulation {
 public:
  GuestSimulation(PPCContext& ctx, uint8_t* base, const GuestCalls& calls, FrameKind kind = FrameKind::kSimStep)
      : ctx_(ctx), base_(base), calls_(calls), kind_(kind),
        // The fade lives outside the guest snapshot in every rollback fight (local, synctest and online, on every
        // platform). Saving it makes a restore start the replayed step from the fade state the original step started
        // from, so the fade tick that the effects gate lets run in a replay (see netplay_hook.cpp) runs once per step.
        // Both peers of an online fight must therefore be built with this rule: it adds the fade bytes to the blob.
        save_fade_(kind == FrameKind::kRollbackFrame) {
    static_assert(G::kFadeActive - G::kFadeAlpha + 1 == kFadeGlobalsBytes);
  }

  bool Save(std::vector<uint8_t>& out) override {
    const uint32_t snapshot = LoadBE32(base_, G::kSnapshotPointer);
    if (!PointerUsable(snapshot)) return false;
    Callback(kCmdSave, 0);
    out.resize(SnapshotBytes());
    uint8_t* at = out.data();
    at = Put(at, HostAt(snapshot), kArenaSaveSize);
    at = Put(at, base_ + G::kGlobalsSnapshot, kGlobalsSaveSize);
    at = Put(at, base_ + G::kInputTable, kInputTableStateBytes);
    at = Put(at, base_ + G::kInputRing, kInputRingBytes);
    at = Put(at, base_ + G::kRngState, kRngStateBytes);
    at = Put(at, base_ + G::kSideOrder, kSideOrderBytes);
    std::memcpy(at, history_.words(), sizeof(InputWord) * kPlayers);
    uint16_t select_seed = 0;
    if constexpr (G::kSelectRngSeed != 0) select_seed = LoadBE16(base_, G::kSelectRngSeed);
    StoreBE16(out.data(), kSelectSeedOffset, select_seed);
    SaveHostState(out.data() + kSimBlobSize);
    if (save_fade_) SaveFade(out.data() + kSimBlobSize + HostStateBytes());
    if constexpr (G::kTrailHistory != 0) {
      if (SavesTrailHistory()) Put(out.data() + TrailHistoryOffset(), base_ + G::kTrailHistory, kTrailHistoryBytes);
    }
    if (SavesLoadWait()) StoreBE32(out.data() + LoadWaitOffset(), 0, load_taken_);
    if (SavesRepeatSpeed()) out[RepeatSpeedOffset()] = base_[G::kRepeatSpeed];
    if (SavesTaskSlotIndex())
      StoreBE32(out.data() + out.size() - sizeof(uint32_t), 0, LoadBE32(base_, G::kTaskSlotIndex));
    return true;
  }

  bool Load(const std::vector<uint8_t>& in) override {
    const uint32_t snapshot = LoadBE32(base_, G::kSnapshotPointer);
    if (!PointerUsable(snapshot) || in.size() != SnapshotBytes()) return false;
    const uint8_t* fade = in.data() + kSimBlobSize + HostStateBytes();
    if (save_fade_ && fade[kFadeGlobalsBytes] && !PointerUsable(LoadBE32(base_, G::kFadeTask))) return false;
    const uint8_t* at = in.data();
    at = Take(HostAt(snapshot), at, kArenaSaveSize);
    at = Take(base_ + G::kGlobalsSnapshot, at, kGlobalsSaveSize);
    at = Take(base_ + G::kInputTable, at, kInputTableStateBytes);
    at = Take(base_ + G::kInputRing, at, kInputRingBytes);
    at = Take(base_ + G::kRngState, at, kRngStateBytes);
    at = Take(base_ + G::kSideOrder, at, kSideOrderBytes);
    InputWord previous[kPlayers];
    std::memcpy(previous, at, sizeof(previous));
    history_.set_previous(previous);
    LoadHostState(in.data() + kSimBlobSize);
    Callback(kCmdLoad, 0);
    if constexpr (G::kSelectRngSeed != 0) {
      Take(base_ + G::kSelectRngSeed, in.data() + kSelectSeedOffset, sizeof(uint16_t));
    }
    if (save_fade_) LoadFade(fade);
    // Without this a replay shifts the history again, and the trail objects it feeds diverge from the peer.
    if constexpr (G::kTrailHistory != 0) {
      if (SavesTrailHistory()) Take(base_ + G::kTrailHistory, in.data() + TrailHistoryOffset(), kTrailHistoryBytes);
    }
    if (SavesLoadWait()) RestoreLoadWait(LoadBE32(in.data() + LoadWaitOffset(), 0));
    if (SavesRepeatSpeed()) base_[G::kRepeatSpeed] = in[RepeatSpeedOffset()];
    if (SavesTaskSlotIndex())
      StoreBE32(base_, G::kTaskSlotIndex, LoadBE32(in.data() + in.size() - sizeof(uint32_t), 0));
    return true;
  }

  bool Advance(const InputWord (&inputs)[kPlayers], bool replay) override {
    for (uint32_t player = 0; player < kPlayers; ++player) {
      SetInput(player, inputs[player], history_.previous(player));
    }
    if (!replay) ssf2t::latency::Record("net_input_applied", g_trace_frame, inputs[0], inputs[1]);
    if (calls_.input_repeat) {
      PPCContext repeat = ctx_;
      calls_.input_repeat(repeat, base_);
    }
    const bool ready = SavesLoadWait() && base_[G::kLoadReady];
    const uint32_t pace = LoadBE32(base_, G::kPaceCounter);
    Step(replay);
    if (replay) {
      StoreBE32(base_, G::kPaceCounter, pace);  // a frame simulated again is not more game time
    } else {
      const uint32_t ran = LoadBE32(base_, G::kPaceCounter) - pace;
      g_new_frame_pace = ran <= 4 ? int(ran) : 1;  // one or two game frames
    }
    // Count the step that took the byte. Starting a new load clears it too, but leaves its thread running.
    if (ready && !base_[G::kLoadReady] && !base_[G::kLoadRunning]) ++load_taken_;
    history_.Record(inputs);
    return true;
  }

  // A step that can take the VS countdown to 0 ends it only if the asset-load thread has set kLoadReady, and
  // otherwise holds it at 1. Each machine loads at its own speed, so no such step may run, new or replayed, while the
  // thread still works. A rollback runs again at most `rollback_frames` steps, and with the corrected inputs each may
  // take kMaxFramesPerStep from the countdown even where the predicted ones took less: hold new frames that far from 0.
  bool NextFrameWaits(uint32_t rollback_frames) const override {
    if (!SavesLoadWait() || !base_[G::kLoadRunning]) return false;
    const uint32_t work = LoadBE32(base_, G::kFightWork);
    if (!PointerUsable(work)) return false;
    return VsCountdownTooClose(LoadBE32(HostAt(work), kPhaseCountdownOffset), rollback_frames);
  }

  uint32_t Checksum() override {
    StackScratch scratch(ctx_);
    Callback(kCmdChecksum, scratch.address());
    return LoadBE32(base_, scratch.address());
  }

  void Step(bool replay) {
    const uint64_t lr = ctx_.lr;
    SetSuppressEffects(replay);
    if (kind_ == FrameKind::kRollbackFrame) {
      g_in_rollback_frame = true;
      Callback(kCmdStep, 0);
      g_in_rollback_frame = false;
    } else {
      calls_.step(ctx_, base_);
    }
    SetSuppressEffects(false);
    ctx_.lr = lr;
  }

  // Otherwise each peer's decoded input still holds what it decoded last, before this fight or in the previous one.
  void NeutralInputs() {
    for (uint32_t player = 0; player < kPlayers; ++player) {
      SetInput(player, 0, 0);
      if (calls_.input_repeat) StoreBE32(base_, G::kInputTable + player * kInputEntryStride + 28, 0);
    }
  }

  // Online Character Select starts a new fight. The native snapshot still holds the previous fight's trails.
  // Clear the history once before agreeing on frame zero. Rollback within this fight still restores it.
  void ClearPreviousFightTrails() {
    if constexpr (G::kTrailHistory != 0) std::memset(base_ + G::kTrailHistory, 0, kTrailHistoryBytes);
  }

  void SetPrevious(const InputWord (&previous)[kPlayers]) { history_.set_previous(previous); }

  InputWord TableWord(uint32_t player, uint32_t field) const {
    return InputWord(LoadBE32(base_, G::kInputTable + player * kInputEntryStride + field) & 0xFFFF);
  }

  std::vector<uint8_t> DiagWindow() const {
    return std::vector<uint8_t>(base_ + kDiagWindowLow, base_ + kDiagWindowHigh);
  }

 private:
  bool SavesTaskSlotIndex() const {
    return kind_ == FrameKind::kRollbackFrame;
  }

  // The guest saves the current object pointer but leaves the next task slot index outside its snapshot.
  uint32_t SnapshotBytes() const {
    return kSimBlobSize + HostStateBytes() + (save_fade_ ? kFadeSnapshotBytes : 0) +
           (SavesTrailHistory() ? kTrailHistoryBytes : 0) + (SavesLoadWait() ? sizeof(uint32_t) : 0) + (SavesRepeatSpeed() ? 1 : 0) +
           (SavesTaskSlotIndex() ? sizeof(uint32_t) : 0);
  }

  bool SavesRepeatSpeed() const { return kind_ == FrameKind::kRollbackFrame && G::kRepeatSpeed != 0; }
  uint32_t RepeatSpeedOffset() const { return LoadWaitOffset() + (SavesLoadWait() ? sizeof(uint32_t) : 0); }

  // The load-ready byte itself cannot be saved: a thread sets it when this machine finishes loading. What a
  // rollback must undo is the sim taking it, so the blob carries how many times that has happened.
  bool SavesLoadWait() const { return kind_ == FrameKind::kRollbackFrame && G::kLoadReady != 0; }
  bool SavesTrailHistory() const { return kind_ == FrameKind::kRollbackFrame && G::kTrailHistory != 0; }
  uint32_t TrailHistoryOffset() const {
    return kSimBlobSize + HostStateBytes() + (save_fade_ ? kFadeSnapshotBytes : 0);
  }
  uint32_t LoadWaitOffset() const { return TrailHistoryOffset() + (SavesTrailHistory() ? kTrailHistoryBytes : 0); }

  // A restore from after the countdown's end to before it hands the byte back: the thread that set it has
  // already exited, and without it the countdown would hold at 1 for good.
  void RestoreLoadWait(uint32_t taken) {
    if constexpr (G::kLoadReady != 0) {
      if (load_taken_ > taken && !base_[G::kLoadRunning]) base_[G::kLoadReady] = 1;
    }
    load_taken_ = taken;
  }

  void SaveFade(uint8_t* at) const {
    *at++ = base_[G::kFadeCadence];
    at = Put(at, base_ + G::kFadeAlpha, kFadeGlobalsBytes);
    const uint32_t task = LoadBE32(base_, G::kFadeTask);
    const bool active = base_[G::kFadeActive] && PointerUsable(task);
    StoreBE32(at, 0, active ? LoadBE32(HostAt(task), kFadeTaskDelay) : 0);
    StoreBE32(at, 4, active ? LoadBE32(HostAt(task), kFadeTaskCallback) : 0);
  }

  void LoadFade(const uint8_t* at) {
    base_[G::kFadeCadence] = *at++;
    at = Take(base_ + G::kFadeAlpha, at, kFadeGlobalsBytes);
    // The guest owns the task slot allocation. Restore the fade's dispatch state into its current slot.
    const uint32_t task = LoadBE32(base_, G::kFadeTask);
    if (base_[G::kFadeActive] && PointerUsable(task)) {
      StoreBE32(HostAt(task), kFadeTaskDelay, LoadBE32(at, 0));
      StoreBE32(HostAt(task), kFadeTaskCallback, LoadBE32(at, 4));
    }
  }

  static uint8_t* Put(uint8_t* out, const uint8_t* from, uint32_t size) {
    std::memcpy(out, from, size);
    return out + size;
  }
  static const uint8_t* Take(uint8_t* to, const uint8_t* from, uint32_t size) {
    std::memcpy(to, from, size);
    return from + size;
  }
  uint8_t* HostAt(uint32_t address) const { return base_ + address + ssf2t::GuestHostOffset(address); }

  void Callback(uint32_t command, uint32_t buffer) {
    const uint64_t lr = ctx_.lr;
    ctx_.r3.u64 = command;
    ctx_.r4.u64 = buffer;
    calls_.callback(ctx_, base_);
    ctx_.lr = lr;
  }

  void SetInput(uint32_t player, InputWord current, InputWord previous) {
    StackScratch scratch(ctx_);
    StoreBE32(base_, scratch.address(), player);
    StoreBE32(base_, scratch.address() + 4, current);
    StoreBE32(base_, scratch.address() + 8, previous);
    Callback(kCmdSetInput, scratch.address());
  }

  PPCContext& ctx_;
  uint8_t* base_;
  GuestCalls calls_;
  FrameKind kind_;
  bool save_fade_;
  InputHistory history_;
  uint32_t load_taken_ = 0;
};

}  // namespace ssf2t::netplay
