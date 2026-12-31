#include "save_states/runtime.h"
#include "save_states/ui.h"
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
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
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
bool direct_resources_started = false;
uint32_t direct_frame = 0;
uint8_t last_cpu_side = 1;
std::unique_ptr<ReplayReservation> reservation;
Metadata identity;
std::optional<Archive> pending;
std::optional<uint32_t> save_slot;
Phase phase = Phase::kUnavailable;
bool main_menu = false, recording = false;
bool capture_ready = false;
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
  view.frame = direct_frame;
  view.total = replay_total;
  view.can_save = view.offline && recording && capture_ready && !record_begin && !save_slot && phase == Phase::kRecording;
  view.can_load = view.offline && (main_menu || recording) &&
      (phase == Phase::kIdle || phase == Phase::kRecording);
}
void Cancel(std::string message) {
  recording = false; save_slot.reset();
  if (reservation) {
    phase = Phase::kCancelling;
    navigation_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  } else phase = Phase::kIdle;
  Publish(std::move(message));
}
Metadata Describe(const uint8_t* base) {
  auto out = identity;
  const auto work = LoadBE32(base, G::kFightWork), block = LoadBE32(base, G::kFighterBlockPointer);
  const int cpu = character::CpuPaletteSide(0, netplay::GuestMemory{base}, block);
  out.cpu_side = cpu >= 0 ? uint8_t(cpu) : last_cpu_side;
  // Bind references in the guest callback state to the local 32-bit title
  // layout. Host virtual addresses and ASLR bases never enter this identity.
  out.initial_state = Hash(std::to_string(LoadBE32(base, G::kArenaPointer)) + ":" +
                           std::to_string(work) + ":" + std::to_string(block));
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
      pending.reset(); reservation.reset(); main_menu = true;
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
  last_cpu_side = 1; capture_ready = false;
  entry_valid = false;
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
  identity.implementation = Hash("HDRemixEnhanced-0.70.0-Arcade-direct-state-4-tu023-layout-1");
  identity.game = Hash(executable + ":" + update);
  identity.configuration = Configuration();
  timer_revision = InfiniteTimeRevision();
  storage = std::make_unique<StorageWorker>(root);
  direct_resources_started = false; direct_frame = 0;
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
  reservation.reset(); pending.reset(); save_slot.reset();
  storage.reset(); recording = false; phase = Phase::kUnavailable;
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
  capture_ready = safe && base[G::kGameMode] == 0 &&
                  LoadBE32(base, 0x83A2130C) == 0 && !base[G::kLoadRunning];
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
    } else if (!safe || result->archive->guest_snapshot.empty() || !Compatible(result->archive->metadata, identity) || result->archive->metadata.difficulty > 3) {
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
      replay_total = 0; direct_resources_started = false;
      phase = Phase::kReturning;
      navigation_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
      if (!main_menu && LoadBE32(base, 0x83A2130C) == 0 && !base[G::kLoadRunning]) {
        const auto current = Describe(base);
        if (current.style == pending->metadata.style && current.stage == pending->metadata.stage &&
            current.character == pending->metadata.character) {
          direct_resources_started = true;
          phase = Phase::kRestoring;
        }
      }
      Publish("Preparing Arcade...");
    }
  }
  if ((phase == Phase::kReturning || phase == Phase::kNavigating || phase == Phase::kRestoring) &&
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
  // its campaign progress; only menu entry starts a new one.
  if (!main_menu && phase != Phase::kNavigating) return;
  main_menu = false; recording = false; save_slot.reset();
  if (base[G::kGameMode] != 0 || !Safe(base)) { if (reservation) Cancel("Arcade initialization was interrupted."); return; }
  if (!entry_valid) { Cancel("Could not initialize a repeatable Arcade campaign."); return; }
  if (phase == Phase::kNavigating && pending) {
    phase = Phase::kRestoring;
    direct_resources_started = false;
    Publish("Loading state...");
  } else if (!reservation) {
    identity.configuration = Configuration(); timer_revision = InfiniteTimeRevision();
    record_begin = false; recording = true; phase = Phase::kRecording;
    Publish("Save States are available in Arcade.");
  }
}

bool WantsFrames() { GuestUse use; return use && (recording || reservation != nullptr); }
void PrepareMatch(uint8_t* base, const std::function<bool(const Archive&)>& initialize) {
  GuestUse use;
  if (!use || phase != Phase::kRestoring || !pending || direct_resources_started || !Safe(base)) return;
  if (!initialize(*pending)) Cancel("Could not initialize the saved fight resources.");
  else direct_resources_started = true;
}
bool ReadInitializationPad(const uint8_t* base, int32_t user, uint8_t* state) {
  GuestUse use;
  if (!use || user != 0 || !state || phase != Phase::kRestoring || !pending ||
      direct_resources_started || LoadBE32(base, 0x83A2130C) != 2 || !Safe(base)) return false;
  const auto frame = LoadBE32(base, G::kFrameCounter);
  std::memset(state, 0, 16);
  StoreBE32(state, 0, frame + 1);
  StoreBE16(state, 4, frame % 20 < 2 ? 0x1000 : 0);
  return true;
}
FrameAction BeforeFrame(const FrameAccess& f) {
  GuestUse use;
  if (!use || (!recording && !reservation)) return FrameAction::kLive;
  if (!Safe(f.base) || f.base[G::kGameMode] != 0) {
    if (reservation) Cancel("Loading cancelled because an online session became active.");
    else { recording = false; save_slot.reset(); }
    return reservation ? FrameAction::kHold : FrameAction::kLive;
  }
  if (phase == Phase::kCancelling || phase == Phase::kReturning || phase == Phase::kNavigating)
    return FrameAction::kHold;
  const auto native_phase = LoadBE32(f.base, 0x83A2130C);
  if (phase == Phase::kRestoring && pending) {
    if (!direct_resources_started) {
      // Initialization polls a short native confirm pulse. The normal
      // LoadMatch transition then initializes the requested local resources.
      return FrameAction::kLive;
    }
    if (native_phase != 0 || f.base[G::kLoadRunning]) {
      // Loading may skip the remaining VS presentation once the title has
      // completed its asynchronous resource load. Ordinary fights keep TU023 timings.
      if (native_phase == 3 && f.base[G::kLoadReady]) {
        const auto work = LoadBE32(f.base, G::kFightWork);
        if (LoadBE16(GuestHost(f.base, work + 12), 0) == netplay::kVsPhase)
          GuestStoreBE16(f.base, work + 14, 1);
      }
      return FrameAction::kLive;
    }
    // Asset completion precedes the first native fighter-initialization tick.
    // Let that tick establish local sprite/collision ownership before applying
    // references from a persistent snapshot.
    const auto block = LoadBE32(f.base, G::kFighterBlockPointer);
    for (auto offset : netplay::kFighterOffsets)
      if (!*GuestHost(f.base, block + offset) ||
          !netplay::PlausibleGuestPointer(LoadBE32(GuestHost(f.base, block + offset + 0x34), 0)))
        return FrameAction::kLive;
    if (Describe(f.base).initial_state != pending->metadata.initial_state ||
        !f.restore || !f.restore(f.opaque, *pending)) {
      Cancel("Could not restore the saved fight state.");
      return FrameAction::kHold;
    }
    character::offline_palette.displayed = pending->metadata.colour;
    last_cpu_side = pending->metadata.cpu_side;
    character::offline_palette.choice = pending->metadata.colour[last_cpu_side];
    direct_frame = pending->metadata.frames;
    pending.reset(); reservation.reset(); recording = true; record_begin = false;
    phase = Phase::kRecording;
    Publish("State loaded.");
    REXLOG_INFO("Direct save state restored and verified frame={}", direct_frame);
  }
  direct_frame = LoadBE32(f.base, G::kFrameCounter);
  const int cpu = character::CpuPaletteSide(0, netplay::GuestMemory{f.base}, LoadBE32(f.base, G::kFighterBlockPointer));
  if (cpu >= 0) last_cpu_side = uint8_t(cpu);
  if (native_phase != 0 || f.base[G::kLoadRunning]) {
    save_slot.reset();
    return FrameAction::kLive;
  }
  if (!save_slot) return SlotsOpen() ? FrameAction::kHold : FrameAction::kLive;
  const auto slot = *save_slot; save_slot.reset();
  // Keep matchmaking excluded from capture until the immutable data belongs
  // to the storage worker. This lease does not change the simulation.
  ReplayReservation operation(Online(), CurrentContext(f.base));
  if (!operation || !f.capture) { Publish("Could not capture this state."); return FrameAction::kLive; }
  Archive archive;
  archive.metadata = Describe(f.base);
  archive.metadata.configuration = Configuration();
  archive.metadata.frames = std::max(1u, direct_frame);
  if (!f.capture(f.opaque, archive.guest_snapshot)) {
    Publish("Could not capture this state."); return FrameAction::kLive;
  }
  trg::update::Sha256 hash;
  hash.Update(archive.guest_snapshot.data(), archive.guest_snapshot.size());
  archive.metadata.final_state = hash.Final();
  if (storage->Save(slot, std::move(archive), CurrentContext(f.base))) {
    phase = Phase::kSaving; Publish("Saving state...");
  } else Publish("Could not capture this state.");
  return FrameAction::kLive;
}
void AfterLiveFrame(uint8_t*) {}
void AfterReplayFrame(uint8_t*) {}
std::optional<uint32_t> BarrierTarget() { return std::nullopt; }
bool Replaying() { return false; }
std::optional<int32_t> ReplayStartOwner() { return std::nullopt; }
uint32_t CurrentFrame() { GuestUse use; return use ? direct_frame : 0; }
void AcceptedBarrier() {}
}  // namespace ssf2t::save_states
