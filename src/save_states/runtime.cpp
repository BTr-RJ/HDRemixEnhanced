#include "save_states/runtime.h"
#include "save_states/guest_input.h"
#include "save_states/menu_flow.h"
#include "save_states/native_entry.h"
#include "save_states/reconstruction.h"
#include "save_states/replay_reservation.h"
#include "character/cpu_fight_palette.h"
#include "character/fighter_identity.h"
#include "netplay/guest_netplay.h"
#include "online_runtime.h"
#include "infinite_time.h"
#include "updater/sha256.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <atomic>
#include <chrono>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>

namespace ssf2t::save_states {
namespace {
using G = netplay::TitleUpdate023Netplay;
std::atomic<bool> enabled{false};
std::atomic<uint32_t> callbacks{0};
class GuestUse {
 public:
  GuestUse() {
    callbacks.fetch_add(1, std::memory_order_acq_rel);
    active_ = enabled.load(std::memory_order_acquire);
  }
  ~GuestUse() { if (callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1) callbacks.notify_all(); }
  explicit operator bool() const { return active_; }
 private:
  bool active_ = false;
};
std::atomic<uint32_t> mailbox{0};
std::mutex view_mutex;
View view;
std::unique_ptr<StorageWorker> storage;
std::unique_ptr<Recorder> recorder;
std::unique_ptr<Reconstruction> replay;
std::unique_ptr<ReplayReservation> reservation;
Metadata identity;
std::optional<Archive> pending;
std::optional<uint32_t> save_slot;
struct Capture { Metadata metadata; Digest digest; };
std::optional<Capture> capture;
Phase phase = Phase::kUnavailable;
bool main_menu = false, recording = false;
bool record_begin = false;
bool entry_valid = false;
bool list_requested = false;
uint32_t replay_total = 0;
uint64_t timer_revision = 0;
std::chrono::steady_clock::time_point navigation_deadline;

Digest Hash(std::string_view value) {
  trg::update::Sha256 hash; hash.Update(reinterpret_cast<const uint8_t*>(value.data()), value.size()); return hash.Final();
}
Digest Configuration() {
  std::string options;
  for (const auto* key : {"ssf2t_enable_akuma", "ssf2t_akuma_bug_fixes", "ssf2t_enable_evil_ryu",
       "ssf2t_enable_violent_ken", "ssf2t_fight_area", "ssf2t_aspect_ratio",
       "ssf2t_classic_arcade_colour", "ssf2t_cpu_palette"})
    options += std::string(key) + "=" + rex::cvar::GetFlagByName(key) + "\n";
  options += InfiniteTimeEnabled() ? "timer=off" : "timer=on";
  return Hash(options);
}
Context CurrentContext(const uint8_t* base) {
  return {.known_offline = base && !base[G::kNetActive] &&
      (main_menu || base[G::kGameMode] <= 2)};
}
bool Safe(const uint8_t* base) {
  const auto context = CurrentContext(base);
  if (!Allowed(context)) return false;
  if (reservation) return reservation->Valid(context);
  // Atomically arbitrate against a room/search/join/queue/transport operation.
  // A read of the UI's cached room state is insufficient.
  const auto token = Online().TryBeginOfflineOperation();
  if (!token) return false;
  Online().EndOfflineOperation(token);
  return true;
}
void Publish(std::string message = {}) {
  std::lock_guard lock(view_mutex);
  view.phase = phase;
  if (!message.empty()) {
    if (message != view.message) REXLOG_INFO("Save States: {}", message);
    view.message = std::move(message);
  }
  view.frame = replay ? replay->frame() : recorder ? recorder->frames() : 0;
  view.total = replay_total;
  view.can_save = view.offline && recording && !record_begin && !save_slot && phase == Phase::kRecording;
  view.can_load = view.offline && (main_menu || recording) &&
      (phase == Phase::kIdle || phase == Phase::kRecording);
}
void Cancel(std::string message) {
  if (replay) replay->Cancel();
  recording = false; save_slot.reset(); capture.reset();
  if (reservation) {
    phase = Phase::kCancelling;
    navigation_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  } else phase = Phase::kIdle;
  Publish(std::move(message));
}
Metadata Describe(const uint8_t* base) {
  auto out = identity;
  const auto work = LoadBE32(base, G::kFightWork), block = LoadBE32(base, G::kFighterBlockPointer);
  out.style = base[0x83A387E5];
  out.difficulty = *GuestHost(base, work + 901);
  out.stage = uint8_t(LoadBE16(GuestHost(base, work + 1152), 0));
  out.campaign = uint8_t(LoadBE16(GuestHost(base, work + character::kGameLadderOffset), 0));
  for (unsigned side = 0; side < 2; ++side) {
    const auto fighter = block + netplay::kFighterOffsets[side];
    out.character[side] = uint8_t(netplay::FighterCharacter(netplay::GuestMemory{base}, fighter));
    const auto requested = character::RequestedIdentity(int(side));
    if (out.character[side] == 0 && requested == character::FighterIdentity::kEvilRyu) out.character[side] = 17;
    if (out.character[side] == 4 && requested == character::FighterIdentity::kViolentKen) out.character[side] = 18;
    out.colour[side] = *GuestHost(base, fighter + 0x3b1);
  }
  if (character::offline_palette.displayed) out.colour = *character::offline_palette.displayed;
  out.utc_seconds = uint64_t(std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count());
  return out;
}
bool Menu(MenuQuery query, const uint8_t* base) {
  GuestUse use; if (!use) return false;
  if (query == MenuQuery::kEnterArcade) {
    // This query also runs on the single-player submenu, where returning to
    // the native menu is already complete and no fight state remains active.
    if (phase == Phase::kCancelling) {
      pending.reset(); replay.reset(); reservation.reset(); main_menu = true;
      phase = Phase::kIdle; Publish(); return false;
    }
    main_menu = true;
    if (phase == Phase::kReturning && pending && Safe(base)) phase = Phase::kNavigating;
    if (recording) {
      recording = false;
      if (phase == Phase::kRecording) phase = Phase::kIdle;
    }
  }
  if (query == MenuQuery::kReturnToMenu)
    return phase == Phase::kReturning || phase == Phase::kCancelling;
  if (phase != Phase::kNavigating || !pending || !Safe(base)) return false;
  switch (query) {
    case MenuQuery::kEnterArcade: return true;
    case MenuQuery::kRemix: return pending->metadata.style == 1;
    case MenuQuery::kClassic: return pending->metadata.style == 0;
    case MenuQuery::kEasy: return pending->metadata.difficulty == 0;
    case MenuQuery::kNormal: return pending->metadata.difficulty == 1;
    case MenuQuery::kHard: return pending->metadata.difficulty == 2;
    case MenuQuery::kExpert: return pending->metadata.difficulty == 3;
    default: return false;
  }
}
}

void Configure(const std::filesystem::path& root, const std::filesystem::path& game) {
  if (enabled.load()) return;
  main_menu = recording = record_begin = list_requested = false; replay_total = 0; mailbox.store(0);
  ClearNativeEntry(); entry_valid = false;
  { std::lock_guard lock(view_mutex); view = {}; }
  std::string error;
  const auto executable = trg::update::Sha256FileHex(game / "default.xex", error);
  if (!error.empty()) { Publish("Cannot verify game files for Save States."); return; }
  const auto update = trg::update::Sha256FileHex(game / "default.xexp", error);
  if (!error.empty()) { Publish("TU023 is required for Save States."); return; }
#if defined(__aarch64__) || defined(_M_ARM64)
  identity.architecture = Architecture::kArm64;
#endif
  identity.mode = Mode::kArcade;
  identity.implementation = Hash("HDRemixEnhanced-0.70.0-Arcade-journal-3-native-start");
  identity.game = Hash(executable + ":" + update);
  identity.configuration = Configuration();
  timer_revision = InfiniteTimeRevision();
  storage = std::make_unique<StorageWorker>(root);
  recorder = std::make_unique<Recorder>();
  phase = Phase::kIdle;
  g_menu_query_handler.store(Menu, std::memory_order_release);
  enabled.store(true, std::memory_order_release);
  Publish("Save States are available in Arcade.");
}
void Shutdown() {
  enabled.store(false, std::memory_order_release);
  g_menu_query_handler.store(nullptr, std::memory_order_release);
  mailbox.store(0);
  for (auto active = callbacks.load(std::memory_order_acquire); active;
       active = callbacks.load(std::memory_order_acquire)) callbacks.wait(active, std::memory_order_acquire);
  if (storage) storage->Stop();
  reservation.reset(); replay.reset(); pending.reset(); save_slot.reset(); capture.reset();
  storage.reset(); recorder.reset(); recording = false; phase = Phase::kUnavailable;
  ClearNativeEntry();
  { std::lock_guard lock(view_mutex); view.offline = false; }
  Publish();
}
bool Submit(Request request, uint32_t slot) {
  if (!enabled.load(std::memory_order_acquire) || slot >= kSlotCount) return false;
  uint32_t empty = 0;
  return mailbox.compare_exchange_strong(empty, 1 + uint32_t(request) * kSlotCount + slot, std::memory_order_acq_rel);
}
View ReadView() { std::lock_guard lock(view_mutex); return view; }
void ReadView(View& destination) { std::lock_guard lock(view_mutex); destination = view; }

void Pump(uint8_t* base) {
  GuestUse use; if (!use) return;
  const bool safe = Safe(base);
  { std::lock_guard lock(view_mutex); view.offline = safe; }
  if (!safe && reservation && phase != Phase::kCancelling) Cancel("Loading cancelled because an online session became active.");
  if (!safe && recording) { recording = false; phase = Phase::kIdle; save_slot.reset(); }
  if (auto result = storage->Take()) {
    if (result->operation == StorageWorker::Operation::kList) {
      std::lock_guard lock(view_mutex); view.slots = std::move(result->slots);
    } else if (result->operation == StorageWorker::Operation::kSave) {
      phase = recording ? Phase::kRecording : Phase::kIdle;
      Publish(result->success ? "State saved." : result->error);
    } else if (!result->success || !result->archive) {
      reservation.reset(); phase = recording ? Phase::kRecording : Phase::kIdle;
      Publish(result->error);
    } else if (!safe || !Compatible(result->archive->metadata, identity) || result->archive->metadata.difficulty > 3) {
      reservation.reset(); phase = recording ? Phase::kRecording : Phase::kIdle;
      Publish("This state is incompatible with the current game, architecture or gameplay settings.");
    } else {
      reservation = std::make_unique<ReplayReservation>(Online(), CurrentContext(base));
      if (!*reservation) {
        reservation.reset(); phase = recording ? Phase::kRecording : Phase::kIdle;
        Publish("Save States are disabled during online sessions."); return;
      }
      pending = std::move(result->archive); recording = false;
      timer_revision = InfiniteTimeRevision();
      replay_total = pending->metadata.frames;
      phase = Phase::kReturning;
      navigation_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
      Publish("Preparing Arcade...");
    }
  }
  if ((phase == Phase::kReturning || phase == Phase::kNavigating) &&
      std::chrono::steady_clock::now() > navigation_deadline) Cancel("The game did not reach Arcade in time.");
  const auto command = mailbox.exchange(0, std::memory_order_acq_rel);
  if (command) {
    const auto request = Request((command - 1) / kSlotCount);
    const auto slot = (command - 1) % kSlotCount;
    if (request == Request::kCancel && reservation) Cancel("Loading cancelled.");
    else if (!safe) Publish("Save States are disabled during online sessions.");
    else if (request == Request::kList) list_requested = true;
    else if (storage->Busy() || reservation || save_slot) Publish("A save-state operation is already in progress.");
    else if (request == Request::kSave && recording && phase == Phase::kRecording) save_slot = slot;
    else if (request == Request::kLoad && !main_menu && !recording)
      Publish("Reach the main menu before loading a state.");
    else if (request == Request::kLoad && (phase == Phase::kIdle || phase == Phase::kRecording)) {
      identity.configuration = Configuration();
      if (!storage->Load(slot, CurrentContext(base))) Publish("Could not start loading.");
      else { phase = Phase::kReading; Publish("Reading state..."); }
    } else if (request != Request::kCancel) Publish("Start an Arcade campaign before saving.");
  }
  // Opening the slots during restoration must preserve its progress message.
  // Refresh the catalog once the operation releases the storage/session lease.
  if (!safe) list_requested = false;
  if (list_requested && !storage->Busy() && !reservation && !save_slot)
    if (storage->List(CurrentContext(base))) list_requested = false;
  Publish();
}

void MenuInitialization(uint8_t* base, bool prepare, const std::function<bool()>& task) {
  GuestUse use; if (!use || !main_menu || !Safe(base) || (prepare && base[G::kGameMode] != 0)) return;
  const bool success = task();
  if (prepare) entry_valid = success;
}
void EnterCampaign(uint8_t* base) {
  GuestUse use; if (!use) return;
  // Native Continue can revisit selection within the same campaign. Preserve
  // its entire journal and campaign progress; only menu entry starts a new one.
  if (!main_menu && phase != Phase::kNavigating) return;
  main_menu = false; recording = false; save_slot.reset(); capture.reset();
  if (base[G::kGameMode] != 0 || !Safe(base)) { if (reservation) Cancel("Arcade initialization was interrupted."); return; }
  if (!entry_valid) { Cancel("Could not initialize a repeatable Arcade campaign."); return; }
  if (phase == Phase::kNavigating && pending) {
    replay = std::make_unique<Reconstruction>(std::move(*pending)); pending.reset();
    if (!replay->Start(identity, CurrentContext(base))) { Cancel("This state cannot be reconstructed."); return; }
    phase = Phase::kReplaying;
    Publish("Restoring Arcade...");
  } else if (!reservation) {
    identity.configuration = Configuration(); timer_revision = InfiniteTimeRevision();
    record_begin = true; recording = true; phase = Phase::kRecording;
    Publish("Arcade campaign recording started.");
  }
}
bool WantsFrames() { GuestUse use; return use && (recording || reservation != nullptr); }
FrameAction BeforeFrame(const FrameAccess& f) {
  GuestUse use; if (!use || (!recording && !reservation)) return FrameAction::kLive;
  if (timer_revision != InfiniteTimeRevision()) {
    Cancel("Gameplay settings changed. Start a new campaign before saving.");
    return reservation ? FrameAction::kHold : FrameAction::kLive;
  }
  if (!Safe(f.base) || f.base[G::kGameMode] != 0) {
    if (reservation) { Cancel("Reconstruction interrupted."); return FrameAction::kHold; }
    recording = false; return FrameAction::kLive;
  }
  if (phase == Phase::kCancelling || phase == Phase::kReturning || phase == Phase::kNavigating) return FrameAction::kHold;
  // The native menu queries inputs after AfterReplayFrame. Keep the final
  // semantic edge and exclusive reservation until the next frame boundary.
  if (phase == Phase::kReplaying && replay && replay->state() == Reconstruction::State::kComplete) {
    auto complete = replay->ReleaseCompleted();
    if (!complete || !recorder->Resume(*complete, identity, CurrentContext(f.base))) { Cancel("Could not resume the restored campaign."); return FrameAction::kHold; }
    // Palette policy remains draw-only. It is not written into the guest's
    // deterministic state when restoring the last displayed colours.
    character::offline_palette.displayed = complete->metadata.colour;
    const auto block = LoadBE32(f.base, G::kFighterBlockPointer);
    const int cpu = character::CpuPaletteSide(0, netplay::GuestMemory{f.base}, block);
    if (cpu >= 0) character::offline_palette.choice = complete->metadata.colour[size_t(cpu)];
    replay.reset(); reservation.reset(); recording = true; phase = Phase::kRecording;
    Publish("State loaded.");
    REXLOG_INFO("Save state reconstructed and verified frames={}", recorder->frames());
  }
  FrameInput input{};
  const bool restoring = phase == Phase::kReplaying;
  if (restoring) {
    if (replay->frame() == 0) {
      for (uint32_t i = 0; i < replay->random_state().size(); ++i)
        StoreBE32(f.base, G::kRngState + i * 4, replay->random_state()[i]);
    }
    if (replay->NextBarrier() == replay->frame() + 1 && LoadBE32(f.base, 0x83A2130C) == 3) {
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
      while (!f.base[G::kLoadReady] && std::chrono::steady_clock::now() < deadline && enabled.load())
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      if (!f.base[G::kLoadReady]) { Cancel("The game assets could not be loaded in time."); return FrameAction::kHold; }
    }
    if (!replay->BeginFrame(CurrentContext(f.base), input) || !ApplyInput(f.base, input)) {
      Cancel("The state contains invalid inputs."); return FrameAction::kHold;
    }
  } else if (recording) {
    if (record_begin) {
      std::array<uint32_t, 33> random{};
      for (uint32_t i = 0; i < random.size(); ++i) random[i] = LoadBE32(f.base, G::kRngState + i * 4);
      recorder->Begin(identity, random); record_begin = false;
    }
    if (!CaptureInput(f.base, input) || !f.start_owner ||
        !f.start_owner(f.opaque, input[kStartOwnerField]) || !recorder->Input(input, CurrentContext(f.base))) {
      recording = false; phase = Phase::kIdle; Publish("This campaign can no longer be saved."); return FrameAction::kLive;
    }
  }
  const bool check = restoring ? replay->NeedsVerification() : recording &&
      (recorder->frames() == 1 || recorder->frames() % 60 == 0 || save_slot.has_value());
  if (check) {
    Digest digest{};
    if (!f.hash || !f.hash(f.opaque, digest)) { Cancel("Could not verify the game state."); return restoring ? FrameAction::kHold : FrameAction::kLive; }
    if (restoring && !replay->Verify(digest)) {
      REXLOG_ERROR("Save state checkpoint mismatch frame={} phase={}", replay->frame(), LoadBE32(f.base, 0x83A2130C));
      Cancel("The restored state did not match. Loading was stopped."); return FrameAction::kHold;
    }
    if (!restoring) {
      if (!recorder->Check(digest)) { recording = false; phase = Phase::kIdle; Publish("The campaign journal is full."); }
      else if (save_slot) capture = Capture{Describe(f.base), digest};
    }
  }
  return restoring ? FrameAction::kReplay : FrameAction::kLive;
}
void AfterLiveFrame(uint8_t* base) {
  GuestUse use; if (!use || !capture || !save_slot) return;
  const auto slot = *save_slot; save_slot.reset();
  auto completed = std::move(*capture); capture.reset();
  if (!recording || !Safe(base)) { Publish("Could not capture this state."); return; }
  // The final step may accept an asynchronous asset barrier. Include that
  // event before handing the immutable journal to the storage worker.
  try {
    auto saved = recorder->Capture(completed.metadata, completed.digest, CurrentContext(base));
    if (saved && storage->Save(slot, std::move(*saved), CurrentContext(base))) {
      phase = Phase::kSaving; Publish("Saving state...");
    } else Publish("Could not capture this state.");
  } catch (const std::exception&) { Publish("Could not capture this state."); }
}
void AfterReplayFrame(uint8_t* base) {
  GuestUse use; if (!use) return;
  if (!replay || phase != Phase::kReplaying) return;
  if (!reservation || !reservation->Valid(CurrentContext(base)) || !replay->EndFrame(CurrentContext(base))) {
    Cancel("Reconstruction interrupted."); return;
  }

}
std::optional<uint32_t> BarrierTarget() {
  GuestUse use;
  return use && replay && phase == Phase::kReplaying ? replay->NextBarrier() : std::nullopt;
}
bool Replaying() { GuestUse use; return use && replay && phase == Phase::kReplaying; }
std::optional<int32_t> ReplayStartOwner() {
  GuestUse use;
  return use && replay && reservation && phase == Phase::kReplaying ? replay->StartOwner() : std::nullopt;
}
uint32_t CurrentFrame() { GuestUse use; return !use ? 0 : replay ? replay->frame() : recorder ? recorder->frames() : 0; }
void AcceptedBarrier() {
  GuestUse use; if (!use) return;
  if (replay && phase == Phase::kReplaying) {
    if (!replay->AcceptBarrier()) Cancel("The asset load sequence did not match the state.");
  } else if (recording && !recorder->AcceptedBarrier()) {
    recording = false; phase = Phase::kIdle; Publish("The campaign journal is full.");
  }
}
}  // namespace ssf2t::save_states
