#pragma once

#include <optional>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#include <ggponet.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "guest_memory.h"
#include "netplay/determinism.h"
#include "netplay/frame_stats.h"
#include "netplay/guest_netplay.h"
#include "netplay/ggpo_diagnostics.h"
#include "netplay/rand_trace.h"
#include "netplay/session.h"
#include "netplay/spectator_replay.h"
#include "netplay/spectator_publisher.h"
#include "netplay/player_match_start.h"

namespace ssf2t::netplay {

// One GGPO fight in an already established guest Player Match. A rematch opens a new GGPO session.
class GgpoLive {
 public:
  GgpoLive(Simulation& simulation, const uint8_t* guest, uint8_t secrets = 0,
           std::optional<uint32_t> selection_word = {})
      : simulation_(simulation), guest_(guest), secrets_(secrets), selection_word_(selection_word) {}
  static uint32_t SelectionWord(const uint8_t* guest) {
    return guest[0x847D925D] ? LoadBE32(guest, 0x847D92AC)
                             : LoadBE32(guest, TitleUpdate023Netplay::kRngState - 4);
  }
  static std::optional<uint32_t> AgreedSelectionWord() {
    return active_ ? active_->selection_word_ : std::nullopt;
  }
  ~GgpoLive() {
    if (session_) {
      active_ = this;
      ggpo_close_session(session_);
      session_ = nullptr;
      active_ = nullptr;
      if (trace_events_.is_open()) trace_events_ << "end " << frame_ << '\n';
      REXLOG_INFO("EOS GGPO fight closed frames={} restores={} replay={} checksums={} mismatches={} waits={}",
                  frame_, restores_, replays_, compared_, mismatches_, waits_);
      FrameStats::Write();
      if (capture_ && !capture_path_.empty() && ResultReady() && capture_->Frames()) {
        std::ofstream file(capture_path_, std::ios::binary);
        if (capture_->Write(file))
          REXLOG_INFO("spectator capture saved confirmed_frames={}", capture_->Frames());
        else
          REXLOG_WARN("spectator capture could not write its confirmed replay");
      }
    }
  }

  bool Start(int side, uint16_t local, uint16_t bridge, const NetProfile& profile = kDefaultNetProfile,
             const char* capture_dir = nullptr, const char* stream_dir = nullptr, std::string_view match = {}) {
    if (!local || !bridge || local == bridge || side < 0 || side >= kPlayers) return false;
    // The default profile keeps this PC's SSF2T_INPUT_DELAY override; the others fix the delay for both peers.
    delay_ = profile.input_delay == kDefaultNetProfile.input_delay ? LocalInputDelay() : int(profile.input_delay);
    window_ = int(profile.rollback_frames);
    static_assert(sizeof(InputWord) <= 18 && kPlayers * sizeof(InputWord) <= 18);
    if (delay_ < 0 || delay_ > 3 || (window_ != 8 && window_ != 12)) return false;
    InstallGgpoDiagnostics();
    if (const char* enabled = std::getenv("SSF2T_EOS_RANKED_TRACE"); enabled && std::strcmp(enabled, "1") == 0) {
      if (const char* dir = std::getenv("SSF2T_EOS_MENU_CONTROL")) {
        const auto prefix = std::filesystem::path(dir) / ("ranked-fight-" + std::to_string(++trace_sequence_));
        trace_events_.open(prefix.string() + ".txt");
        trace_states_.open(prefix.string() + ".bin", std::ios::binary);
        if (!trace_events_ || !trace_states_) return false;
        trace_events_ << "side " << side + 1 << " delay " << delay_ << '\n';
      }
    }
    // Limited diagnostic mode: SSF2T_EOS_RANKED_TRACE=ring keeps the last 64 frames in memory and writes them only
    // when a checksum mismatch closes the fight. It neither opens the full trace files nor changes any checksum.
    if (const char* mode = std::getenv("SSF2T_EOS_RANKED_TRACE"); mode && std::strcmp(mode, "ring") == 0) {
      ring_enabled_ = true;
      ring_side_ = side + 1;
      RandTrace::Instance().Enable();  // per-call rand / EffectsGate log, read-only like the rest of the ring
    }
    active_ = this;
    REXLOG_INFO("EOS GGPO input delay={}", delay_);
    REXLOG_INFO("EOS GGPO profile={} rollback_window={}", profile.name, window_);
    GGPOSessionCallbacks callbacks{};
    callbacks.begin_game = [](const char*) { return true; };
    callbacks.save_game_state = Save;
    callbacks.load_game_state = Load;
    callbacks.log_game_state = [](char*, unsigned char*, int) { return false; };
    callbacks.free_buffer = [](void* buffer) { std::free(buffer); };
    callbacks.advance_frame = Replay;
    callbacks.on_event = Event;
    char game[] = "ssf2t-base013";
    if (!Check(ggpo_start_session(&session_, &callbacks, game, kPlayers, sizeof(InputWord), local), "start"))
      return false;
    // Fix the ceiling to this session's chosen profile; no dynamic delay.
    if (!Check(ggpo_set_max_frame_delay(session_, delay_), "set frame delay ceiling")) return false;
    if ((capture_dir && *capture_dir) || (stream_dir && *stream_dir)) BeginCapture(capture_dir, stream_dir, match);
    // The default window is GGPO's own: no call, as before. A larger one needs patches/ggpo.
    if (window_ != GGPO_MAX_PREDICTION_FRAMES) {
#ifdef GGPO_MAX_ROLLBACK_WINDOW
      if (!Check(ggpo_set_max_prediction_frames(session_, window_), "set rollback window")) return false;
#else
      REXLOG_ERROR("EOS GGPO was built without a configurable rollback window");
      return false;
#endif
    }
    for (int index = 0; index < kPlayers; ++index) {
      GGPOPlayer player{};
      player.size = sizeof(player);
      player.player_num = index + 1;
      player.type = index == side ? GGPO_PLAYERTYPE_LOCAL : GGPO_PLAYERTYPE_REMOTE;
      if (index != side) {
        std::memcpy(player.u.remote.ip_address, "127.0.0.1", sizeof("127.0.0.1"));
        player.u.remote.port = bridge;
      }
      GGPOPlayerHandle handle{};
      if (!Check(ggpo_add_player(session_, &player, &handle), "add player")) return false;
      (index == side ? local_player_ : remote_player_) = handle;
    }
    return Check(ggpo_set_frame_delay(session_, local_player_, delay_), "set frame delay") &&
           Check(ggpo_set_disconnect_timeout(session_, 5000), "set disconnect timeout");
  }

  TickStatus Step(InputWord input, Session& control) {
    active_ = this;
    {
      FrameStats::Timer poll(&FrameStats::Row::poll_us);
      if (!Check(ggpo_idle(session_, 0), "poll") || failed_) return TickStatus::kFault;
    }
    if (FrameStats::On()) {
      GGPONetworkStats stats{};
      if (GGPO_SUCCEEDED(ggpo_get_network_stats(session_, remote_player_, &stats)))
        FrameStats::Network(stats.network.ping, stats.timesync.remote_frames_behind);
    }
    if (!running_) {
      FrameStats::Count(&FrameStats::Row::stalls);
      return TickStatus::kStalled;
    }
    // This PC is still loading what the next frame needs: hold it as for a late peer, so both run that frame ready.
    if (simulation_.NextFrameWaits(uint32_t(window_))) {
      ++load_waits_;
      FrameStats::Count(&FrameStats::Row::stalls);
      return TickStatus::kStalled;
    }
    if (load_waits_) {
      REXLOG_INFO("EOS GGPO waited for the local load frame={} ticks={}", frame_, load_waits_);
      load_waits_ = 0;
    }
    // TIMESYNC: this side runs ahead of its peer. Hand the frames back one tick at a time, spaced out, so the
    // picture never holds for all of them at once.
    if (owed_ > 0 && ++since_wait_ >= kWaitSpacing) {
      --owed_;
      since_wait_ = 0;
      ++waits_;
      FrameStats::Count(&FrameStats::Row::waits);
      return TickStatus::kStalled;
    }
    const auto submitted = ggpo_add_local_input(session_, local_player_, &input, sizeof(input));
    if (submitted == GGPO_ERRORCODE_PREDICTION_THRESHOLD || submitted == GGPO_ERRORCODE_NOT_SYNCHRONIZED) {
      FrameStats::Count(&FrameStats::Row::stalls);
      return TickStatus::kStalled;
    }
    if (!Check(submitted, "add input")) return TickStatus::kFault;
    if (trace_events_.is_open()) trace_events_ << "submit " << frame_ + delay_ << ' ' << input << '\n';
    if (!Advance(false) || !ExchangeChecksums(control)) return TickStatus::kFault;
    FrameStats::Count(&FrameStats::Row::advanced);
    return TickStatus::kAdvanced;
  }

  bool ResultReady() const { return running_ && !failed_ && mismatches_ == 0 && compared_ > 0; }
  bool Desynced() const { return mismatches_ > 0; }  // a checksum of the two simulations differed: Ranked scores nothing
  bool Disconnected() const { return disconnected_; }

  static void TraceTaskSelection(PPCContext& ctx, uint8_t* guest, PPCFunc* original) {
    auto* fight = active_;
    if (!fight || fight->guest_ != guest || !fight->trace_events_.is_open()) {
      original(ctx, guest);
      return;
    }
    constexpr uint32_t kTaskEnabled = 0x83C13D3C, kTaskTable = 0x83C13D44, kCurrentSlot = 0x83A3DA2C;
    const auto before = LoadBE32(guest, kTaskIndex);
    const auto caller = uint32_t(ctx.lr);
    const auto callback = ctx.r5.u32;
    const auto selected = before < 12 && LoadBE32(guest, kTaskEnabled) ? LoadBE32(guest, kTaskTable + 4 * before) : 0;
    original(ctx, guest);
    fight->trace_events_ << "slot " << fight->frame_ << ' ' << fight->trace_replay_ << ' ' << fight->trace_phase_
                         << ' ' << before << ' ' << LoadBE32(guest, kTaskIndex) << std::hex
                         << " 0x" << selected << " 0x" << LoadBE32(guest, kCurrentSlot)
                         << " 0x" << callback << " 0x" << caller << std::dec << '\n';
  }

 private:
  static constexpr int kCheckInterval = SpectatorReplay::kInterval;
  // Input delay of the default profile, in frames. 1; SSF2T_INPUT_DELAY=0..2 overrides it for this PC only (each peer
  // may use its own). Lower answers sooner and rolls back more.
  static int LocalInputDelay() {
    static const int delay = [] {
      const char* value = std::getenv("SSF2T_INPUT_DELAY");
      return value && value[0] >= '0' && value[0] <= '2' && !value[1] ? value[0] - '0' : 1;
    }();
    return delay;
  }
  // GGPO recommends at most 9 frames every 240; one wait in 8 ticks pays that well within the interval.
  static constexpr int kWaitSpacing = 8;
  static constexpr size_t kHistory = 128;
  static constexpr uint32_t kTaskIndex = Base013Netplay::kTaskSlotIndex, kCurrentObject = 0x83CD52D8;
  struct Sample {
    int frame = -1;
    uint32_t value = 0;
    bool compared = false;
    std::vector<uint8_t> blob;
  };

  void BeginCapture(const char* directory, const char* stream_dir, std::string_view match) {
#ifdef GGPO_HAS_CONFIRMED_INPUT_CALLBACK
    try {
      capture_ = std::make_unique<SpectatorReplay>();
      capture_->Reserve();
      if (directory && *directory)
        capture_path_ = std::filesystem::path(directory) / ("confirmed-" + std::to_string(++capture_sequence_) + ".hdrp");
      if (stream_dir && *stream_dir && match.size() == 16 && match.find_first_not_of("0123456789abcdef") == match.npos)
        publisher_ = std::make_unique<SpectatorPublisher>(stream_dir, match);
    } catch (const std::exception& error) {
      REXLOG_WARN("spectator capture unavailable: {}", error.what());
      if (!capture_ || capture_path_.empty()) capture_.reset();
      if (!capture_) return;
    }
    const auto confirmed = [](void* data, int frame, const void* inputs, int bytes, int disconnected) {
      SpectatorReplay::Inputs pair{};
      if (frame < 0 || disconnected || bytes != int(sizeof(pair))) return;
      std::memcpy(pair.data(), inputs, sizeof(pair));
      static_cast<SpectatorReplay*>(data)->Record(uint32_t(frame), pair);
    };
    if (!GGPO_SUCCEEDED(ggpo_set_confirmed_input_callback(session_, confirmed, capture_.get()))) {
      capture_.reset();
      publisher_.reset();
      REXLOG_WARN("spectator capture could not register confirmed inputs");
    }
#else
    (void)directory;
    (void)stream_dir;
    (void)match;
    REXLOG_WARN("spectator capture requires the patched GGPO-Next library");
#endif
  }

  bool Check(GGPOErrorCode error, const char* operation) {
    if (GGPO_SUCCEEDED(error)) return true;
    if (!failed_) REXLOG_ERROR("EOS GGPO {} failed frame={} code={}", operation, frame_, int(error));
    failed_ = true;
    return false;
  }

  bool Advance(bool replay) {
    InputWord inputs[kPlayers]{};
    int disconnected = 0;
    if (!Check(ggpo_synchronize_input(session_, inputs, sizeof(inputs), &disconnected), "sync input")) return false;
    if (disconnected) {
      failed_ = true;
      // GGPO can discover a disconnect inside its replay loop. Finish that loop before closing the fight.
      if (!replay) return false;
    }
    trace_phase_ = 'A';
    trace_replay_ = replay;
    g_trace_frame = frame_;
    const bool advanced = simulation_.Advance(inputs, replay);
    trace_phase_ = '-';
    trace_replay_ = false;
    if (!advanced) return false;
    if (ring_enabled_) {
      RingAdvance(inputs, replay);
      RingPoll();
    }
    if (trace_events_.is_open())
      trace_events_ << "apply " << frame_ << ' ' << inputs[0] << ' ' << inputs[1] << ' ' << replay << ' ' << disconnected << '\n';
    ++frame_;
    if (replay) {
      ++replays_;
      FrameStats::Count(&FrameStats::Row::replays);
    }
    return Check(ggpo_advance_frame(session_), "advance");
  }

  bool ExchangeChecksums(Session& control) {
    const int safe_delay = 2 * window_;  // frames this far back can no longer be rolled back
    const int candidate = frame_ - safe_delay;
    if (candidate >= kCheckInterval && candidate % kCheckInterval < 3) {
      const int frame = candidate - candidate % kCheckInterval;
      const auto& sample = samples_[size_t(frame) % kHistory];
      if (sample.frame == frame) control.SendExternalChecksum({Frame(frame), sample.value});
    }
    for (const auto& point : control.TakeExternalChecksums()) {
      if (point.frame % kCheckInterval || point.frame > Frame(frame_ + safe_delay) ||
          point.frame + kHistory <= Frame(frame_)) continue;
      remote_[size_t(point.frame) % kHistory] = {int(point.frame), point.value, false, {}};
    }
    for (auto& sample : samples_) {
      if (sample.frame <= 0 || sample.frame > candidate || sample.compared) continue;
      const auto& peer = remote_[size_t(sample.frame) % kHistory];
      if (peer.frame != sample.frame) continue;
      sample.compared = true;
      ++compared_;
      if (sample.value != peer.value) {
        ++mismatches_;
        REXLOG_ERROR("EOS GGPO desync frame={} local={:08X} peer={:08X}", sample.frame, sample.value, peer.value);
        if (const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL"); directory && *directory) {
          std::ofstream snapshot(std::filesystem::path(directory) / ("desync-" + std::to_string(sample.frame) + ".bin"),
                                 std::ios::binary);
          snapshot.write(reinterpret_cast<const char*>(sample.blob.data()), std::streamsize(sample.blob.size()));
        }
        if (ring_enabled_) ExportRing(sample.frame, sample.value, peer.value);
        return false;
      }
    }
    while (capture_ && next_capture_check_ <= candidate) {
      const auto& sample = samples_[size_t(next_capture_check_) % kHistory];
      if (sample.frame != next_capture_check_ || !sample.compared) break;
      capture_->ConfirmChecksum(uint32_t(sample.frame), sample.value);
      next_capture_check_ += kCheckInterval;
    }
    if (publisher_) publisher_->Publish(*capture_);
    return true;
  }

  // ---- Limited diagnostic ring (SSF2T_EOS_RANKED_TRACE=ring) -------------------------------------------------------
  // 64 frame slots keyed by frame % 64, plus the last 64 restores. Every Save/Advance/Load only reads what the
  // fight already produced; no hash, input or state is changed. Written out only on a checksum mismatch.
  static constexpr size_t kRingFrames = 64;
  static constexpr size_t kWatchWords = 11;
  struct WatchOffset {
    const char* name;
    size_t offset;
  };
  // Blob offsets from analise-desync-3330.txt: the words around the 12 bytes that differed, plus arena+0x666.
  static constexpr WatchOffset kWatch[kWatchWords] = {
      {"arena+0x0C", 0x0C},         {"arena+0x38", 0x38},         {"arena+0x64", 0x64},
      {"arena+0x78", 0x78},         {"arena+0x7C", 0x7C},         {"arena+0x664", 0x664},
      {"arena+0x1008", 0x1008},     {"arena+0x100C", 0x100C},     {"globals+0x24FC8", kArenaSaveSize + 0x24FC8},
      {"globals+0x28978", kArenaSaveSize + 0x28978},              {"globals+0x2897C", kArenaSaveSize + 0x2897C}};

  struct FrameDiag {
    int frame = -1;
    InputWord first_in[kPlayers]{}, in[kPlayers]{};  // first_in: as first simulated (maybe predicted); in: last used
    uint8_t advances = 0, replays = 0, saves = 0;
    char last_op = '-', save_op = '-';  // 'A' normal advance, 'R' replay, 'L' restore, 'I' initial
    uint32_t first_checksum = 0, checksum = 0;
    uint32_t rng_idx = 0, rng_hash = 0;  // RNG index word and block hash in the blob saved for this frame
    uint32_t watch[kWatchWords]{};
  };
  struct RestoreDiag {
    uint32_t seq = 0;
    int at = 0, to = 0;
    uint32_t rng_idx_loaded = 0, rng_hash_loaded = 0, rng_idx_readback = 0, rng_hash_readback = 0;
    uint32_t loaded = 0, readback = 0;
    bool readback_ok = false;
    long first_diff = -1;
    size_t diff_bytes = 0;
    uint32_t watch[kWatchWords]{};  // read back from the guest right after the restore
  };

  static void ReadWatch(const std::vector<uint8_t>& blob, uint32_t (&out)[kWatchWords]) {
    for (size_t i = 0; i < kWatchWords; ++i) {
      const size_t at = kWatch[i].offset;
      out[i] = at + 4 <= blob.size() ? (uint32_t(blob[at]) << 24) | (uint32_t(blob[at + 1]) << 16) |
                                           (uint32_t(blob[at + 2]) << 8) | uint32_t(blob[at + 3])
                                     : 0;
    }
  }

  // The RNG block (0x84 bytes) sits after the arena, the globals, the input table and the input ring in the blob.
  static void ReadRng(const std::vector<uint8_t>& blob, uint32_t& idx, uint32_t& hash) {
    constexpr size_t at = kGuestStateSize + kInputTableStateBytes + kInputRingBytes;
    idx = hash = 0;
    if (blob.size() < at + kRngStateBytes) return;
    idx = (uint32_t(blob[at + 0x80]) << 24) | (uint32_t(blob[at + 0x81]) << 16) | (uint32_t(blob[at + 0x82]) << 8) |
          uint32_t(blob[at + 0x83]);
    hash = RngBlockHash(blob.data() + at, kRngStateBytes);
  }

  static uint32_t FoldHash(const std::vector<uint8_t>& blob) {
    const uint64_t hash = Fnv1a64(blob.data(), blob.size());
    return uint32_t(hash ^ (hash >> 32));
  }

  FrameDiag& RingSlot(int frame) {
    FrameDiag& slot = ring_frames_[size_t(frame) % kRingFrames];
    if (slot.frame != frame) {
      slot = FrameDiag{};
      slot.frame = frame;
    }
    return slot;
  }

  // Called right after the simulation advanced frame_ (before ggpo_advance_frame saves the next frame).
  void RingAdvance(const InputWord (&inputs)[kPlayers], bool replay) {
    FrameDiag& slot = RingSlot(frame_);
    if (!slot.advances && !slot.replays) std::memcpy(slot.first_in, inputs, sizeof(slot.first_in));
    std::memcpy(slot.in, inputs, sizeof(slot.in));
    if (replay) {
      if (slot.replays < 255) ++slot.replays;
    } else if (slot.advances < 255) {
      ++slot.advances;
    }
    slot.last_op = replay ? 'R' : 'A';
    ring_op_ = slot.last_op;
  }

  // Called from Save with the blob that was just taken for `frame` and its folded checksum.
  void RingSave(int frame, uint32_t folded) {
    FrameDiag& slot = RingSlot(frame);
    if (!slot.saves) slot.first_checksum = folded;
    if (slot.saves < 255) ++slot.saves;
    slot.checksum = folded;
    slot.save_op = ring_op_;
    ReadRng(blob_, slot.rng_idx, slot.rng_hash);
    ReadWatch(blob_, slot.watch);
  }

  // Called from Load after the guest was restored from blob_: reads the guest back to see what the restore left.
  void RingRestore(int to) {
    RestoreDiag& restore = ring_restores_[size_t(ring_restore_seq_) % kRingFrames];
    restore = RestoreDiag{};
    restore.seq = ++ring_restore_seq_;
    restore.at = frame_;
    restore.to = to;
    restore.loaded = FoldHash(blob_);
    ReadRng(blob_, restore.rng_idx_loaded, restore.rng_hash_loaded);
    std::vector<uint8_t> readback;
    if (simulation_.Save(readback)) {
      restore.readback_ok = true;
      restore.readback = FoldHash(readback);
      ReadRng(readback, restore.rng_idx_readback, restore.rng_hash_readback);
      ReadWatch(readback, restore.watch);
      const size_t common = std::min(readback.size(), blob_.size());
      for (size_t i = 0; i < common; ++i) {
        if (readback[i] == blob_[i]) continue;
        if (restore.first_diff < 0) restore.first_diff = long(i);
        ++restore.diff_bytes;
      }
    }
    ring_op_ = 'L';
  }

  // Manual diagnostic trigger: creating <menu control dir>/ring-dump makes the ring write manual-ring-<frame>.txt once.
  // Polled every 8 frames; it only reads the ring and never touches the simulation, inputs or checksums.
  void RingPoll() {
    if (frame_ % 8) return;
    const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL");
    if (!directory || !*directory) return;
    const auto trigger = std::filesystem::path(directory) / "ring-dump";
    std::error_code error;
    if (!std::filesystem::exists(trigger, error) || error) return;
    std::filesystem::remove(trigger, error);
    ExportRing(frame_, 0, 0, "manual-ring-");
  }

  void ExportRing(int desync_frame, uint32_t local, uint32_t peer, const char* prefix = "desync-ring-") {
    const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL");
    if (!directory || !*directory) return;
    std::ofstream out(std::filesystem::path(directory) / (std::string(prefix) + std::to_string(desync_frame) + ".txt"));
    if (!out) return;
    char line[640];
    std::snprintf(line, sizeof line, "side=%d trigger_frame=%d local=%08X peer=%08X current=%d restores=%u replays=%u\n",
                  ring_side_, desync_frame, local, peer, frame_, restores_, replays_);
    out << line << "watch";
    for (const auto& watch : kWatch) out << ' ' << watch.name;
    out << "\nop: A=normal advance R=replay L=restore I=initial; in= last inputs used, first= as first simulated\n";
    for (int frame = std::max(0, frame_ - int(kRingFrames) + 1); frame <= frame_; ++frame) {
      const FrameDiag& slot = ring_frames_[size_t(frame) % kRingFrames];
      if (slot.frame != frame) continue;
      int n = std::snprintf(line, sizeof line,
                            "F %d in=%04X,%04X first=%04X,%04X adv=%u rep=%u last=%c saves=%u save_op=%c first_ck=%08X "
                            "ck=%08X rng=%u:%08X w=",
                            frame, unsigned(slot.in[0]), unsigned(slot.in[1]), unsigned(slot.first_in[0]),
                            unsigned(slot.first_in[1]), unsigned(slot.advances), unsigned(slot.replays), slot.last_op,
                            unsigned(slot.saves), slot.save_op, slot.first_checksum, slot.checksum, slot.rng_idx,
                            slot.rng_hash);
      for (size_t i = 0; i < kWatchWords && n > 0 && size_t(n) < sizeof line; ++i)
        n += std::snprintf(line + n, sizeof line - size_t(n), "%s%08X", i ? "," : "", slot.watch[i]);
      out << line << '\n';
    }
    const uint32_t first = ring_restore_seq_ > kRingFrames ? ring_restore_seq_ - uint32_t(kRingFrames) : 0;
    for (uint32_t seq = first; seq < ring_restore_seq_; ++seq) {
      const RestoreDiag& restore = ring_restores_[size_t(seq) % kRingFrames];
      int n = std::snprintf(line, sizeof line,
                            "R seq=%u at=%d to=%d loaded=%08X readback=%08X rng_loaded=%u:%08X rng_readback=%u:%08X "
                            "ok=%d first_diff=%s diff_bytes=%zu w=",
                            restore.seq, restore.at, restore.to, restore.loaded, restore.readback,
                            restore.rng_idx_loaded, restore.rng_hash_loaded, restore.rng_idx_readback,
                            restore.rng_hash_readback, int(restore.readback_ok),
                            restore.first_diff < 0 ? "none" : DescribeOffset(size_t(restore.first_diff)).c_str(),
                            restore.diff_bytes);
      for (size_t i = 0; i < kWatchWords && n > 0 && size_t(n) < sizeof line; ++i)
        n += std::snprintf(line + n, sizeof line - size_t(n), "%s%08X", i ? "," : "", restore.watch[i]);
      out << line << '\n';
    }
    // Per-call rand / EffectsGate log for the same 64-frame window (frames repeat: once per normal pass, once per replay).
    const std::string rand_name = std::string(prefix == std::string("manual-ring-") ? "manual-rand-" : "desync-rand-") +
                                  std::to_string(desync_frame) + ".txt";
    RandTrace::Instance().Export(std::filesystem::path(directory) / rand_name,
                                 std::max(0, frame_ - int(kRingFrames) + 1), frame_, ring_side_);
  }

  [[noreturn]] static void InvalidRollback(const char* operation) {
    REXLOG_ERROR("EOS GGPO rollback callback {} failed at frame={}", operation, active_->frame_);
    std::abort();  // GGPO v0.7.0 continues even when rollback callbacks return false.
  }

  static bool GGPO_CALL Save(unsigned char** buffer, int* length, int* checksum, int frame) {
    auto& self = *active_;
    FrameStats::Timer timer(&FrameStats::Row::save_us);
    if (frame != self.frame_ || !self.simulation_.Save(self.blob_)) InvalidRollback("save");
    const auto hash = Fnv1a64(self.blob_.data(), self.blob_.size());
    const uint32_t folded = uint32_t(hash ^ (hash >> 32));
    if (self.ring_enabled_) self.RingSave(frame, folded);
    *checksum = int(folded);
    *length = int(sizeof(frame) + self.blob_.size());
    *buffer = static_cast<unsigned char*>(std::malloc(*length));
    if (!*buffer) InvalidRollback("allocate");
    std::memcpy(*buffer, &frame, sizeof(frame));
    std::memcpy(*buffer + sizeof(frame), self.blob_.data(), self.blob_.size());
    if (self.trace_states_.is_open()) {
      const auto bytes = std::streamsize(self.blob_.size());
      if (frame == 0) self.trace_events_ << "bytes " << bytes << '\n';
      if (frame != self.trace_next_) self.trace_states_.seekp(std::streamoff(frame) * bytes);
      self.trace_states_.write(reinterpret_cast<const char*>(self.blob_.data()), bytes);
      self.trace_next_ = frame + 1;
      if (frame % 120 == 0) {
        self.trace_states_.flush();
        self.trace_events_.flush();
      }
    }
    if (frame % kCheckInterval == 0) {
      if (self.capture_ && frame == 0) {
        self.capture_->ConfirmChecksum(0, folded);
        if (self.publisher_) {
          // TU023 sub_8241EDF0 reads the session word only after initialization.
          const auto seed = self.selection_word_.value_or(SelectionWord(self.guest_));
          auto record = PlayerMatchStart::Encode(self.blob_, LoadBE32(self.guest_, TitleUpdate023Netplay::kOnlineStage),
                                                 self.secrets_, seed, self.guest_[TitleUpdate023Netplay::kLobbyStageIndex]);
          if (record.empty()) REXLOG_WARN("spectator start unsupported selection layout");
          self.publisher_->SetStart(std::move(record));
        }
      }
      self.samples_[size_t(frame) % kHistory] = {frame, folded, false, self.blob_};
      if (const char* directory = std::getenv("SSF2T_EOS_GGPO_TRACE")) {
        const auto menu = std::getenv("SSF2T_EOS_MENU_CONTROL");
        if (*directory == '1' && menu) {
          std::ofstream snapshot(std::filesystem::path(menu) / ("sample-" + std::to_string(frame) + ".bin"),
                                 std::ios::binary);
          snapshot.write(reinterpret_cast<const char*>(self.blob_.data()), std::streamsize(self.blob_.size()));
        }
      }
    }
    return true;
  }

  static bool GGPO_CALL Load(unsigned char* buffer, int length) {
    auto& self = *active_;
    int frame = 0;
    if (!buffer || length != int(sizeof(frame) + self.blob_.size())) InvalidRollback("restore length");
    std::memcpy(&frame, buffer, sizeof(frame));
    if (frame < 0 || frame > self.frame_) InvalidRollback("restore frame");
    self.blob_.assign(buffer + sizeof(frame), buffer + length);
    if (self.trace_events_.is_open()) {
      const auto index = LoadBE32(self.guest_, kTaskIndex);
      const auto pointer = LoadBE32(self.guest_, kCurrentObject);
      self.trace_phase_ = 'L';
      if (!self.simulation_.Load(self.blob_)) InvalidRollback("restore");
      self.trace_phase_ = '-';
      self.trace_events_ << "restore " << self.frame_ << ' ' << frame << ' ' << index << ' '
                         << LoadBE32(self.guest_, kTaskIndex) << std::hex << " 0x" << pointer
                         << " 0x" << LoadBE32(self.guest_, kCurrentObject) << std::dec << '\n';
    } else if (!self.simulation_.Load(self.blob_)) {
      InvalidRollback("restore");
    }
    if (self.ring_enabled_) self.RingRestore(frame);
    FrameStats::Count(&FrameStats::Row::restores);
    FrameStats::Depth(uint32_t(self.frame_ - frame));
    self.frame_ = frame;
    ++self.restores_;
    return true;
  }

  static bool GGPO_CALL Replay(int) {
    if (!active_->Advance(true)) InvalidRollback("replay");
    return true;
  }

  static bool GGPO_CALL Event(GGPOEvent* event) {
    if (event->code == GGPO_EVENTCODE_RUNNING) {
      active_->running_ = true;
      REXLOG_INFO("EOS GGPO fight synchronized");
    } else if (event->code == GGPO_EVENTCODE_TIMESYNC) {
      active_->owed_ = event->u.timesync.frames_ahead;
      REXLOG_INFO("EOS GGPO timesync frame={} frames_ahead={}", active_->frame_, active_->owed_);
    } else if (event->code == GGPO_EVENTCODE_DISCONNECTED_FROM_PEER) {
      active_->disconnected_ = true;
      active_->failed_ = true;
      REXLOG_WARN("EOS GGPO peer disconnected frame={} player={}", active_->frame_, event->u.disconnected.player);
    } else if (event->code == GGPO_EVENTCODE_CONNECTION_INTERRUPTED) {
      REXLOG_WARN("EOS GGPO connection interrupted frame={} timeout_ms={}",
                  active_->frame_, event->u.connection_interrupted.disconnect_timeout);
    } else if (event->code == GGPO_EVENTCODE_CONNECTION_RESUMED) {
      REXLOG_INFO("EOS GGPO connection resumed frame={}", active_->frame_);
    }
    return true;
  }

  static inline thread_local GgpoLive* active_ = nullptr;
  static inline unsigned trace_sequence_ = 0;
  static inline unsigned capture_sequence_ = 0;
  Simulation& simulation_;
  const uint8_t* guest_;
  GGPOSession* session_ = nullptr;
  GGPOPlayerHandle local_player_{}, remote_player_{};
  int frame_ = 0;
  int delay_ = int(kDefaultNetProfile.input_delay), window_ = GGPO_MAX_PREDICTION_FRAMES;
  uint32_t restores_ = 0, replays_ = 0, compared_ = 0, mismatches_ = 0, waits_ = 0;
  int owed_ = 0, since_wait_ = 0;
  uint32_t load_waits_ = 0;
  bool failed_ = false, running_ = false, disconnected_ = false;
  std::vector<uint8_t> blob_;
  uint8_t secrets_ = 0;
  std::optional<uint32_t> selection_word_;
  std::unique_ptr<SpectatorReplay> capture_;
  std::unique_ptr<SpectatorPublisher> publisher_;
  std::filesystem::path capture_path_;
  int next_capture_check_ = kCheckInterval;
  std::ofstream trace_events_, trace_states_;
  char trace_phase_ = '-';
  bool trace_replay_ = false;
  int trace_next_ = 0;
  std::array<Sample, kHistory> samples_{}, remote_{};
  bool ring_enabled_ = false;
  int ring_side_ = 0;
  char ring_op_ = 'I';
  uint32_t ring_restore_seq_ = 0;
  std::array<FrameDiag, kRingFrames> ring_frames_{};
  std::array<RestoreDiag, kRingFrames> ring_restores_{};
};

}  // namespace ssf2t::netplay
