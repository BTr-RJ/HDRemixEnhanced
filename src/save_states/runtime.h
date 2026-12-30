#pragma once

#include "save_states/archive.h"
#include "save_states/storage_worker.h"
#include <filesystem>
#include <functional>
#include <string>

namespace ssf2t::save_states {

enum class Request : uint8_t { kList, kSave, kLoad, kCancel };
enum class Phase : uint8_t { kUnavailable, kIdle, kRecording, kSaving, kReading, kReturning, kNavigating, kRestoring, kCancelling };
struct View {
  Phase phase = Phase::kUnavailable;
  bool offline = false, can_save = false, can_load = false;
  uint32_t frame = 0, total = 0;
  std::string message;
  std::array<StorageWorker::Slot, kSlotCount> slots;
};

// Configure before the guest starts. Shutdown drains accepted writes; guest
// callbacks stop accepting work before the worker is joined.
void Configure(const std::filesystem::path& user_data, const std::filesystem::path& game_data);
void Shutdown();
bool Submit(Request request, uint32_t slot = 0);
View ReadView();
void ReadView(View& destination);

// Guest thread only. UI and storage workers never apply guest memory.
void Pump(uint8_t* base);
void EnterCampaign(uint8_t* base);
void PrepareMatch(uint8_t* base, const std::function<bool(const Archive&)>& initialize);
bool ReadInitializationPad(const uint8_t* base, int32_t user, uint8_t* state);
void MenuInitialization(uint8_t* base, bool prepare, const std::function<bool()>& task);
bool WantsFrames();
struct FrameAccess {
  uint8_t* base = nullptr;
  void* opaque = nullptr;
  bool (*hash)(void*, Digest&) = nullptr;
  bool (*start_owner)(void*, uint32_t&) = nullptr;
  bool (*capture)(void*, std::vector<uint8_t>&) = nullptr;
  bool (*restore)(void*, const Archive&) = nullptr;
};
enum class FrameAction { kLive, kReplay, kHold };
FrameAction BeforeFrame(const FrameAccess& frame);
void AfterLiveFrame(uint8_t* base);
void AfterReplayFrame(uint8_t* base);
std::optional<uint32_t> BarrierTarget();
bool Replaying();
std::optional<int32_t> ReplayStartOwner();
uint32_t CurrentFrame();
void AcceptedBarrier();

}  // namespace ssf2t::save_states
