#include <algorithm>
#include "save_states/runtime.h"
#include "character/ultra_move_storage.h"
#include "updater/sha256.h"
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "netplay/spectator_replay.h"
#include "netplay/spectator_playback.h"

#ifdef SSF2T_GGPO_SYNCTEST
#include <ggponet.h>
#endif

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/input/input_system.h>
#include <rex/logging.h>
#if defined(__ANDROID__)
#include <rex/platform/android_trace.h>
#endif
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>

#include "character/fighter_identity.h"
#include "character/host_rollback.h"
#include "character/secret_select.h"
#include "character/versus_cpu.h"
#include "log_filter.h"
#include "guest_memory.h"
#include "match_input.h"
#include "netplay/determinism.h"
#include "netplay/fight_snapshot.h"
#include "save_states/native_entry.h"
#include "netplay/frame_stats.h"
#include "netplay/frame_zero.h"
#include "netplay/guest_netplay.h"
#include "netplay/guest_simulation.h"
#include "netplay/input_model.h"
#include "netplay/input_route.h"
#include "netplay/lobby_mux.h"
#include "netplay/rand_trace.h"
#include "netplay/rollback_core.h"
#include "netplay/session.h"
#include "netplay_runtime.h"
#include "netplay_setting.h"
#include "online/fight_telemetry.h"
#include "online/eos_menu_link.h"
#include "online_runtime.h"
#include "social_ui.h"
#include "online_setting.h"
#include "player_match_guest.h"
#include "player_match_net.h"
#include "title_update_image.h"

#ifdef SSF2T_GGPO_SYNCTEST
#include "netplay/ggpo_live.h"
REX_EXTERN(__imp__base013_sub_823D32F0);
REX_EXTERN(__imp__tu023_sub_823D3968);
REX_EXTERN(__imp__base013_sub_82252AC0);
#endif
REX_EXTERN(__imp__tu023_sub_823D3BC0);

REXCVAR_DEFINE_BOOL(ssf2t_netplay_determinism_test, false, "SSF2T",
                    "Developer: replays offline fight frames and logs determinism checks");
REXCVAR_DEFINE_BOOL(ssf2t_android_simulation_diagnostics, false, "SSF2T",
                    "Developer: CPU-only guest frame, pace and engine-tick evidence on Android");
#ifdef SSF2T_GGPO_SYNCTEST
REXCVAR_DEFINE_INT32(ssf2t_ggpo_synctest_depth, 0, "SSF2T",
                    "Developer: controlled offline Base013 fight with GGPO SyncTest at depth 1 or 6");
REXCVAR_DEFINE_INT32(ssf2t_ggpo_loopback_player, 0, "SSF2T", "Developer: GGPO loopback local player (1 or 2)");
REXCVAR_DEFINE_INT32(ssf2t_ggpo_loopback_port, 0, "SSF2T", "Developer: GGPO loopback local UDP port");
REXCVAR_DEFINE_INT32(ssf2t_ggpo_loopback_peer_port, 0, "SSF2T", "Developer: GGPO loopback peer UDP port");
REXCVAR_DEFINE_BOOL(ssf2t_ggpo_eos_bridge, false, "SSF2T", "Developer: route the GGPO delay test through a local EOS bridge");
REXCVAR_DEFINE_BOOL(ssf2t_ggpo_eos_lobby, false, "SSF2T", "Developer: run the EOS lobby invite test twice");
#endif
REXCVAR_DEFINE_STRING(ssf2t_netplay_role, ssf2t::kDefaultNetplayRole, "SSF2T",
                      "Developer: off, host or join. Plays one Local Versus fight against another instance of "
                      "the game over UDP (see Peer Address)");
REXCVAR_DEFINE_STRING(ssf2t_netplay_peer_address, ssf2t::kDefaultNetplayPeerAddress, "SSF2T",
                      "Developer: IPv4 address of the Host instance, used when Netplay Test is Join");

REX_EXTERN(__imp__base013_sub_823E90C0);
REX_EXTERN(__imp__base013_sub_8223DDB8);
#if defined(__ANDROID__)
REX_EXTERN(__imp__base013_sub_823EDB18);
#endif
REX_EXTERN(__imp__base013_sub_8241CC48);
REX_EXTERN(__imp__base013_sub_821D1BF8);
REX_EXTERN(__imp__tu023_sub_823E97F8);
REX_EXTERN(__imp__tu023_sub_8223DEE0);
REX_EXTERN(__imp__tu023_sub_8241D320);
REX_EXTERN(__imp__tu023_sub_821D1D18);
REX_EXTERN(__imp__tu023_sub_823C2490);
REX_EXTERN(__imp__base013_sub_823E1CF0);
REX_EXTERN(__imp__base013_sub_82318618);
REX_EXTERN(__imp__tu023_sub_823E23C8);
REX_EXTERN(__imp__tu023_sub_82318558);
REX_EXTERN(__imp__base013_sub_8241DEC8);
REX_EXTERN(__imp__tu023_sub_8241E618);
REX_EXTERN(__imp__base013_sub_8241CC08);
REX_EXTERN(__imp__tu023_sub_8241D2E0);
REX_EXTERN(__imp__base013_sub_82252B90);
REX_EXTERN(__imp__tu023_sub_82252BD8);
REX_EXTERN(__imp__tu023_sub_823EC0A0);
REX_EXTERN(__imp__tu023_sub_823EA2D0);
REX_EXTERN(__imp__base013_sub_823EB9B0);

namespace {

namespace np = ssf2t::netplay;

constexpr uint32_t kFirstSampleFrame = 120;
constexpr uint32_t kSampleInterval = 300;
constexpr uint32_t kMaxSamples = 8;
constexpr uint16_t kFightMode = 4;
constexpr uint16_t kRoundInitMode = 6;
constexpr size_t kWatchedArenaByte = 0x3F0;
constexpr size_t kRunMergeGap = 16;
constexpr size_t kMaxRuns = 16;
constexpr size_t kMaxClassifiedRuns = 256;
thread_local bool g_spectator_owns_tail = false;

using np::GuestCalls;

constexpr uint32_t kTraceCallers = 6;

struct PassTrace {
  uint32_t rand_calls = 0;
  uint32_t side_setups = 0;
  uint32_t gate_queries = 0;
  uint32_t rand_callers[kTraceCallers] = {};
};

PassTrace* g_trace = nullptr;
np::SampleSchedule g_schedule(kFirstSampleFrame, kSampleInterval, kMaxSamples);
uint32_t g_failures = 0;

using np::PointerUsable;
template <typename G>
using GuestSimulation = np::GuestSimulation<G>;

void Log(const std::string& line) { REXLOG_INFO("{}", line); }

uint32_t BlobWordBE(const std::vector<uint8_t>& blob, size_t offset) {
  return ssf2t::LoadBE32(blob.data(), static_cast<uint32_t>(offset));
}

void LogInputState(np::Frame frame, const std::vector<uint8_t>& state) {
  for (uint32_t player = 0; player < np::kPlayers; ++player) {
    const size_t entry = np::kGuestStateSize + player * np::kInputEntryStride;
    REXLOG_INFO("netplay frame={} table{} state={} cur={:04X} prev={:04X} pressed={:04X} released={:04X}",
                frame, player, BlobWordBE(state, entry), BlobWordBE(state, entry + np::kInputCurrentOffset),
                BlobWordBE(state, entry + np::kInputPreviousOffset), BlobWordBE(state, entry + 16),
                BlobWordBE(state, entry + 20));
  }
}

template <typename G>
const char* ClassifyAddress(uint32_t address) {
  const auto inside = [address](uint32_t start, uint32_t size) { return address >= start && address < start + size; };
  if (inside(G::kRngState, np::kRngStateBytes)) return "rng";
  if (inside(G::kSideOrder, np::kSideOrderBytes)) return "side";
  if (inside(G::kPaceCounter, 4)) return "pace";
  if (address >= G::kDrawListLow && address < G::kDrawListHigh) return "draw";
  return "other";
}

template <typename G>
void LogLeak(np::Frame frame, const char* label, const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
  const np::DiffRuns all = np::FindRuns(a, b, kRunMergeGap, kMaxClassifiedRuns);
  uint32_t rng = 0, side = 0, pace = 0, draw = 0;
  np::DiffRuns other;
  for (const np::DiffRun& run : all.runs) {
    const std::string kind = ClassifyAddress<G>(np::kDiagWindowLow + static_cast<uint32_t>(run.offset));
    if (kind == "rng") ++rng;
    else if (kind == "side") ++side;
    else if (kind == "pace") ++pace;
    else if (kind == "draw") ++draw;
    else other.runs.push_back(run);
  }
  other.total = other.runs.size();
  if (other.runs.size() > kMaxRuns) other.runs.resize(kMaxRuns);
  const std::string tag = std::string(label) + "(rng=" + std::to_string(rng) + " side=" + std::to_string(side) +
                          " pace=" + std::to_string(pace) + " draw=" + std::to_string(draw) + ") other";
  Log(np::FormatRuns(frame, tag.c_str(), np::kDiagWindowLow, other));
}

void LogTrace(np::Frame frame, const char* pass, const PassTrace& trace) {
  std::string callers;
  char text[16];
  for (uint32_t i = 0; i < trace.rand_calls && i < kTraceCallers; ++i) {
    std::snprintf(text, sizeof text, "%s%08X", i ? "," : "", trace.rand_callers[i]);
    callers += text;
  }
  REXLOG_INFO("netplay frame={} pass={} rand={} side_setup={} gate={} lr={}", frame, pass,
              trace.rand_calls, trace.side_setups, trace.gate_queries, callers);
}

// Developer only: a value saved while the toggle was shown to everyone must not keep sampling a player's fights.
bool DeterminismTestOn() {
  static const bool developer = ssf2t::DeveloperControlsEnabled();
  return developer && REXCVAR_GET(ssf2t_netplay_determinism_test);
}

const char* Phase1bDirectory() {
  static const char* path = DeterminismTestOn() ? std::getenv("SSF2T_PHASE1B_DIR") : nullptr;
  return path;
}

constexpr np::Frame kPhase1bFrames = 240;

void Phase1bInputs(np::Frame frame, np::InputWord (&inputs)[np::kPlayers]) {
  // Approach, then alternate attacks, crouches and jumps. Frame 0 is the pre-input state.
  const uint32_t cycle = frame % 48;
  inputs[0] = cycle < 16 ? 0x0008 : cycle < 22 ? 0x0010 : cycle < 32 ? 0x0002 : 0;
  inputs[1] = cycle < 16 ? 0x0004 : cycle < 28 ? 0 : cycle < 38 ? 0x0100 : 0x0001;
}

void RecordPhase1bFrame(std::ofstream& states, std::ofstream& confirmed, np::Frame frame,
                        const std::vector<uint8_t>& state, uint64_t hash, uint32_t checksum,
                        const np::InputWord (&inputs)[np::kPlayers]) {
  states.write(reinterpret_cast<const char*>(state.data()), state.size());
  confirmed << frame << ' ' << std::hex << hash << ' ' << checksum << ' '
            << inputs[0] << ' ' << inputs[1] << std::dec << '\n';
  if (frame == 0 || frame == 6 || frame % 60 == 0)
    REXLOG_INFO("phase1b confirmed={} blob={:016X} guest={:08X}", frame, hash, checksum);
}

#ifdef SSF2T_GGPO_SYNCTEST
struct LoopbackPeer {
  int side;
  uint16_t port;
  uint16_t peer_port;
  bool delayed;
  bool eos_bridge;
  const char* scenario;
  std::filesystem::path local;
  std::filesystem::path remote;
};

constexpr int kDelayedInputFrame = 64;
constexpr int kLastPredictedFrame = 69;

class GgpoDiagnostic {
 public:
  GgpoDiagnostic(np::Simulation& sim, std::ofstream& states, std::ofstream& confirmed, int depth,
                 const LoopbackPeer* peer = nullptr)
      : sim_(sim), states_(states), confirmed_(confirmed), depth_(depth), peer_(peer) {}

  bool Run() {
    active_ = this;  // GGPO calls back synchronously on the guest thread and has no user-data pointer.
    const bool ran = Drive();
    bool verified = true;
    if (!peer_ && session_) {
      GGPOSyncTestResult result{};
      verified = Check(ggpo_get_synctest_result(session_, &result), "read SyncTest result") && result.mismatches == 0;
      if (!verified)
        REXLOG_ERROR("phase2a GGPO SyncTest mismatches={} first_frame={}", result.mismatches, result.first_mismatch_frame);
      else
        REXLOG_INFO("phase2a GGPO SyncTest mismatches=0 first_frame={}", result.first_mismatch_frame);
    }
    const bool closed = session_ && Check(ggpo_close_session(session_), "close session");
    session_ = nullptr;
    active_ = nullptr;
    if (!ran || !closed || !verified) return false;
    if (peer_) return FinishPeer();

    REXLOG_INFO("phase2a depth={} saves={} restores={} replay={} compared={} failed={} fade57={}",
                depth_, saves_, restores_, replay_frames_, compared_, failures_, fade57_);
    if (running_events_ != 1 || saves_ != 2 * kPhase1bFrames + 1 || restores_ != kPhase1bFrames / depth_ ||
        replay_frames_ != kPhase1bFrames || compared_ != kPhase1bFrames || failures_ || fade57_ != 1) {
      REXLOG_ERROR("phase2a incomplete or divergent SyncTest depth={}", depth_);
      return false;
    }
    return true;
  }

  size_t StateSize() const { return normal_[0].size(); }

 private:
  bool Drive() {
    np::InstallGgpoDiagnostics();
    GGPOSessionCallbacks callbacks{};
    callbacks.begin_game = BeginGame;
    callbacks.save_game_state = SaveGameState;
    callbacks.load_game_state = LoadGameState;
    callbacks.log_game_state = LogGameState;
    callbacks.free_buffer = FreeBuffer;
    callbacks.advance_frame = ReplayFrame;
    callbacks.on_event = OnEvent;
    char game[] = "ssf2t-base013";
    const auto opened = peer_ ? ggpo_start_session(&session_, &callbacks, game, np::kPlayers,
                                                  sizeof(np::InputWord), peer_->port)
                              : ggpo_start_synctest(&session_, &callbacks, game, np::kPlayers,
                                                    sizeof(np::InputWord), depth_);
    if (!Check(opened, "start session")) return false;
    // Keep diagnostics in the normal logging pipeline, without unbounded
    // per-frame synclogs files, including when file logging is Off.
    if (!peer_ && !Check(ggpo_set_synctest_logging(session_, 0), "disable standalone SyncTest files")) return false;
    GGPOPlayerHandle handles[np::kPlayers]{};
    for (int side = 0; side < np::kPlayers; ++side) {
      GGPOPlayer player{};
      player.size = sizeof(player);
      player.player_num = side + 1;
      player.type = peer_ && side != peer_->side ? GGPO_PLAYERTYPE_REMOTE : GGPO_PLAYERTYPE_LOCAL;
      if (player.type == GGPO_PLAYERTYPE_REMOTE) {
        std::memcpy(player.u.remote.ip_address, "127.0.0.1", sizeof("127.0.0.1"));
        player.u.remote.port = peer_->peer_port;
      }
      if (!Check(ggpo_add_player(session_, &player, &handles[side]), "add local player")) return false;
    }
    if (peer_) return DrivePeer(handles[peer_->side], handles[1 - peer_->side]);
    if (!Check(ggpo_idle(session_, 0), "start polling")) return false;

    for (int target = 1; target <= int(kPhase1bFrames); ++target) {
      np::InputWord inputs[np::kPlayers];
      Phase1bInputs(target, inputs);
      for (int side = 0; side < np::kPlayers; ++side) {
        if (!Check(ggpo_add_local_input(session_, handles[side], &inputs[side], sizeof(inputs[side])),
                   "submit local input")) return false;
      }
      if (!Advance(false)) return false;
      if (frame_ != target) {
        REXLOG_ERROR("phase2a depth={} GGPO returned at frame={} expected={}", depth_, frame_, target);
        return false;
      }
    }
    return true;
  }

  const char* Scenario() const { return peer_->scenario; }

  bool Publish(const char* marker, int value) const {
    std::ofstream file(peer_->local / marker);
    file << value << '\n';
    file.close();
    if (file) return true;
    REXLOG_ERROR("phase2b {} P{} failed writing {}", Scenario(), peer_->side + 1, marker);
    return false;
  }

  int RemoteProgress(const char* marker) const {
    int value = 0;
    std::ifstream file(peer_->remote / marker);
    file >> value;
    return value;
  }

  template <typename Ready>
  bool WaitPeer(const char* operation, Ready ready) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    do {
      // If a submission marker is visible, this poll runs after the peer's UDP send.
      const bool ready_now = ready();
      if (session_ && !Check(ggpo_idle(session_, 0), "poll peer")) return false;
      if (disconnected_) {
        REXLOG_ERROR("phase2b {} P{} disconnected frame={}", Scenario(), peer_->side + 1, frame_);
        return false;
      }
      if (ready_now) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (std::chrono::steady_clock::now() < deadline);
    REXLOG_ERROR("phase2b {} P{} timeout waiting for {} at frame={}", Scenario(), peer_->side + 1, operation, frame_);
    return false;
  }

  bool DrivePeer(GGPOPlayerHandle local, GGPOPlayerHandle remote) {
    if (!WaitPeer("handshake", [&] { return running_events_ == 1 && synchronized_events_ == 1; })) return false;
    if (!Publish("running", 1) || !WaitPeer("peer ready for input", [&] { return RemoteProgress("running") == 1; }))
      return false;
    REXLOG_INFO("phase2b {} P{} synchronized {} {} -> 127.0.0.1:{}", Scenario(), peer_->side + 1,
                peer_->eos_bridge ? "EOS bridge" : "UDP", peer_->port, peer_->peer_port);
    for (int target = 1; target <= int(kPhase1bFrames); ++target) {
      if (peer_->delayed && peer_->side == 0 && target == kDelayedInputFrame) {
        if (!WaitPeer("remote prediction", [&] { return RemoteProgress("predicted") >= kLastPredictedFrame; }))
          return false;
        REXLOG_INFO("phase2b {} P1 releasing input for frame={} after P2 simulated frame={}",
                    Scenario(), target, kLastPredictedFrame);
      }
      np::InputWord inputs[np::kPlayers]{};
      Phase1bInputs(target, inputs);
      auto& own = inputs[peer_->side];
      if (!SubmitPeerInput(local, own) || !Publish("submitted", target)) return false;
      // The markers coordinate timing only. Simulation inputs arrive from GGPO's datagrams.
      const bool predict = peer_->delayed && peer_->side == 1 &&
                           target >= kDelayedInputFrame && target <= kLastPredictedFrame;
      if (!predict && !WaitPeer("remote submission", [&] { return RemoteProgress("submitted") >= target; })) return false;
      if (!Advance(false, predict)) return false;
      if (frame_ != target) {
        REXLOG_ERROR("phase2b {} P{} GGPO returned at frame={} expected={}", Scenario(), peer_->side + 1, frame_, target);
        return false;
      }
      if (predict && target == kLastPredictedFrame && !Publish("predicted", target)) return false;
    }

    // v0.7.0 keeps the newest acknowledged input in the send queue (ack comparison is strict).
    // Submit a sentinel without simulating it. Once only it remains, all 240 real inputs were delivered.
    np::InputWord sentinel = 0;
    if (!SubmitPeerInput(local, sentinel)) return false;
    bool stats_ok = true;
    const bool drained = WaitPeer("input acknowledgements", [&] {
      GGPONetworkStats stats{};
      stats_ok = Check(ggpo_get_network_stats(session_, remote, &stats), "get peer acknowledgements");
      return !stats_ok || stats.network.send_queue_len <= 1;
    });
    return drained && stats_ok && Publish("drained", 1) &&
           WaitPeer("peer drain", [&] { return RemoteProgress("drained") == 1; });
  }

  bool SubmitPeerInput(GGPOPlayerHandle local, np::InputWord input) {
    const auto submit = [&] { return ggpo_add_local_input(session_, local, &input, sizeof(input)); };
    if (!peer_->eos_bridge) return Check(submit(), "submit local input");
    GGPOErrorCode result = GGPO_OK;
    return WaitPeer("prediction window", [&] {
      result = submit();
      return result != GGPO_ERRORCODE_PREDICTION_THRESHOLD;
    }) && Check(result, "submit local input");
  }

  bool FinishPeer() {
    constexpr size_t kFadeFlag = 0x666;
    if (peer_->delayed && peer_->side == 1 && (!wrong_prediction_ || !restored_for_delay_ || !replay_frames_)) {
      REXLOG_ERROR("phase2b delayed P2 missing contradictory prediction or GGPO rollback");
      return false;
    }
    if (frame_ != int(kPhase1bFrames) || normal_[56].size() <= kFadeFlag || normal_[57].size() <= kFadeFlag ||
        normal_[56][kFadeFlag] != 1 || normal_[57][kFadeFlag] != 0) {
      REXLOG_ERROR("phase2b {} P{} incomplete fight or fade at frame 57", Scenario(), peer_->side + 1);
      return false;
    }
    for (np::Frame frame = 0; frame <= kPhase1bFrames; ++frame) {
      np::InputWord expected[np::kPlayers]{};
      if (frame) Phase1bInputs(frame, expected);
      const auto& inputs = frame_inputs_[frame];
      const auto& state = normal_[frame];
      if (state.empty() || !std::equal(std::begin(inputs), std::end(inputs), std::begin(expected))) {
        REXLOG_ERROR("phase2b {} P{} invalid confirmed state or input at frame={}", Scenario(), peer_->side + 1, frame);
        return false;
      }
      if (frame == 57)
        REXLOG_INFO("phase2b {} P{} confirmed fade frame=57 flag=01->00", Scenario(), peer_->side + 1);
      RecordPhase1bFrame(states_, confirmed_, frame, state, np::Fnv1a64(state.data(), state.size()), native_[frame], inputs);
    }
    states_.close();
    confirmed_.close();
    if (!states_ || !confirmed_) {
      REXLOG_ERROR("phase2b {} P{} could not write confirmed snapshots", Scenario(), peer_->side + 1);
      return false;
    }
    REXLOG_INFO("phase2b {} P{} saves={} restores={} replay={} confirmed=240 closed=1 bytes_per_state={}",
                Scenario(), peer_->side + 1, saves_, restores_, replay_frames_, StateSize());
    return Publish("closed", 1) && WaitPeer("peer close", [&] { return RemoteProgress("closed") == 1; });
  }

  bool Advance(bool replay, bool allow_prediction = false) {
    np::InputWord inputs[np::kPlayers]{};
    int disconnected = 0;
    np::InputWord expected[np::kPlayers];
    Phase1bInputs(frame_ + 1, expected);
    const auto synchronize = [&] {
      return Check(ggpo_synchronize_input(session_, inputs, sizeof(inputs), &disconnected), "synchronize input");
    };
    // File markers can precede EOS delivery. Keep polling at the current frame outside the intentional prediction.
    if (peer_ && peer_->eos_bridge && !replay && !allow_prediction) {
      bool ok = true;
      const int remote = 1 - peer_->side;
      if (!WaitPeer("remote input", [&] {
            ok = synchronize();
            return !ok || disconnected || inputs[remote] == expected[remote];
          }) || !ok || !synchronize()) return false;
    } else if (!synchronize()) {
      return false;
    }
    const bool check_both = !peer_ || (peer_->eos_bridge && !replay && !allow_prediction);
    const bool wrong_input = check_both ? !std::equal(std::begin(inputs), std::end(inputs), std::begin(expected))
                                        : inputs[peer_->side] != expected[peer_->side];
    if (disconnected || wrong_input) {
      REXLOG_ERROR("{} frame={} GGPO returned unexpected inputs", peer_ ? "phase2b" : "phase2a", frame_ + 1);
      return false;
    }
    if (peer_ && peer_->delayed && peer_->side == 1 && !replay && frame_ + 1 == kDelayedInputFrame) {
      wrong_prediction_ = inputs[0] != expected[0];
      REXLOG_INFO("phase2b {} P2 frame={} predicted P1={:04X} actual={:04X}",
                  Scenario(), frame_ + 1, inputs[0], expected[0]);
    }
    np::g_trace_frame = frame_;
    if (!sim_.Advance(inputs, replay)) {
      REXLOG_ERROR("{} frame={} simulation advance failed", peer_ ? "phase2b" : "phase2a", frame_ + 1);
      return false;
    }
    std::copy(std::begin(inputs), std::end(inputs), last_inputs_);
    ++frame_;
    if (replay) ++replay_frames_;
    return Check(ggpo_advance_frame(session_), "notify frame advance");
  }

  bool Check(GGPOErrorCode code, const char* operation) const {
    if (GGPO_SUCCEEDED(code)) return true;
    REXLOG_ERROR("{} frame={} {} failed with GGPO error {}", peer_ ? "phase2b" : "phase2a", frame_, operation, int(code));
    return false;
  }

  [[noreturn]] void CallbackFailed(const char* operation) const {
    // GGPO v0.7.0 ignores failed rollback callback returns and would continue with an invalid state.
    REXLOG_ERROR("{} frame={} {} callback failed", peer_ ? "phase2b" : "phase2a", frame_, operation);
    std::abort();
  }

  static bool GGPO_CALL BeginGame(const char*) { return true; }

  static bool GGPO_CALL SaveGameState(unsigned char** buffer, int* length, int* checksum, int frame) {
    auto& self = *active_;
    if (frame != self.frame_ || frame < 0 || frame > int(kPhase1bFrames) || !self.sim_.Save(self.state_))
      self.CallbackFailed("save");
    ++self.saves_;
    const uint64_t hash = np::Fnv1a64(self.state_.data(), self.state_.size());
    *checksum = static_cast<int>(uint32_t(hash ^ (hash >> 32)));
    // Load has no frame parameter. Give GGPO the frame number followed by the entire guest snapshot.
    *length = int(sizeof(frame) + self.state_.size());
    *buffer = static_cast<unsigned char*>(std::malloc(*length));
    if (!*buffer) self.CallbackFailed("save allocation");
    std::memcpy(*buffer, &frame, sizeof(frame));
    std::memcpy(*buffer + sizeof(frame), self.state_.data(), self.state_.size());

    const uint32_t guest_checksum = self.sim_.Checksum();
    if (self.replaying_ && !self.peer_) {
      self.CompareReplay(frame, guest_checksum);
    } else {
      self.normal_[frame] = self.state_;
      self.native_[frame] = guest_checksum;
      if (self.peer_) {
        std::copy(std::begin(self.last_inputs_), std::end(self.last_inputs_), self.frame_inputs_[frame]);
      } else {
        RecordPhase1bFrame(self.states_, self.confirmed_, frame, self.state_, hash, guest_checksum, self.last_inputs_);
      }
    }
    return true;
  }

  void CompareReplay(int frame, uint32_t guest_checksum) {
    ++compared_;
    const auto diff = np::CompareBlobs(normal_[frame], state_);
    if (!diff.equal || guest_checksum != native_[frame]) {
      if (failures_++ == 0) {
        const auto field = diff.equal ? "native checksum" :
            np::DescribeStateOffset(diff.first_offset, np::Base013Netplay::kGlobalsSnapshot);
        REXLOG_ERROR("phase2a depth={} first divergence frame={} field={} bytes={} blob={:016X}/{:016X} "
                     "guest={:08X}/{:08X}", depth_, frame, field, diff.differing_bytes, diff.hash_a, diff.hash_b,
                     native_[frame], guest_checksum);
      }
      return;
    }
    constexpr size_t kFadeFlag = 0x666;
    if (frame == 57 && normal_[frame - 1][kFadeFlag] == 1 && state_[kFadeFlag] == 0) {
      ++fade57_;
      REXLOG_INFO("phase2a depth={} fade frame=57 restored_from={} flag=01->00 bytes_match={}",
                  depth_, restored_from_, state_.size());
    }
  }

  static bool GGPO_CALL LoadGameState(unsigned char* buffer, int length) {
    auto& self = *active_;
    if (!buffer || length != int(sizeof(int) + self.StateSize())) self.CallbackFailed("restore length");
    int frame = 0;
    std::memcpy(&frame, buffer, sizeof(frame));
    const int depth = self.frame_ - frame;
    if (frame < 0 || (self.peer_ ? depth <= 0 || depth > GGPO_MAX_PREDICTION_FRAMES : depth != self.depth_))
      self.CallbackFailed("restore depth");
    if (self.peer_ && self.restores_ == 0)
      REXLOG_INFO("phase2b {} P{} first restore={} replay_through={}", self.Scenario(), self.peer_->side + 1,
                  frame, self.frame_);
    if (self.peer_ && self.peer_->delayed && self.peer_->side == 1 && frame == kDelayedInputFrame - 1 &&
        self.frame_ == kLastPredictedFrame) self.restored_for_delay_ = true;
    self.state_.assign(buffer + sizeof(frame), buffer + length);
    if (!self.sim_.Load(self.state_)) self.CallbackFailed("restore");
    self.frame_ = frame;
    self.restored_from_ = frame;
    ++self.restores_;
    return true;
  }

  static bool GGPO_CALL LogGameState(char* name, unsigned char* buffer, int length) {
    std::ofstream report(name);
    if (!report || !buffer || length < int(sizeof(int))) return false;
    int frame = 0;
    std::memcpy(&frame, buffer, sizeof(frame));
    report << "frame=" << frame << " blob=" << std::hex
           << np::Fnv1a64(buffer + sizeof(frame), length - sizeof(frame)) << '\n';
    return bool(report);
  }

  static void GGPO_CALL FreeBuffer(void* buffer) { std::free(buffer); }

  static bool GGPO_CALL ReplayFrame(int) {
    auto& self = *active_;
    self.replaying_ = true;
    if (!self.Advance(true)) self.CallbackFailed("replay");
    self.replaying_ = false;
    return true;
  }

  static bool GGPO_CALL OnEvent(GGPOEvent* event) {
    if (event->code == GGPO_EVENTCODE_RUNNING) ++active_->running_events_;
    if (event->code == GGPO_EVENTCODE_SYNCHRONIZED_WITH_PEER) ++active_->synchronized_events_;
    if (event->code == GGPO_EVENTCODE_DISCONNECTED_FROM_PEER) active_->disconnected_ = true;
    return true;
  }

  inline static thread_local GgpoDiagnostic* active_ = nullptr;
  np::Simulation& sim_;
  std::ofstream& states_;
  std::ofstream& confirmed_;
  const int depth_;
  const LoopbackPeer* peer_;
  GGPOSession* session_ = nullptr;
  int frame_ = 0;
  int restored_from_ = 0;
  bool replaying_ = false;
  bool wrong_prediction_ = false;
  bool restored_for_delay_ = false;
  bool disconnected_ = false;
  uint32_t synchronized_events_ = 0;
  uint32_t saves_ = 0, restores_ = 0, replay_frames_ = 0, compared_ = 0, failures_ = 0, fade57_ = 0, running_events_ = 0;
  np::InputWord last_inputs_[np::kPlayers]{};
  np::InputWord frame_inputs_[kPhase1bFrames + 1][np::kPlayers]{};
  std::vector<uint8_t> state_;
  std::vector<uint8_t> normal_[kPhase1bFrames + 1];
  uint32_t native_[kPhase1bFrames + 1]{};
};

bool WaitEosLobby(const LoopbackPeer& peer, const char* event) {
  const auto marker = std::string(peer.scenario) + '-' + event;
  const auto local = peer.local.parent_path() / "eos" / marker;
  const auto remote = peer.remote.parent_path() / "eos" / marker;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(75);
  do {
    if (std::filesystem::exists(local) && std::filesystem::exists(remote)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  } while (std::chrono::steady_clock::now() < deadline);
  REXLOG_ERROR("phase4a {} P{} timeout waiting for EOS {}", peer.scenario, peer.side + 1, event);
  return false;
}

bool RunLoopbackFight(np::Simulation& sim, const std::filesystem::path& path, int player, int port, int peer_port,
                      bool eos_bridge, bool eos_lobby) {
  if (player < 1 || player > np::kPlayers || port < 1 || port > 65535 || peer_port < 1 || peer_port > 65535 ||
      port == peer_port || (eos_lobby && !eos_bridge) || REXCVAR_GET(ssf2t_ggpo_synctest_depth) != 0) {
    REXLOG_ERROR("phase2b invalid loopback player, ports or simultaneous SyncTest");
    return false;
  }
  std::vector<uint8_t> initial;
  const int sessions = eos_bridge && !eos_lobby ? 1 : 2;
  if (sessions == 2 && !sim.Save(initial)) {
    REXLOG_ERROR("phase2b could not capture frame 0 for reopening");
    return false;
  }
  for (int i = 0; i < sessions; ++i) {
    const bool delayed = eos_bridge || i != 0;
    const char* scenario = eos_lobby && i != 0 ? "reopened" : delayed ? "delayed" : "direct";
    const LoopbackPeer peer{player - 1, uint16_t(port), uint16_t(peer_port), delayed, eos_bridge, scenario, path / scenario,
                            path.parent_path() / (player == 1 ? "B" : "A") / scenario};
    if (eos_lobby && !WaitEosLobby(peer, "ready")) return false;
    if (i != 0 && !sim.Load(initial)) {
      REXLOG_ERROR("phase2b could not restore frame 0 for reopening");
      return false;
    }
    std::ofstream states(peer.local / "states.bin", std::ios::binary);
    std::ofstream confirmed(peer.local / "confirmed.txt");
    if (!states || !confirmed) {
      REXLOG_ERROR("phase2b could not open {} result files", scenario);
      return false;
    }
    GgpoDiagnostic test(sim, states, confirmed, 0, &peer);
    if (!test.Run() || (eos_lobby && !WaitEosLobby(peer, "lobby-closed"))) return false;
  }
  return true;
}
#endif

bool RunSpectatorReplayProbe(np::Simulation& sim, const std::filesystem::path& path) {
  const char* replay_path = std::getenv("SSF2T_SPECTATOR_REPLAY");
  const char* capture_dir = std::getenv("SSF2T_SPECTATOR_CAPTURE");
  if (!replay_path && !capture_dir) return false;
  std::vector<uint8_t> state;
  const auto checksum = [&]() -> std::optional<uint32_t> {
    if (!sim.Save(state)) return {};
    const uint64_t hash = np::Fnv1a64(state.data(), state.size());
    return uint32_t(hash ^ (hash >> 32));
  };
  const auto start = checksum();
  if (!start) {
    REXLOG_ERROR("spectator probe could not checksum its locally initialized match");
    return true;
  }
  if (replay_path) {
    std::ifstream file(replay_path, std::ios::binary);
    const auto tape = np::SpectatorReplay::Read(file);
    if (!tape) {
      REXLOG_ERROR("spectator probe rejected the replay format");
      return true;
    }
    if (start != tape->ChecksumAt(0)) {
      REXLOG_ERROR("spectator probe frame=0 mismatch local={:08X} source={:08X}", *start, tape->ChecksumAt(0));
      return true;
    }
    for (uint32_t frame = 0; frame < tape->Frames(); ++frame) {
      const auto pair = tape->At(frame);
      const np::InputWord inputs[np::kPlayers] = {pair[0], pair[1]};
      if (!sim.Advance(inputs, true)) {
        REXLOG_ERROR("spectator probe could not advance frame={}", frame);
        return true;
      }
      const uint32_t reached = frame + 1;
      if (reached % np::SpectatorReplay::kInterval == 0 && checksum() != tape->ChecksumAt(reached)) {
        REXLOG_ERROR("spectator probe checksum mismatch frame={}", reached);
        return true;
      }
    }
    REXLOG_INFO("spectator probe replayed frames={} checksum_intervals={}",
                tape->Frames(), tape->Frames() / np::SpectatorReplay::kInterval);
    return true;
  }
  np::SpectatorReplay tape;
  tape.ConfirmChecksum(0, *start);
  for (uint32_t frame = 0; frame < kPhase1bFrames; ++frame) {
    np::InputWord inputs[np::kPlayers]{};
    Phase1bInputs(frame + 1, inputs);
    if (!sim.Advance(inputs, false)) return true;
    tape.Record(frame, {inputs[0], inputs[1]});
    const uint32_t reached = frame + 1;
    if (reached % np::SpectatorReplay::kInterval != 0) continue;
    const auto sum = checksum();
    if (!sum) return true;
    tape.ConfirmChecksum(reached, *sum);
  }
  std::ofstream file(path / "local-confirmed.hdrp", std::ios::binary);
  if (tape.Write(file)) REXLOG_INFO("spectator probe recorded frames={} checksum_intervals={}",
                                   tape.Frames(), tape.Frames() / np::SpectatorReplay::kInterval);
  else REXLOG_ERROR("spectator probe could not save the replay");
  return true;
}

template <typename G>
bool ReplayFixtureReady(const uint8_t* base) {
  namespace ch = ssf2t::character;
  const np::GuestMemory memory{base};
  const unsigned mode = memory.U8(G::kGameMode);
  const uint32_t work = memory.U32(G::kFightWork);
  // The fight loop also runs Character Select. Wait for the first step of the initialized round.
  if (mode != ch::kLocalVersusGameMode || !PointerUsable(work) || memory.U16(work + 4) != kFightMode ||
      memory.U16(work + 8) < kRoundInitMode) return false;
  const auto fight = np::ReadFightSnapshot<G>(memory);
  return fight.valid && fight.character[0] == ch::kRyuGuestCharacter && fight.character[1] == ch::kKenGuestCharacter;
}

// Integration fixture. The production spectator entry point must initialize
// the actual Player Match scene before handing the guest to this player.
template <typename G>
bool RunSpectatorStreamProbe(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
  if constexpr (G::kGuest != np::GuestId::kTitleUpdate023) return false;
  static const auto scope = []() -> std::optional<np::SpectatorPlayback::FightId> {
    const char* requested = std::getenv("SSF2T_SPECTATOR_STREAM");
    if (!requested) return {};
    const std::string_view value(requested);
    const auto delimiter = value.rfind(':');
    if (delimiter == std::string_view::npos || !delimiter || delimiter > 60) return {};
    uint64_t fight = 0;
    const auto number = value.substr(delimiter + 1);
    const auto read = std::from_chars(number.data(), number.data() + number.size(), fight);
    if (read.ec != std::errc{} || read.ptr != number.data() + number.size() || !fight) return {};
    return np::SpectatorPlayback::FightId{std::string(value.substr(0, delimiter)), fight};
  }();
  if (!scope || !ReplayFixtureReady<G>(base)) return false;
  g_spectator_owns_tail = true;
  static ssf2t::online::EosMenuMailbox mailbox(Phase1bDirectory());
  static unsigned received = 1;
  static np::SpectatorPlayback viewer(*scope);
  static np::GuestSimulation<G> sim(ctx, base, calls, np::FrameKind::kRollbackFrame);
  static bool mismatch = false;
  static uint32_t last_logged = 0;
  static auto next_poll = std::chrono::steady_clock::time_point{};
  const auto now = std::chrono::steady_clock::now();
  if (now >= next_poll) {
    viewer.Poll(mailbox, received);
    next_poll = now + std::chrono::milliseconds(50);
  }
  // Presentation polls the local controls between viewer ticks. Keep the
  // simulation's decoded inputs and repeat counters across that poll.
  static std::array<uint8_t, np::kInputTableStateBytes> replay_inputs{};
  static bool inputs_ready = false;
  if (inputs_ready) std::memcpy(base + G::kInputTable, replay_inputs.data(), replay_inputs.size());
  np::g_new_frame_pace = -1;
  const auto result = viewer.Advance(sim);
  std::memcpy(replay_inputs.data(), base + G::kInputTable, replay_inputs.size());
  inputs_ready = true;
  if (result == np::SpectatorPlayback::Tick::kMismatch && !std::exchange(mismatch, true)) {
    REXLOG_ERROR("spectator stream stopped on a checksum or sequence mismatch frame={}", viewer.Frame());
  }
  if (!mismatch && viewer.Frame() / 30 > last_logged) {
    last_logged = viewer.Frame() / 30;
    REXLOG_INFO("spectator stream played confirmed frames={}", viewer.Frame());
  }
  if (np::g_new_frame_pace < 0)
    ssf2t::StoreBE32(base, G::kPaceCounter, ssf2t::LoadBE32(base, G::kPaceCounter) + 1);
  return true;
}

template <typename G>
bool RunPhase1b(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
  namespace ch = ssf2t::character;
  static bool started = false;
  if (started || !ReplayFixtureReady<G>(base)) return false;
  started = true;
  const np::GuestMemory memory{base};
  const auto fight = np::ReadFightSnapshot<G>(memory);
  const unsigned mode = memory.U8(G::kGameMode);
  const uint32_t block = memory.U32(G::kFighterBlockPointer);
  const unsigned human1 = memory.U8(block + np::kFighterOffsets[0] + ch::kFighterHumanOffset);
  const unsigned human2 = memory.U8(block + np::kFighterOffsets[1] + ch::kFighterHumanOffset);
  const uint32_t guest_frame = memory.U32(G::kFrameCounter);
  REXLOG_INFO("phase1b setup guest={} guest_frame={} mode={} human={},{} fighters={},{} stage={} wins={}",
              G::kName, guest_frame, mode, human1, human2, fight.character[0], fight.character[1],
              memory.U32(G::kOnlineStage), fight.wins_to_beat);
  if (human1 != 1 || human2 != 1) {
    REXLOG_ERROR("phase1b setup failed: expected two human Local Match fighters");
    return false;
  }

  const std::filesystem::path path(Phase1bDirectory());
  GuestSimulation<G> sim(ctx, base, calls, np::FrameKind::kRollbackFrame);
  if constexpr (G::kGuest == np::GuestId::kTitleUpdate023) {
    if (RunSpectatorReplayProbe(sim, path)) return true;
  }
#ifdef SSF2T_GGPO_SYNCTEST
  const int player = REXCVAR_GET(ssf2t_ggpo_loopback_player);
  if (player != 0) {
    const bool eos_bridge = REXCVAR_GET(ssf2t_ggpo_eos_bridge);
    const bool eos_lobby = REXCVAR_GET(ssf2t_ggpo_eos_lobby);
    if (RunLoopbackFight(sim, path, player, REXCVAR_GET(ssf2t_ggpo_loopback_port),
                         REXCVAR_GET(ssf2t_ggpo_loopback_peer_port), eos_bridge, eos_lobby)) {
      if (eos_lobby) REXLOG_INFO("phase4a complete frames={} sessions=2 reopened=1", kPhase1bFrames + 1);
      else if (eos_bridge) REXLOG_INFO("phase3a complete frames={} sessions=1", kPhase1bFrames + 1);
      else REXLOG_INFO("phase2b complete frames={} sessions=2 reopened=1", kPhase1bFrames + 1);
    }
    return true;
  }
#endif
  std::ofstream states(path / "states.bin", std::ios::binary);
  std::ofstream confirmed(path / "confirmed.txt");
#ifdef SSF2T_GGPO_SYNCTEST
  const int depth = REXCVAR_GET(ssf2t_ggpo_synctest_depth);
  if (depth != 0) {
    if (depth != 1 && depth != 6) {
      REXLOG_ERROR("phase2a SyncTest depth must be 1 or 6");
      return true;
    }
    GgpoDiagnostic test(sim, states, confirmed, depth);
    if (test.Run()) {
      states.close();
      confirmed.close();
      if (!states || !confirmed) REXLOG_ERROR("phase2a could not write confirmed snapshots");
      else REXLOG_INFO("phase1b complete frames={} bytes_per_state={}", kPhase1bFrames + 1, test.StateSize());
    }
    return true;
  }
#endif
  std::vector<std::vector<uint8_t>> normal(kPhase1bFrames + 1);
  std::vector<uint32_t> checksums(kPhase1bFrames + 1);
  np::InputWord inputs[np::kPlayers]{};
  for (np::Frame frame = 0; frame <= kPhase1bFrames; ++frame) {
    if (frame > 0) {
      Phase1bInputs(frame, inputs);
      sim.Advance(inputs, false);
    }
    auto& state = normal[frame];
    if (!sim.Save(state)) {
      REXLOG_ERROR("phase1b save failed at frame={}", frame);
      return true;
    }
    checksums[frame] = sim.Checksum();
    const uint64_t hash = np::Fnv1a64(state.data(), state.size());
    RecordPhase1bFrame(states, confirmed, frame, state, hash, checksums[frame], inputs);
  }
  states.close();
  confirmed.close();
  if (!states || !confirmed) {
    REXLOG_ERROR("phase1b output failed");
    return true;
  }

  std::vector<uint8_t> replay;
  for (const np::Frame depth : {1u, 6u}) {
    uint32_t failures = 0;
    uint32_t checksum_failures = 0;
    for (np::Frame target = depth; target <= kPhase1bFrames; ++target) {
      // Start each case at its confirmed tip, then restore the snapshot at the requested depth.
      if (!sim.Load(normal[target]) || !sim.Load(normal[target - depth])) {
        REXLOG_ERROR("phase1b load failed depth={} frame={}", depth, target - depth);
        return true;
      }
      for (np::Frame frame = target - depth + 1; frame <= target; ++frame) {
        Phase1bInputs(frame, inputs);
        sim.Advance(inputs, true);
      }
      if (!sim.Save(replay)) {
        REXLOG_ERROR("phase1b replay save failed depth={} frame={}", depth, target);
        return true;
      }
      const uint32_t checksum = sim.Checksum();
      const auto diff = np::CompareBlobs(normal[target], replay);
      if (checksum != checksums[target]) ++checksum_failures;
      if (diff.equal && checksum == checksums[target]) continue;
      if (failures++ == 0) {
        const size_t offset = diff.first_offset;
        REXLOG_INFO("phase1b rollback first mismatch depth={} frame={} field={} value={:02X}/{:02X} bytes={} "
                    "blob={:016X}/{:016X} guest={:08X}/{:08X}",
                    depth, target, diff.equal ? "guest_checksum" : np::DescribeStateOffset(offset, G::kGlobalsSnapshot),
                    normal[target][offset], replay[offset], diff.differing_bytes, diff.hash_a, diff.hash_b,
                    checksums[target], checksum);
      }
    }
    REXLOG_INFO("phase1b rollback depth={} checked={} failed={} guest_failed={}",
                depth, kPhase1bFrames - depth + 1, failures, checksum_failures);
  }
  if (!sim.Load(normal.back())) {
    REXLOG_ERROR("phase1b final restore failed");
    return true;
  }
  REXLOG_INFO("phase1b complete frames={} bytes_per_state={}", kPhase1bFrames + 1, normal[0].size());
  return true;
}

template <typename G>
void RunDeterminismSample(PPCContext& ctx, uint8_t* base, const GuestCalls& calls, np::Frame frame) {
  GuestSimulation<G> sim(ctx, base, calls);
  np::InputWord current[np::kPlayers];
  np::InputWord previous[np::kPlayers];
  for (uint32_t player = 0; player < np::kPlayers; ++player) {
    current[player] = sim.TableWord(player, np::kInputCurrentOffset);
    previous[player] = sim.TableWord(player, np::kInputPreviousOffset);
  }
  sim.SetPrevious(previous);

  std::vector<uint8_t> a, a_again, speculative, normal, native;
  g_schedule.Taken(frame);
  if (!sim.Save(a)) {
    Log("netplay determinism save failed");
    sim.Step(false);
    return;
  }
  const std::vector<uint8_t> window_start = sim.DiagWindow();
  const np::InputWord inputs[np::kPlayers] = {current[0], current[1]};

  PassTrace trace_speculative, trace_normal, trace_native;
  g_trace = &trace_speculative;
  sim.Advance(inputs, true);
  g_trace = nullptr;
  sim.Save(speculative);
  const uint32_t speculative_checksum = sim.Checksum();
  const std::vector<uint8_t> window_after_first = sim.DiagWindow();

  sim.Load(a);
  sim.Save(a_again);
  const np::BlobDiff roundtrip = np::CompareBlobs(a, a_again);
  const std::vector<uint8_t> window_second_start = sim.DiagWindow();

  g_trace = &trace_normal;
  sim.Advance(inputs, false);
  g_trace = nullptr;
  sim.Save(normal);
  const uint32_t normal_checksum = sim.Checksum();
  const np::BlobDiff resim = np::CompareBlobs(speculative, normal);
  const std::vector<uint8_t> window_after_second = sim.DiagWindow();

  sim.Load(a);
  sim.SetPrevious(previous);
  g_trace = &trace_native;
  sim.Step(false);
  g_trace = nullptr;
  sim.Save(native);
  const np::BlobDiff native_diff = np::CompareBlobs(normal, native, np::kGuestStateSize);

  const bool ok = roundtrip.equal && resim.equal && speculative_checksum == normal_checksum;
  if (!ok) ++g_failures;
  Log(np::FormatCheck(frame, "roundtrip", roundtrip));
  Log(np::FormatCheck(frame, "resim", resim));
  Log(np::FormatCheck(frame, "native", native_diff));
  REXLOG_INFO("netplay frame={} checksum={:08X}/{:08X} inputs={:04X},{:04X}", frame, speculative_checksum,
              normal_checksum, current[0], current[1]);
  if (!ok || !native_diff.equal || g_schedule.taken() == 1) {
    REXLOG_INFO("netplay frame={} arena3F0 A={:02X} B1={:02X} A2={:02X} B2={:02X} B0={:02X}", frame,
                a[kWatchedArenaByte], speculative[kWatchedArenaByte], a_again[kWatchedArenaByte],
                normal[kWatchedArenaByte], native[kWatchedArenaByte]);
    LogInputState(frame, a);
    LogTrace(frame, "B1", trace_speculative);
    LogTrace(frame, "B2", trace_normal);
    LogTrace(frame, "B0", trace_native);
    LogLeak<G>(frame, "leak", window_start, window_second_start);
    LogLeak<G>(frame, "post", window_after_first, window_after_second);
  }
  if (g_schedule.taken() >= kMaxSamples) {
    REXLOG_INFO("netplay determinism samples={} failures={}", g_schedule.taken(), g_failures);
  }
}

template <typename G>
bool CodeMatches(const uint8_t* base) {
  static const bool matches = [base] {
    const bool ok = np::NetplayCodeMatches<G>(base);
    if (!ok) {
      REXLOG_INFO("netplay determinism test off: {} code differs from the analysed image", G::kName);
    }
    return ok;
  }();
  return matches;
}

std::mutex g_lobby_mutex;
np::LobbyMux* g_lobby = nullptr;

np::LobbyHold g_lobby_hold;

void PublishLobby(np::LobbyMux* mux, uint32_t tag = 0) {
  std::lock_guard<std::mutex> lock(g_lobby_mutex);
  g_lobby = mux;
  if (!mux) {
    g_lobby_hold.Clear();
    return;
  }
  for (const np::LobbyDatagram& held : g_lobby_hold.Take(tag)) mux->SendLobby(held);
}

uint64_t NetplayNowMs() {
  static const auto start = std::chrono::steady_clock::now();
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start)
                      .count());
}

np::PadSample RawPad(uint32_t user, np::InputWord word) {
  np::PadSample sample;
  sample.word = word;
  rex::Runtime* runtime = REX_KERNEL_STATE() ? REX_KERNEL_STATE()->emulator() : nullptr;
  auto* input = runtime ? static_cast<rex::input::InputSystem*>(runtime->input_system()) : nullptr;
  rex::input::X_INPUT_STATE state{};
  if (input && input->GetState(user, &state) == 0) {
    sample.buttons = state.gamepad.buttons;
    sample.stick_x = np::StickDirection(state.gamepad.thumb_lx);
    sample.stick_y = np::StickDirection(state.gamepad.thumb_ly);
  }
  return sample;
}

bool FightActive(const uint8_t* base, uint32_t net_active, uint32_t state_function_addr, uint32_t fight_loop,
                 uint32_t arena_pointer_addr) {
  return base[net_active] == 0 && ssf2t::LoadBE32(base, state_function_addr) == fight_loop &&
         PointerUsable(ssf2t::LoadBE32(base, arena_pointer_addr));
}

// Drives one guest's real two-instance fight: connects, waits for the fight-ready barrier, then hands every
// simulated frame to the existing Session/RollbackCore. Off by default; a wrong peer address or a bind failure
// just logs and leaves gameplay untouched (fails closed, like the determinism gate's fingerprint check).
template <typename G>
class FightRuntime {
 public:
  static FightRuntime& Instance() {
    static FightRuntime instance;
    return instance;
  }

  void PumpNetwork(PPCContext& ctx, uint64_t now_ms, uint8_t* base) {
    EnsureStarted(now_ms);
    if (session_) {
      EndFightOutsideFightLoop(base, now_ms);
      PunchIfWaiting(now_ms);
      session_->Poll(now_ms);
      LogGameState(base);
      LogPreFight(base);
    }
    LogTransitions();
    // Hello can be refused while still in the lobby, before Takeover runs.
    // Retire that assignment and show the same explicit refusal as at the
    // fight barrier instead of leaving a lobby that can never start.
    if (session_ && online_driven_ && session_->state() == np::SessionState::kRejected) {
      const auto reason = session_->reject_reason();
      AbortOnlineFight(ctx, base, now_ms,
                       reason == np::RejectReason::kBuildMismatch ? "build_mismatch" : "handshake_rejected",
                       reason == np::RejectReason::kBuildMismatch ? "Incompatible online builds. Update both games."
                       : reason == np::RejectReason::kGuestMismatch ? "The game title updates do not match."
                                                                  : "The lobby is no longer available.");
    }
    ReportLink();
  }

  bool PlayerMatchFight(const uint8_t* base) const {
    return session_ && online_driven_ && base[G::kGameMode] == kOnlineGameMode;
  }

  // The fight reached its result under rollback with the peer still there: the session is up, GGPO saw no
  // disconnect, and the two simulations agreed at every compared checksum.
  bool FinishedNormally(const uint8_t* base) const {
    if (!PlayerMatchFight(base)) return false;
    const np::SessionState state = session_->state();
    if (state != np::SessionState::kRunning && state != np::SessionState::kConnected) return false;
#ifdef SSF2T_GGPO_SYNCTEST
    if (ggpo_fight_ && !ggpo_fight_->ResultReady()) return false;
#endif
    return true;
  }

#ifdef SSF2T_GGPO_SYNCTEST
  bool OwnsGgpoInputRepeat(const uint8_t* base) const {
    return PlayerMatchFight(base) && phase_ != FightPhase::kIdle && EosGgpoPort("SSF2T_EOS_GGPO_PORT");
  }
#endif

  // The game's own NetSync start: the point both consoles started their rollback from (in a Player Match, the
  // character select's init, so the remote player's selections reach this console).
  void FightInitReached() {
    if (phase_ != FightPhase::kIdle) return;
    EnterPhase(FightPhase::kBarrier);
    agreement_started_ms_ = NetplayNowMs();
    LockSecrets();
  }

  // From NetSync start on the rollback core runs every simulated frame through the game's step command, which already
  // does the frame tail's simulation work; the tail must not run it again once per real frame, held or stalled.
  bool OwnsFrameTail(const uint8_t* base) const {
    if (!session_ || !LocalFightActive(base)) return false;
    return phase_ != FightPhase::kIdle || session_->state() == np::SessionState::kRunning;
  }

  void LogFrameTail(bool owns, bool in_pump) {
    if (!owns) return;
    bool& logged = in_pump ? logged_pump_tail_ : logged_tail_override_;
    if (logged) return;
    logged = true;
    REXLOG_INFO("netplay frame_tail net_active_override={} caller={} generation={} guest={}",
                in_pump ? "false" : "true", in_pump ? "frame_pump" : "fight_loop", generation_, G::kName);
  }

  bool Wanted() const {
    StartPlan plan;
    return session_ != nullptr || ResolvePlan(plan);
  }

  // Called from the sim-step hook. True when it fully replaced the normal step this frame.
  bool Takeover(PPCContext& ctx, uint8_t* base, const GuestCalls& calls, uint64_t now_ms) {
    if (!EnsureStarted(now_ms)) return false;

    const bool fight_active = LocalFightActive(base);
    if (online_driven_ && fight_active && !takeover_logged_) {
      takeover_logged_ = true;
      REXLOG_INFO("player_match rollback takeover reachable guest={}", G::kName);
    }
    session_->SetLocalReady(fight_active, now_ms);
    LogTransitions();
    if (!fight_active) {
      ResetFight();
      return false;
    }
    if (session_->state() != np::SessionState::kRunning) {
#ifdef SSF2T_GGPO_SYNCTEST
      if (ggpo_fight_) ResetFight();
#endif
      return BeginWhenBothReady(ctx, base, calls, now_ms);
    }
    if (!live_sim_) live_sim_ = MakeSimulation(ctx, base, calls);
    const np::InputWord local_sample =
        online_driven_ ? OnlineLocalInput(base)
                       : live_sim_->TableWord(uint32_t(session_->local_player()), np::kInputCurrentOffset);
    const uint32_t rollbacks_before = session_->core() ? session_->core()->stats().rollbacks : 0;
    const np::TickStatus status =
#ifdef SSF2T_GGPO_SYNCTEST
        ggpo_fight_ ? ggpo_fight_->Step(local_sample, *session_) :
#endif
        session_->RunFrame(local_sample, now_ms);
    if (session_->core()) {
      fight_stats_ = session_->core()->stats();
      if (fight_stats_.rollbacks != rollbacks_before) {
        REXLOG_INFO("netplay rollback to={} depth={}", session_->core()->confirmed_frame(),
                    fight_stats_.max_depth);
      }
    }
    ObserveFight(base);
    if (RejectInvalidSelection(base))
      return AbortOnlineFight(ctx, base, now_ms, "invalid_selection",
                              "A selected fighter is unavailable to one of the players.");
    LogTransitions();
    if (status == np::TickStatus::kFault) {
      REXLOG_INFO("netplay fault frame={}", session_->core() ? session_->core()->current_frame() : 0);
#ifdef SSF2T_GGPO_SYNCTEST
      if (online_driven_ && ggpo_fight_ && ggpo_fight_->Disconnected())
        return AbortOnlineFight(ctx, base, now_ms, "peer_disconnected", "The other player disconnected.");
#endif
      if (online_driven_)
        return AbortOnlineFight(ctx, base, now_ms, "fault", "The match lost synchronization. Please join a new match.");
      Shutdown(now_ms, "fault");
      return false;
    }
    return true;
  }

 private:
  // kBarrier: the game's NetSync start passed. kAgreement: frame 0 is offered and the peers agree on its setup and
  // state. kRefused: they could not; the fight holds until it is left. kRollback: the rollback core runs the fight.
  enum class FightPhase { kIdle, kBarrier, kAgreement, kRefused, kRollback };

  static const char* PhaseName(FightPhase phase) {
    switch (phase) {
      case FightPhase::kBarrier: return "barrier";
      case FightPhase::kAgreement: return "agreement";
      case FightPhase::kRefused: return "refused";
      case FightPhase::kRollback: return "rollback";
      default: return "idle";
    }
  }

  void EnterPhase(FightPhase phase) {
    if (phase == phase_) return;
    REXLOG_INFO("netplay fight phase={} was={} generation={} fight={} guest={}", PhaseName(phase),
                PhaseName(phase_), generation_, session_ ? session_->fight_index() : 0, G::kName);
    phase_ = phase;
  }

  struct StartPlan {
    bool host = false;
    bool online = false;
    bool relay = false;
    uint32_t generation = 0;
    ssf2t::netplay::Endpoint peer{};
    bool bad_address = false;
    std::string raw_peer_address;  // only for the bad_peer_address log; empty for the dev-cvar role
  };

#ifdef SSF2T_GGPO_SYNCTEST
  // The profile this PC offers when it hosts. SSF2T_NET_PROFILE until the game menu sets it; read once.
  static const np::NetProfile& HostNetProfile() {
    static const np::NetProfile& profile = [] () -> const np::NetProfile& {
      const char* name = std::getenv("SSF2T_NET_PROFILE");
      if (!name || !*name) return np::kDefaultNetProfile;
      if (const np::NetProfile* chosen = np::NetProfileByName(name)) return *chosen;
      REXLOG_WARN("netplay unknown SSF2T_NET_PROFILE; using {}", np::kDefaultNetProfile.name);
      return np::kDefaultNetProfile;
    }();
    return profile;
  }
#endif

  static const char* OnlineGuestName() {
    return G::kGuest == np::GuestId::kTitleUpdate023 ? ssf2t::online::kGuestTu023 : ssf2t::online::kGuestBase013;
  }

  // The lobby's hand-off wins over the developer role, which may still be set from earlier tests.
  static bool ResolvePlan(StartPlan& plan) {
    if (const auto assignment = ssf2t::Online().Assignment(); assignment && assignment->guest == OnlineGuestName()) {
      plan = {};
      plan.online = true;
      plan.host = assignment->host;
      plan.relay = assignment->relay;
      plan.generation = assignment->generation;
      uint32_t address = 0;
      const bool usable = np::UsableAddress(np::ParsePeerAddress(assignment->peer_ip, address));
      plan.bad_address = !plan.host && !usable;
      plan.raw_peer_address = assignment->peer_ip;
      plan.peer = ssf2t::netplay::Endpoint{usable ? address : 0, assignment->peer_port};
      return true;
    }
    const std::string role = REXCVAR_GET(ssf2t_netplay_role);
    if (!ssf2t::NetplayTestRole(role)) return false;
    plan = {};
    plan.host = role == ssf2t::kNetplayRoleHost;
    if (!plan.host) {
      uint32_t address = 0;
      plan.bad_address = !ssf2t::netplay::ParseIPv4(REXCVAR_GET(ssf2t_netplay_peer_address), address);
      plan.peer = ssf2t::netplay::Endpoint{address, ssf2t::kNetplayHostPort};
    }
    return true;
  }

  bool EnsureStarted(uint64_t now_ms) {
    StartPlan plan;
    const bool wanted = ResolvePlan(plan);
    if (session_ && online_driven_ && plan.online && plan.generation != generation_) {
      Shutdown(now_ms, "new_match");
      retry_at_ms_ = now_ms;
    }
    if (session_ && online_driven_ && wanted && plan.online && plan.generation == generation_) {
      const auto ended = ssf2t::Online().AssignmentEndReason(generation_);
      if (!ended.empty()) {
        const char* reason = ended == "left" ? "voluntary_leave" : ended == "closed" ? "session_closed"
                                             : "peer_disconnected";
        REXLOG_INFO("netplay disconnect reason={} source=eos_membership", reason);
        // Preserve host room membership before publishing the link-down edge.
        ssf2t::Online().LeaveMatch(plan.host);
        ssf2t::EndMatchInput(reason);
        Shutdown(now_ms, reason);
        return false;
      }
    }
    if (session_) {
      const bool unfinished = session_->state() != np::SessionState::kRunning;
      if (!wanted && (!online_driven_ || unfinished)) {
        Shutdown(now_ms, "match_ended");
        return false;
      }
      const np::SessionState state = session_->state();
      if (online_driven_ && wanted && (state == np::SessionState::kTimedOut || state == np::SessionState::kClosed)) {
        // End the old fight. The EOS bridge can keep a Casual host's room for another opponent.
        if (peer_seen_) {
          REXLOG_INFO("player_match disconnect cleanup reason={} rollback=stopped lobby_mux=closed "
                      "socket=closed handoff=cleared guest={}",
                      session_->disconnect_reason(), G::kName);
          ssf2t::Online().LeaveMatch(plan.host);
          ssf2t::EndMatchInput(session_->disconnect_reason());
        }
        Shutdown(now_ms, session_->disconnect_reason());
        return false;
      }
      return true;
    }
    if (!wanted || now_ms < retry_at_ms_ || (faulted_ && !plan.online)) return false;
    if (plan.bad_address) {
      REXLOG_INFO("netplay join failed reason=bad_peer_address raw_address={}", plan.raw_peer_address);
      if (plan.online) {
        if (!bad_address_since_ms_ || plan.generation != bad_address_generation_) {
          bad_address_since_ms_ = now_ms;
          bad_address_generation_ = plan.generation;
        }
        if (now_ms - bad_address_since_ms_ >= kBadAddressGiveUpMs) {
          // The match is stuck: leaving is what lets Invite Player work again instead of refusing with no_player_match.
          REXLOG_INFO("netplay give up reason=bad_peer_address generation={} guest={}", plan.generation,
                      G::kName);
          ssf2t::Online().LeaveMatch();
          bad_address_since_ms_ = 0;
        }
      }
      Fault(plan, now_ms);
      return false;
    }
    bad_address_since_ms_ = 0;
    const uint16_t local_port = plan.host ? ssf2t::kNetplayHostPort : ssf2t::kNetplayJoinPort;
    np::OnlineGameSocket& shared = ssf2t::GameSocket();
    // An online match must play on the socket its endpoint was learned and proven on: another one is another NAT
    // mapping, which the peer was never told about.
    if (plan.online || (shared.is_open() && shared.bound_port() == local_port)) {
      if (!shared.is_open()) {
        REXLOG_INFO("netplay bind failed reason=online_socket_unbound");
        Fault(plan, now_ms);
        return false;
      }
      transport_ = &shared;
      REXLOG_INFO("netplay socket shared port={}", shared.bound_port());
    } else {
      own_transport_ = std::make_unique<ssf2t::netplay::UdpTransport>();
      if (!own_transport_->Open(local_port, false)) {
        REXLOG_INFO("netplay bind failed port={}", local_port);
        own_transport_.reset();
        Fault(plan, now_ms);
        return false;
      }
      transport_ = own_transport_.get();
    }
    ssf2t::netplay::SessionConfig config;
    config.role = plan.host ? ssf2t::netplay::Role::kHost : ssf2t::netplay::Role::kJoin;
    config.guest = G::kGuest;
    config.compatibility_log = [](bool received, np::GuestId guest, uint16_t build, uint16_t local) {
      REXLOG_INFO("netplay compat {} guest={} build={} local={} protocol={} core={}",
                  received ? "rx" : "tx", unsigned(guest), build, local, unsigned(np::kProtocolVersion), SSF2T_PORT_VERSION);
    };
    config.peer = plan.peer;
    config.session_id = ssf2t::netplay::MatchSessionId(plan.generation, now_ms);
    config.nonce = uint32_t(now_ms) ^ 0x9E3779B9u;
    config.verify_frame_zero = true;
#ifdef SSF2T_GGPO_SYNCTEST
    config.external_rollback = plan.online && EosGgpoPort("SSF2T_EOS_GGPO_PORT") != 0;
#ifdef SSF2T_GGPO_SYNCTEST
    if (config.external_rollback && plan.host) config.input_delay = HostNetProfile().input_delay;
#endif
#endif
    mux_ = std::make_unique<np::LobbyMux>(*transport_);
    session_ = std::make_unique<ssf2t::netplay::Session>(config, *mux_);
    if (plan.online) {
      if (const auto route = ssf2t::RouteFor(ssf2t::Online().Peer())) {
        mux_->SetRoute(route->tag, plan.peer);
        PublishLobby(mux_.get(), route->tag);
        REXLOG_INFO("player_match lobby transport begin tag={:08X} peer_port={}", route->tag, plan.peer.port);
      }
    }
    session_->Start(now_ms);
    online_driven_ = plan.online;
    generation_ = plan.generation;
    // A relayed match has no NAT mapping to keep open.
    punch_peer_ = plan.online && plan.host && !plan.relay ? plan.peer : ssf2t::netplay::Endpoint{};
    if (plan.online) {
      REXLOG_INFO("online session handoff role={} transport={} guest={}", plan.host ? "host" : "join",
                  plan.relay ? "relay" : "direct", G::kName);
    }
    REXLOG_INFO("netplay session started role={} generation={} guest={}", plan.host ? "host" : "join",
                generation_, G::kName);
    return true;
  }

  std::unique_ptr<np::GuestSimulation<G>> MakeSimulation(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
    auto simulation_calls = calls;
#ifdef SSF2T_GGPO_SYNCTEST
    if (online_driven_ && EosGgpoPort("SSF2T_EOS_GGPO_PORT")) {
      if constexpr (G::kGuest == np::GuestId::kBase013)
        simulation_calls.input_repeat = __imp__base013_sub_823D32F0;
      else
        simulation_calls.input_repeat = __imp__tu023_sub_823D3968;
    }
#endif
    return std::make_unique<np::GuestSimulation<G>>(ctx, base, simulation_calls, np::FrameKind::kRollbackFrame);
  }

  // From the select's init on, both peers hold the same secret characters and the same empty host selection, so the
  // rollback replays every move of the select identically.
  void LockSecrets() {
    locked_secrets_ = ssf2t::Online().SecretEffective();
    selection_checked_ = false;
    ssf2t::LockOnlineSecrets(locked_secrets_);
    ssf2t::character::ResetOnlineSelectState();
    REXLOG_INFO("online secret-cap locked akuma={} evil={} generation={} fight={} guest={}", locked_secrets_.akuma ? 1 : 0,
                locked_secrets_.evil_ryu ? 1 : 0, generation_, session_ ? session_->fight_index() : 0, G::kName);
  }

  void ResetFight(bool reached_results = false) {
#ifdef SSF2T_GGPO_SYNCTEST
    if (ggpo_fight_ && fight_reporter_.active()) {
      const char* ranked = std::getenv("SSF2T_EOS_RANKED_MENU");
      const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL");
      const bool send_ranked = !casual_duel_ && !tournament_fight_ && ((ranked && *ranked == '1') || ssf2t::EosRankedMenuDirectory());
      if ((casual_duel_ || tournament_fight_ || send_ranked) && directory && *directory && !ranked_lobby_.empty()) {
        const auto result = ssf2t::online::ResultOf(last_snapshot_);
        const bool valid = reached_results && identity_ready_ && ggpo_fight_->ResultReady();
        const char winner = ggpo_fight_->Desynced() ? '4' : !valid ? '0' : result == ssf2t::online::FightResult::kPlayer1 ? '1' :
                                          result == ssf2t::online::FightResult::kPlayer2 ? '2' :
                                          result == ssf2t::online::FightResult::kDraw ? '3' : '0';
        const auto channel = casual_duel_ ? "casual-duel-result" : tournament_fight_ ? "tournament-fight" : "ranked-fight";
        auto& sequence = casual_duel_ ? casual_duel_sequence_ : tournament_fight_ ? tournament_sequence_ : ranked_sequence_;
        if (!ssf2t::online::EosMenuMailbox(directory).Send(channel, ranked_lobby_ + ' ' + winner, sequence))
          REXLOG_ERROR("EOS {} result mailbox failure", channel);
      }
    }
    if (!native_stream_.empty()) {
      const char* dir = std::getenv("SSF2T_EOS_MENU_CONTROL");
      if (dir && *dir) ssf2t::online::EosMenuMailbox(dir).Send(
          "vdp-fight", ranked_lobby_ + '-' + native_stream_, native_announcements_);
      native_stream_.clear();
    }
    ranked_lobby_.clear();
    tournament_fight_ = false;
    casual_duel_ = false;
    ggpo_fight_.reset();
#else
    (void)reached_results;
#endif
    live_sim_.reset();
    agreement_started_ms_ = 0;
    EnterPhase(FightPhase::kIdle);
    locked_secrets_ = {};
    selection_checked_ = false;
    ssf2t::UnlockOnlineSecrets();
    FinishFightReport();
    logged_tail_override_ = false;
    logged_pump_tail_ = false;
    logged_modes_ = {};
    presentation_logged_ = false;
  }

  // Frame 0 must be the same state on both peers: the fight runs natively only up to NetSync start, then holds without
  // stepping (and without the frame tail's simulation work) while the peers agree, however long each side waits for
  // the other. Their setup words must be equal; their states may differ only by what each one's previous fight left
  // behind, which the joiner then takes from the host. Anything else holds the fight for good: a rollback session
  // started from it would only desync.
  bool BeginWhenBothReady(PPCContext& ctx, uint8_t* base, const GuestCalls& calls, uint64_t now_ms) {
    if (online_driven_ && phase_ == FightPhase::kIdle) return false;
    if (online_driven_ && agreement_started_ms_ && now_ms - agreement_started_ms_ >= kFightAgreementTimeoutMs)
      return AbortOnlineFight(ctx, base, now_ms, "fight_start_timeout", "The opponent did not finish connecting.");
    const np::SessionState state = session_->state();
    if (online_driven_ && state == np::SessionState::kRejected) {
      switch (session_->reject_reason()) {
        case np::RejectReason::kBuildMismatch:
          return AbortOnlineFight(ctx, base, now_ms, "build_mismatch", "Incompatible online builds. Update both games.");
        case np::RejectReason::kGuestMismatch:
          return AbortOnlineFight(ctx, base, now_ms, "guest_mismatch", "The game title updates do not match.");
        default:
          return AbortOnlineFight(ctx, base, now_ms, "busy", "The lobby is no longer available.");
      }
    }
    if (online_driven_ && state == np::SessionState::kTimedOut)
      return AbortOnlineFight(ctx, base, now_ms, "timeout", "The opponent did not finish connecting.");
    if (online_driven_ && state == np::SessionState::kClosed)
      return AbortOnlineFight(ctx, base, now_ms, "peer_left", "The opponent disconnected.");
    if (!session_->ReadyToBeginFight()) {
      return state == np::SessionState::kWaiting || state == np::SessionState::kConnecting ||
             state == np::SessionState::kConnected;
    }
    if (phase_ == FightPhase::kIdle || phase_ == FightPhase::kBarrier) OfferFrameZero(ctx, base, calls);
    LogFrameZeroReport();
    if (phase_ == FightPhase::kAgreement && session_->FrameZeroAdoptionReady()) {
      AdoptHostFrameZero();
      LogFrameZeroReport();
    }
    const np::FrameZeroVerdict verdict = session_->frame_zero();
    if (verdict == np::FrameZeroVerdict::kMismatch && phase_ == FightPhase::kAgreement) {
      EnterPhase(FightPhase::kRefused);
      REXLOG_INFO("netplay takeover refused reason={} generation={} fight={} guest={}",
                  np::RefusalName(session_->frame_zero_refusal()), generation_, session_->fight_index(), G::kName);
      if (online_driven_)
        return AbortOnlineFight(ctx, base, now_ms, np::RefusalName(session_->frame_zero_refusal()),
                                "The players could not agree on the fighters or initial match state.");
    }
    if (verdict != np::FrameZeroVerdict::kMatch || phase_ != FightPhase::kAgreement) return true;
    if (!session_->BeginFight(*live_sim_, now_ms)) {
      ResetFight();
      REXLOG_INFO("netplay takeover stopped reason=begin_fight_failed");
      return false;
    }
#ifdef SSF2T_GGPO_SYNCTEST
    const uint16_t ggpo_port = online_driven_ ? EosGgpoPort("SSF2T_EOS_GGPO_PORT") : 0;
    if (ggpo_port) {
      ggpo_fight_ = std::make_unique<np::GgpoLive>(*live_sim_, base, locked_secrets_.Bits(), selection_word_);
      const np::NetProfile* profile = np::NetProfileByDelay(session_->negotiated_input_delay());
      const auto peer = ssf2t::Online().Peer();
      const char* capture = G::kGuest == np::GuestId::kTitleUpdate023 && peer && peer->casual_duel &&
                            ssf2t::DeveloperControlsEnabled() ? std::getenv("SSF2T_SPECTATOR_CAPTURE") : nullptr;
      const bool native_room = peer && peer->host && ssf2t::Online().PlayingPlayerMatchSeats();
      const char* stream = G::kGuest == np::GuestId::kTitleUpdate023 && peer && (peer->casual_duel || native_room) && peer->host ? std::getenv("SSF2T_EOS_MENU_CONTROL") : nullptr;
      auto match = peer ? std::string_view(peer->match) : std::string_view{};
      std::string native_topic;
      if (stream && *stream && native_room) {
        char text[17]{};
        std::snprintf(text, sizeof(text), "%08x%08x", ssf2t::SessionTag(peer->match), native_announcements_);
        native_topic = text;
        match = native_topic;
      }
      if (!profile || !ggpo_fight_->Start(session_->local_player(), ggpo_port,
                                          EosGgpoPort("SSF2T_EOS_GGPO_BRIDGE"), *profile, capture, stream, match)) {
        Shutdown(now_ms, "ggpo_start_failed");
        return false;
      }
      if (peer) {
        if (!native_topic.empty() && ssf2t::online::EosMenuMailbox(stream).Send(
                "vdp-fight", peer->match + '+' + native_topic, native_announcements_))
          native_stream_ = native_topic;
        ranked_lobby_ = peer->match;
        tournament_fight_ = peer->tournament;
        casual_duel_ = peer->casual_duel;
      }
      REXLOG_INFO("EOS GGPO fight started side={}", session_->local_player() + 1);
    }
#endif
    EnterPhase(FightPhase::kRollback);
    fight_stats_ = {};
    const ModeWords modes = ReadModes(base);
    REXLOG_INFO("netplay takeover begin state={:X}/{:X}/{:X}/{:X} generation={} fight={} guest={}",
                modes.mode[0], modes.mode[1], modes.mode[2], modes.mode[3], generation_, session_->fight_index(),
                G::kName);
    if (online_driven_) {
      REXLOG_INFO("player_match rollback takeover guest={}", G::kName);
      LogInputRoute(base);
      ReportFightStart(base);
    }
    return true;
  }

  // The selection is replayed from the peers' inputs, never sent, so an unnegotiated secret character can only appear
  // through a modified peer; both peers see the same fighters and both stop.
  bool RejectInvalidSelection(const uint8_t* base) {
    if (!online_driven_ || phase_ != FightPhase::kRollback || selection_checked_ ||
        !IdentityReady(ReadModes(base))) {
      return false;
    }
    selection_checked_ = true;
    const np::GuestMemory memory{base};
    const ssf2t::online::FightSnapshot snapshot = np::ReadFightSnapshot<G>(memory);
    bool rejected = false;
    for (int side = 0; side < 2; ++side) {
      const ssf2t::character::FighterIdentity requested = ssf2t::character::RequestedIdentity(side);
      const ssf2t::character::SelectionVerdict verdict = ssf2t::character::ValidateSecretSelection(
          snapshot.character[side], requested, locked_secrets_);
      const bool evil = ssf2t::character::ReportsEvilRyu(snapshot.character[side], requested, locked_secrets_.evil_ryu);
      const bool violent =
          ssf2t::character::ReportsViolentKen(snapshot.character[side], requested, locked_secrets_.violent_ken);
      REXLOG_INFO("online fighter side={} base={} variant={}", side + 1,
                  ssf2t::online::CharacterName(snapshot.character[side]),
                  evil      ? "EvilRyu"
                  : violent ? "ViolentKen"
                  : snapshot.character[side] == ssf2t::online::kAkumaCharacter ? "Akuma"
                                                                               : "none");
      if (verdict == ssf2t::character::SelectionVerdict::kAccepted) continue;
      rejected = true;
      REXLOG_INFO("online fighter reject side={} variant={} reason=capability-disabled", side + 1,
                  ssf2t::character::SelectionVerdictName(verdict));
    }
    return rejected;
  }

  bool AbortOnlineFight(PPCContext& ctx, uint8_t* base, uint64_t now_ms, const char* reason, const char* message) {
    // Retire the assignment before resetting the runtime. Otherwise EnsureStarted can reopen this failed handoff.
    ssf2t::Online().LeaveMatch();
    ssf2t::EndMatchInput(reason);
    Shutdown(now_ms, reason);
    PPCContext close = ctx;
    if constexpr (G::kGuest == np::GuestId::kTitleUpdate023) __imp__tu023_sub_823EC0A0(close, base);
    else __imp__base013_sub_823EB9B0(close, base);
    ssf2t::ShowOnlineFightFailure(close, base, G::kGuest == np::GuestId::kTitleUpdate023, message);
    return true;
  }

  bool FightTelemetryReady(const uint8_t* base) {
    if (telemetry_code_ == TelemetryCode::kUnchecked) {
      const bool matches = np::FightTelemetryCodeMatches<G>(np::GuestMemory{base});
      telemetry_code_ = matches ? TelemetryCode::kMatches : TelemetryCode::kDiffers;
      if (!matches) REXLOG_INFO("fight telemetry off reason=code_differs guest={}", G::kName);
    }
    return telemetry_code_ == TelemetryCode::kMatches;
  }

  void ReportFightStart(const uint8_t* base) {
    if (!ssf2t::online::FightReportable(online_driven_, base[G::kGameMode], kOnlineGameMode) ||
        !FightTelemetryReady(base)) {
      return;
    }
    identity_ready_ = false;
    fight_reporter_.Begin(generation_, session_->fight_index());
  }

  void ObserveFight(const uint8_t* base) {
    if (!fight_reporter_.active() || telemetry_code_ != TelemetryCode::kMatches) return;
    last_snapshot_ = np::ReadFightSnapshot<G>(np::GuestMemory{base});
    for (int side = 0; side < 2; ++side) {
      if (ssf2t::character::ReportsEvilRyu(last_snapshot_.character[side], ssf2t::character::RequestedIdentity(side),
                                           locked_secrets_.evil_ryu)) {
        last_snapshot_.character[side] = ssf2t::online::kEvilRyuCharacter;
      } else if (ssf2t::character::ReportsViolentKen(last_snapshot_.character[side],
                                                     ssf2t::character::RequestedIdentity(side),
                                                     locked_secrets_.violent_ken)) {
        last_snapshot_.character[side] = ssf2t::online::kViolentKenCharacter;
      }
    }
    identity_ready_ = identity_ready_ || IdentityReady(ReadModes(base));
    const auto* core = session_->core();
    fight_reporter_.Observe(last_snapshot_, identity_ready_, core ? core->current_frame() : 0,
                            core ? core->confirmed_frame() : 0);
  }

  void FinishFightReport() {
    if (!fight_reporter_.active()) return;
    const uint32_t completions = fight_reporter_.completions();
    fight_reporter_.End(last_snapshot_, identity_ready_);
    identity_ready_ = false;
    const bool completed = fight_reporter_.completions() != completions;
    REXLOG_INFO("fight telemetry end started={} completed={} winner={} wins={}:{} guest={}", fight_reporter_.started(),
                completed, ssf2t::online::FightResultName(fight_reporter_.result()), last_snapshot_.wins[0],
                last_snapshot_.wins[1], G::kName);
  }

  std::optional<uint32_t> selection_word_;

  void OfferFrameZero(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
    EnterPhase(FightPhase::kAgreement);
    live_sim_ = MakeSimulation(ctx, base, calls);
    live_sim_->NeutralInputs();
    if (online_driven_) live_sim_->ClearPreviousFightTrails();
    std::vector<uint8_t> start;
    live_sim_->Save(start);
    std::vector<uint8_t> view = np::FrameZeroView(start);
    std::vector<uint32_t> setup = ReadSetupWords(base);
    selection_word_.reset();
#ifdef SSF2T_GGPO_SYNCTEST
    if constexpr (G::kGuest == np::GuestId::kTitleUpdate023) {
      if (PlayerMatchFight(base) && EosGgpoPort("SSF2T_EOS_GGPO_PORT") &&
          ssf2t::Online().PlayingPlayerMatchSeats()) {
        // The native lobby session is outside the game's rollback save.
        // Keep the host's selection word with this fight only.
        selection_word_ = np::GgpoLive::SelectionWord(base);
        np::AppendSelectionWord(view, *selection_word_);
        setup.push_back(np::kPlayerMatchSelectionTag);
      }
    }
#endif
    REXLOG_INFO("netplay fight start frame=0 generation={} fight={} state {}", generation_,
                session_->fight_index(), np::DescribeStateHashes(view));
    LogSetupWords(setup);
    session_->OfferFrameZero(std::move(view), G::kGlobalsSnapshot, std::move(setup));
  }

  // Through the game's own load command: the same restore every rollback makes.
  void AdoptHostFrameZero() {
    std::vector<uint8_t> blob;
    if (!live_sim_->Save(blob)) return;
    // Preserve the host-only tail of the local save. The wire view has
    // a separate suffix and never aliases the rollback state in memory.
    std::vector<uint8_t> extended;
    if (selection_word_) {
      extended = np::FrameZeroView(blob);
      np::AppendSelectionWord(extended, *selection_word_);
    }
    const std::optional<np::FrameZeroAdoption> adopted = session_->AdoptFrameZero(selection_word_ ? extended : blob);
    if (selection_word_ && adopted) {
      const auto original = np::FrameZeroView(blob);
      for (size_t i = 0; i < original.size(); ++i)
        if (extended[i] != original[i]) blob[i] = extended[i];
      selection_word_ = ssf2t::LoadBE32(extended.data(), np::kSimBlobSize);
    }
    if (!adopted || !live_sim_->Load(blob)) return;
    std::vector<uint8_t> state;
    live_sim_->Save(state);
    std::vector<uint8_t> view = np::FrameZeroView(state);
    if (selection_word_) np::AppendSelectionWord(view, *selection_word_);
    REXLOG_INFO("netplay agree adopted=host blocks={} bytes={} generation={} fight={} state {}",
                adopted->blocks, adopted->bytes, generation_, session_->fight_index(), np::DescribeStateHashes(view));
    session_->ReofferFrameZero(std::move(view));
  }

  std::vector<uint32_t> ReadSetupWords(const uint8_t* base) const {
    np::SetupFields fields;
    fields.mode = base[G::kGameMode];
    const ModeWords modes = ReadModes(base);
    std::copy(std::begin(modes.mode), std::end(modes.mode), fields.phase);
    fields.stage = ssf2t::LoadBE32(base, G::kOnlineStage);
    fields.secrets = locked_secrets_.Bits();
    const bool flag = base[G::kButtonConfigFlag] != 0;
    for (uint32_t slot = 0; slot < 2; ++slot) {
      std::memcpy(fields.buttons[slot], base + np::ButtonConfigAddress<G>(flag, slot), np::kButtonConfigBytes);
    }
    return np::SetupWords(fields);
  }

  void LogSetupWords(const std::vector<uint32_t>& setup) const {
    std::string words;
    char word[48];
    for (size_t i = 0; i < setup.size() && i < np::kSetupWordCount; ++i) {
      std::snprintf(word, sizeof word, " %s=%08X", np::kSetupWordNames[i], setup[i]);
      words += word;
    }
    if (setup.size() > np::kSetupWordCount && setup[np::kSetupWordCount] != np::kPlayerMatchSelectionTag) {
      std::snprintf(word, sizeof word, " %s=%08X", np::kSecretSetupWordName, setup[np::kSetupWordCount]);
      words += word;
    }
    REXLOG_INFO("netplay setup local fight={} generation={} guest={}{}", session_->fight_index(),
                generation_, G::kName, words);
  }

  void LogFrameZeroReport() {
    for (const std::string& line : session_->TakeFrameZeroReport()) Log(line);
  }

  void LogGameState(const uint8_t* base) {
    if (!online_driven_) return;
    const uint32_t state = ssf2t::LoadBE32(base, G::kStateFunction);
    if (state == logged_game_state_) return;
    const char* name = state == G::kFightLoop ? "fight_loop" : state == 0 ? "frontend" : "other";
    REXLOG_INFO("post_fight state={:08X} name={} was={:08X} generation={} guest={}", state, name,
                logged_game_state_, generation_, G::kName);
    logged_game_state_ = state;
  }

  // The sim's phase (the mode words the game's phase tables index); its phase timer and the presentation
  // request a waiting phase sets.
  struct ModeWords {
    uint16_t mode[4] = {};
    uint16_t timer = 0;
    uint8_t request = 0;
    bool operator==(const ModeWords& other) const {
      return std::memcmp(mode, other.mode, sizeof(mode)) == 0;
    }
  };

  static ModeWords ReadModes(const uint8_t* base) {
    ModeWords modes;
    const uint32_t work = ssf2t::LoadBE32(base, G::kFightWork);
    if (!PointerUsable(work)) return modes;
    const uint8_t* fight = ssf2t::GuestHost(base, work);
    for (uint32_t i = 0; i < 4; ++i) modes.mode[i] = ssf2t::LoadBE16(fight, i * 4);
    modes.timer = ssf2t::LoadBE16(fight, kPhaseTimerOffset);
    modes.request = fight[kPresentationRequestOffset];
    return modes;
  }

  static bool IdentityReady(const ModeWords& modes) {
    return modes.mode[1] == kFightMode && modes.mode[2] >= kRoundInitMode;
  }

  void LogPreFight(const uint8_t* base) {
    if (!online_driven_ || presentation_logged_ || !LocalFightActive(base)) return;
    const ModeWords modes = ReadModes(base);
    if (modes == logged_modes_) return;
    logged_modes_ = modes;
    REXLOG_INFO("pre_fight state={:X}/{:X}/{:X}/{:X} timer={} request={} generation={} guest={}",
                modes.mode[0], modes.mode[1], modes.mode[2], modes.mode[3], modes.timer, modes.request, generation_,
                G::kName);
    if (IdentityReady(modes)) {
      presentation_logged_ = true;
      REXLOG_INFO("pre_fight presentation complete state={:X}/{:X}/{:X}/{:X} generation={} guest={}",
                  modes.mode[0], modes.mode[1], modes.mode[2], modes.mode[3], generation_, G::kName);
    }
  }

  // A Player Match assignment never takes over a Local Match fight.
  bool LocalFightActive(const uint8_t* base) const {
    return FightActive(base, G::kNetActive, G::kStateFunction, G::kFightLoop, G::kArenaPointer) &&
           (!online_driven_ || base[G::kGameMode] == kOnlineGameMode);
  }

  // The sim-step hook runs only inside the fight loop, so it never sees a fight end; without this the finished
  // fight's core, frames and snapshots would resume in the next fight.
  void EndFightOutsideFightLoop(const uint8_t* base, uint64_t now_ms) {
    if (!session_->local_ready() || LocalFightActive(base)) {
      frames_outside_fight_ = 0;
      return;
    }
    if (++frames_outside_fight_ < kFightEndFrames) return;
    frames_outside_fight_ = 0;
    REXLOG_INFO("netplay fight left generation={} frame={} guest={}", generation_,
                session_->core() ? session_->core()->current_frame() : 0, G::kName);
    ResetFight(true);
    session_->SetLocalReady(false, now_ms);
  }

  void Fault(const StartPlan& plan, uint64_t now_ms) {
    if (plan.online) retry_at_ms_ = now_ms + kRetryDelayMs;
    else faulted_ = true;
  }

  np::InputWord OnlineLocalInput(const uint8_t* base) {
    const uint32_t user = uint32_t(ssf2t::MatchFightUser(int32_t(ssf2t::LoadBE32(base, G::kActiveUser))));
    const np::InputWord word =
        np::ControllerWord(ssf2t::LoadBE32(base, np::ControllerWordAddress(G::kControllerInputTable, user)));
    if (input_frames_ < np::InputChangeLog::kFrames) {
      const np::PadSample pad = RawPad(user, word);
      if (input_log_.ShouldLog(input_frames_, pad)) {
        REXLOG_INFO("netplay input frame={} user={} buttons={:04X} stick={},{} word={:04X} fight={}",
                    input_frames_, user, pad.buttons, pad.stick_x, pad.stick_y, word, np::DescribeFightBits(word));
      }
      ++input_frames_;
    }
    return word;
  }

  void LogInputRoute(const uint8_t* base) {
    const uint32_t active = ssf2t::LoadBE32(base, G::kActiveUser);
    const uint32_t ui = ssf2t::LoadBE32(base, G::kUiInputPointer);
    const int32_t mask =
        PointerUsable(ui) ? int32_t(ssf2t::LoadBE32(ssf2t::GuestHost(base, ui), ssf2t::kUiControllerMaskOffset)) : 0;
    REXLOG_INFO("netplay input route active_user={} match_input_user={} live_user={} "
                "controller_mask={:#x} local_input_slot={} rollback_player={} fighter_slot={} guest={}",
                int32_t(active), ssf2t::MatchInputUser(), np::LocalInputUser(active), uint32_t(mask),
                ssf2t::MatchFightUser(int32_t(active)), session_->local_player(), session_->local_player(), G::kName);
    input_log_.Reset();
    input_frames_ = 0;
  }

  // The host sends nothing until a joiner's Hello arrives, so a NAT in front of it would drop that Hello. One small
  // datagram toward the joiner opens the way; the session ignores it.
  void PunchIfWaiting(uint64_t now_ms) {
    if (punch_peer_.port == 0 || session_->state() != np::SessionState::kWaiting) return;
    if (now_ms - last_punch_ms_ < kPunchIntervalMs) return;
    last_punch_ms_ = now_ms;
    const uint8_t byte = 0;
    transport_->Send(punch_peer_, &byte, 1);
  }

  void ReportLink() {
    ssf2t::online::NetplayLink link = ssf2t::online::NetplayLink::kNone;
    std::optional<int> rtt;
    if (session_ && online_driven_) {
      switch (session_->state()) {
        case np::SessionState::kWaiting:
        case np::SessionState::kConnecting: link = ssf2t::online::NetplayLink::kConnecting; break;
        case np::SessionState::kConnected: link = ssf2t::online::NetplayLink::kConnected; break;
        case np::SessionState::kRunning: link = ssf2t::online::NetplayLink::kFighting; break;
        default: break;
      }
      if (const auto measured = session_->rtt_ms()) rtt = int(*measured);
    }
    if (rtt && !rtt_logged_) REXLOG_INFO("netplay rtt measured={}ms", *rtt);
    rtt_logged_ = rtt.has_value();
    if (link == ssf2t::online::NetplayLink::kNone && !reported_) return;
    ssf2t::Online().SetNetplayLink(link, rtt);
    reported_ = link != ssf2t::online::NetplayLink::kNone;
  }

  void Shutdown(uint64_t now_ms, const char* reason) {
    if (session_) {
      REXLOG_INFO("netplay match cleanup generation={} reason={} frame={} rollback=reset guest={}",
                  generation_, reason, session_->core() ? session_->core()->current_frame() : 0, G::kName);
    }
    // Stop while the mux/socket still exist. Uses the existing Bye packet.
    if (session_ && std::string_view(reason) == "match_ended") session_->Stop(now_ms);
    online_driven_ = false;
    generation_ = 0;
    frames_outside_fight_ = 0;
    ResetFight();
    takeover_logged_ = false;
    punch_peer_ = {};
    retry_at_ms_ = now_ms + kRetryDelayMs;
    bad_address_since_ms_ = 0;
    logged_game_state_ = 0;
    PublishLobby(nullptr);
    session_.reset();
    mux_.reset();
    transport_ = nullptr;
    own_transport_.reset();
    logged_state_ = np::SessionState::kIdle;
    logged_local_ready_ = false;
    logged_remote_ready_ = false;
    peer_seen_ = false;
    input_frames_ = np::InputChangeLog::kFrames;
  }

  void LogTransitions() {
    if (!session_) return;
    const np::SessionState state = session_->state();
    if (state == np::SessionState::kConnected || state == np::SessionState::kRunning) peer_seen_ = true;
    if (state != logged_state_) {
      if (state == np::SessionState::kConnected && logged_state_ != np::SessionState::kRunning) {
        REXLOG_INFO("netplay connected role={} guest={} player={}",
                    session_->local_player() == 0 ? "host" : "join", G::kName, session_->local_player());
      } else if (state == np::SessionState::kRunning) {
        REXLOG_INFO("netplay takeover started player={}", session_->local_player());
      } else if (logged_state_ == np::SessionState::kRunning && state == np::SessionState::kConnected) {
        REXLOG_INFO("netplay takeover stopped reason=fight_ended checksums={} mismatches={}",
                    fight_stats_.checksums, fight_stats_.mismatches);
      } else if (state == np::SessionState::kTimedOut || state == np::SessionState::kClosed ||
                state == np::SessionState::kRejected) {
        REXLOG_INFO("netplay disconnect reason={}",
                    session_->disconnect_reason());
      }
      logged_state_ = state;
    }
    if (session_->local_ready() != logged_local_ready_) {
      logged_local_ready_ = session_->local_ready();
      REXLOG_INFO("netplay local ready={}", logged_local_ready_);
    }
    if (session_->remote_ready() != logged_remote_ready_) {
      logged_remote_ready_ = session_->remote_ready();
      REXLOG_INFO("netplay remote ready={}", logged_remote_ready_);
    }
    if (session_->core() && session_->core()->desync() && !desync_logged_) {
      const np::Desync& d = *session_->core()->desync();
      REXLOG_INFO("netplay desync frame={} local={:08X} remote={:08X}", d.frame, d.local, d.remote);
      desync_logged_ = true;
    }
    if (session_->core()) {
      const np::Frame confirmed = session_->core()->confirmed_frame();
      if (confirmed / kConfirmedLogInterval != logged_confirmed_ / kConfirmedLogInterval) {
        REXLOG_INFO("netplay confirmed frame={}", confirmed);
      }
      logged_confirmed_ = confirmed;
    } else {
      desync_logged_ = false;
      logged_confirmed_ = 0;
    }
  }

  static constexpr np::Frame kConfirmedLogInterval = 300;
  static constexpr uint8_t kOnlineGameMode = 3;
  static constexpr uint64_t kRetryDelayMs = 2000;
  static constexpr uint64_t kFightAgreementTimeoutMs = 20000;
  // Long enough for the STUN-measured public_ip to reach the Worker and come back in a corrected match.peer.
  static constexpr uint64_t kBadAddressGiveUpMs = 10000;
  static constexpr uint64_t kPunchIntervalMs = 500;
  static constexpr uint32_t kFightEndFrames = 30;
  static constexpr uint32_t kPhaseTimerOffset = 14;
  static constexpr uint32_t kPresentationRequestOffset = 1639;

  np::Transport* transport_ = nullptr;
  std::unique_ptr<ssf2t::netplay::UdpTransport> own_transport_;  // the developer Netplay Test's, when not shared
  std::unique_ptr<np::LobbyMux> mux_;
#ifdef SSF2T_GGPO_SYNCTEST
  static uint16_t EosGgpoPort(const char* name) {
    const char* value = std::getenv(name);
    return value ? ssf2t::online::EosMenuPort(value) : 0;
  }
  std::unique_ptr<np::GgpoLive> ggpo_fight_;
#endif
  std::unique_ptr<ssf2t::netplay::Session> session_;
  std::unique_ptr<np::GuestSimulation<G>> live_sim_;
  bool faulted_ = false;
  bool online_driven_ = false;
  enum class TelemetryCode { kUnchecked, kMatches, kDiffers };
  TelemetryCode telemetry_code_ = TelemetryCode::kUnchecked;
  ssf2t::online::FightSnapshot last_snapshot_;
  bool identity_ready_ = false;
  ssf2t::online::SecretSet locked_secrets_;
  bool selection_checked_ = false;
  ssf2t::online::FightReporter fight_reporter_{
      [](const ssf2t::online::FightReport& report) { return ssf2t::Online().ReportFight(report); }};
#ifdef SSF2T_GGPO_SYNCTEST
  unsigned ranked_sequence_ = 1;
  unsigned tournament_sequence_ = 1;
  bool tournament_fight_ = false;
  bool casual_duel_ = false;
  unsigned casual_duel_sequence_ = 1;
  unsigned native_announcements_ = 1;
  std::string native_stream_;
  std::string ranked_lobby_;
#endif
  uint32_t generation_ = 0;
  uint32_t frames_outside_fight_ = 0;
  FightPhase phase_ = FightPhase::kIdle;
  uint32_t logged_game_state_ = 0;
  bool logged_tail_override_ = false;
  bool logged_pump_tail_ = false;
  ModeWords logged_modes_;
  bool presentation_logged_ = false;
  np::CoreStats fight_stats_;
  bool takeover_logged_ = false;
  bool reported_ = false;
  bool rtt_logged_ = false;
  ssf2t::netplay::Endpoint punch_peer_{};
  uint64_t last_punch_ms_ = 0;
  uint64_t retry_at_ms_ = 0;
  uint64_t agreement_started_ms_ = 0;
  uint64_t bad_address_since_ms_ = 0;
  uint32_t bad_address_generation_ = 0;
  bool desync_logged_ = false;
  np::Frame logged_confirmed_ = 0;
  np::SessionState logged_state_ = np::SessionState::kIdle;
  bool logged_local_ready_ = false;
  bool logged_remote_ready_ = false;
  bool peer_seen_ = false;
  np::InputChangeLog input_log_;
  uint32_t input_frames_ = np::InputChangeLog::kFrames;
};

#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
// Separate from FightRuntime: the viewer never joins the duel or acknowledges
// a GGPO input. The bridge targets only a non-fighter in the current room.
struct PlayerMatchViewer {
  using G = np::TitleUpdate023Netplay;
  using Fight = np::SpectatorPlayback::FightId;
  std::optional<ssf2t::online::EosMenuMailbox> mailbox;
  unsigned targets = 1, blocks = 1;
  std::optional<Fight> target, playing;
  std::optional<np::SpectatorPlayback> replay;
  std::unique_ptr<np::GuestSimulation<G>> sim;
  std::array<uint8_t, np::kInputTableStateBytes> inputs{};
  uint64_t next_poll = 0, progress = 0, awaiting_until = 0;
  uint32_t previous_stage = 0, lobby_seed = 0;
  uint8_t previous_mode = 0, previous_rotation = 0;
  bool ready = false, ended = false, return_to_lobby = false, joined_in_progress = false;

  void Poll(uint64_t now) {
    if (now < next_poll) return;
    next_poll = now + 50;
    if (!mailbox) {
      const char* dir = std::getenv("SSF2T_EOS_MENU_CONTROL");
      if (!dir || !*dir) return;
      mailbox.emplace(dir);
    }
    std::string token;
    for (unsigned n = 0; n < 4 && mailbox->Take("spectator-target", token, targets); ++n) {
      target.reset();
      const auto colon = token.rfind(':');
      if (colon == std::string::npos || !colon || colon > 60) continue;
      uint64_t number = 0;
      const auto end = token.data() + token.size();
      const auto parsed = std::from_chars(token.data() + colon + 1, end, number);
      if (parsed.ec == std::errc{} && parsed.ptr == end && number)
        target = Fight{token.substr(0, colon), number};
    }
    if (playing) {
      if (playing == target && !ended) replay->Poll(*mailbox, blocks);
      return;
    }
    if (!target) {
      replay.reset();
      pending.reset();
      return;
    }
    if (pending != target) {
      pending = target;
      replay.emplace(*target);
    }
    replay->Poll(*mailbox, blocks);
  }

  // The native NetSync hook may already have started the duel when the
  // menu polls the first confirmed block before FightStep does. Both
  // callbacks then belong to the same start, even if the menu wins.
  bool LateEntry(bool from_fight) const {
    return !from_fight && !awaiting_until;
  }

  void Enter(PPCContext& ctx, uint8_t* base, bool already_in_game = false) {
    const uint64_t now = NetplayNowMs();
    Poll(now);
    if (playing || !target || !replay || !replay->InitialBlock() || ssf2t::Online().Peer() ||
        !CodeMatches<G>(base)) return;
    const auto settings = np::PlayerMatchStart::Read(replay->InitialBlock()->start);
    if (!settings) return;
    lobby_seed = settings->lobby_seed;
    return_to_lobby = false;
    joined_in_progress = LateEntry(already_in_game);
    if (!already_in_game && !joined_in_progress)
      REXLOG_INFO("spectator menu received confirmed start after native NetSync");
    playing = target;
    ssf2t::SetSocialSpectating(true);
    progress = now;
    previous_mode = base[G::kGameMode];
    previous_rotation = base[G::kLobbyStageIndex];
    base[G::kLobbyStageIndex] = settings->rotation;
    previous_stage = ssf2t::LoadBE32(base, G::kOnlineStage);
    base[G::kGameMode] = 3;
    ssf2t::StoreBE32(base, G::kOnlineStage, settings->stage);
    if (already_in_game) {
      Barrier();
    } else {
      PPCContext select = ctx;
      __imp__tu023_sub_823EA2D0(select, base);
    }
    REXLOG_INFO("spectator entered Player Match fight={}", playing->number);
  }

  void Barrier() {
    if (ready) return;
    const auto settings = np::PlayerMatchStart::Read(replay->InitialBlock()->start);
    ssf2t::LockOnlineSecrets(ssf2t::online::SecretSet::FromBits(settings->secrets));
    ssf2t::character::ResetOnlineSelectState();
    ready = true;
  }

  bool Prepare(PPCContext& ctx, uint8_t* base, GuestCalls calls) {
    calls.input_repeat = __imp__tu023_sub_823D3968;
    sim = std::make_unique<np::GuestSimulation<G>>(ctx, base, calls, np::FrameKind::kRollbackFrame);
    sim->NeutralInputs();
    sim->ClearPreviousFightTrails();
    const auto* block = replay->InitialBlock();
    std::vector<uint8_t> candidate;
    if (!block || !sim->Save(candidate) ||
        !np::PlayerMatchStart::Reconstruct(block->start, candidate)) return false;
    const auto hash = np::Fnv1a64(candidate.data(), candidate.size());
    if (uint32_t(hash ^ (hash >> 32)) != block->start_checksum) return false;
    return sim->Load(candidate);  // Advance checks the guest readback before input 0.
  }

  void Close(PPCContext& ctx, uint8_t* base, const char* reason) {
    REXLOG_INFO("spectator stopped frame={} reason={}", replay->Frame(), reason);
    PPCContext close = ctx;
    if (!ended) __imp__tu023_sub_823EC0A0(close, base);
    base[G::kGameMode] = previous_mode;
    base[G::kLobbyStageIndex] = previous_rotation;
    ssf2t::StoreBE32(base, G::kOnlineStage, previous_stage);
    ssf2t::UnlockOnlineSecrets();
    sim.reset();
    awaiting_until = 0;
    ready = ended = joined_in_progress = false;
    return_to_lobby = true;
    if (target == playing) target.reset();
    playing.reset();
    ssf2t::SetSocialSpectating(false);
    replay.reset();
    pending.reset();
    g_spectator_owns_tail = false;
  }

  bool Tick(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
    const uint64_t now = NetplayNowMs();
    Poll(now);
    if (playing != target || ended || now - progress > 15000) {
      Close(ctx, base, ended ? "result" : playing != target ? "assignment changed" : "stream timeout");
      return true;
    }
    if (!ready) return false;
    g_spectator_owns_tail = true;
    if (!sim) {
      if (!Prepare(ctx, base, calls)) {
        Close(ctx, base, "frame zero mismatch");
        return true;
      }
      REXLOG_INFO("spectator Player Match frame zero accepted");
    } else {
      std::memcpy(base + G::kInputTable, inputs.data(), inputs.size());
    }
    np::g_new_frame_pace = -1;
    const auto before = replay->Frame();
    const auto tick = replay->Advance(*sim);
    std::memcpy(inputs.data(), base + G::kInputTable, inputs.size());
    if (tick == np::SpectatorPlayback::Tick::kMismatch || ended) {
      if (tick == np::SpectatorPlayback::Tick::kMismatch) {
        REXLOG_ERROR("spectator mismatch frame={} kind={} local={:08X} source={:08X} secrets={}",
                     replay->Frame(), int(replay->FailureKind()), replay->ActualChecksum(),
                     replay->ExpectedChecksum(), ssf2t::ActiveOnlineSecrets().Bits());
        // Explicit developer tracing only. One bounded file per session is
        // replaced on failure; Off and Essential never emit a state dump.
        const char* trace = std::getenv("SSF2T_EOS_GGPO_TRACE");
        const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL");
        const auto& state = replay->FailureState();
        if (replay->FailureKind() == np::SpectatorPlayback::Failure::kChecksum &&
            ssf2t::DetailedLoggingEnabled() && trace && *trace == '1' && directory && *directory &&
            !state.empty() && state.size() <= 1024 * 1024) {
          std::ofstream out(std::filesystem::path(directory) / "spectator-desync.bin", std::ios::binary);
          out.write(reinterpret_cast<const char*>(state.data()), std::streamsize(state.size()));
        }
      }
      Close(ctx, base, ended ? "result" : "checksum or sequence mismatch");
      return true;
    }
    if (replay->Frame() != before) {
      progress = now;
      if (before / 30 != replay->Frame() / 30 && (before < 30 || before / 300 != replay->Frame() / 300))
        REXLOG_INFO("spectator Player Match verified frame={}", replay->Frame() / 30 * 30);
    }
    if (np::g_new_frame_pace < 0)
      ssf2t::StoreBE32(base, G::kPaceCounter, ssf2t::LoadBE32(base, G::kPaceCounter) + 1);
    return true;
  }

  std::optional<Fight> pending;
};

thread_local PlayerMatchViewer g_player_viewer;
#endif

template <typename G>
void FightStep(PPCContext& ctx, uint8_t* base, const GuestCalls& calls) {
  if (np::InRollbackFrame()) {
    calls.step(ctx, base);
    return;
  }
  g_spectator_owns_tail = false;
  struct Completion {
    uint8_t* base; bool live = false;
    ~Completion() { if (live && !std::uncaught_exceptions()) ssf2t::save_states::AfterLiveFrame(base); }
  } completion{base};
  if constexpr (G::kGuest == np::GuestId::kTitleUpdate023) {
    if (CodeMatches<G>(base) && ssf2t::save_states::WantsFrames()) {
      struct Access { PPCContext& ctx; uint8_t* base; const GuestCalls& calls; } access{ctx, base, calls};
      const auto action = ssf2t::save_states::BeforeFrame({base, &access, [](void* opaque, ssf2t::save_states::Digest& digest) {
        auto& a = *static_cast<Access*>(opaque);
        const auto saved = a.ctx;
        GuestSimulation<G> simulation(a.ctx, a.base, a.calls, np::FrameKind::kRollbackFrame);
        static thread_local std::vector<uint8_t> bytes;
        const bool ok = simulation.Save(bytes);
        a.ctx = saved;
        if (ok) { trg::update::Sha256 hash; hash.Update(bytes.data(), bytes.size()); digest = hash.Final(); }
        return ok;
      }, [](void* opaque, uint32_t& owner) {
        auto& a = *static_cast<Access*>(opaque);
        const auto saved = a.ctx;
        __imp__tu023_sub_823D3BC0(a.ctx, a.base);
        const int32_t user = a.ctx.r3.s32;
        a.ctx = saved;
        if (user < -1 || user > 3) return false;
        owner = uint32_t(user + 1);
        return true;
      }, [](void* opaque, std::vector<uint8_t>& state) {
        auto& a = *static_cast<Access*>(opaque);
        const auto saved = a.ctx;
        GuestSimulation<G> simulation(a.ctx, a.base, a.calls, np::FrameKind::kRollbackFrame);
        bool ok = simulation.Save(state);
        if (ok) ok = ssf2t::character::CapturePersistentUltraResources(a.base, state);
        a.ctx = saved;
        return ok;
      }, [](void* opaque, const ssf2t::save_states::Archive& archive) {
        auto& a = *static_cast<Access*>(opaque);
        const auto saved = a.ctx;
        const auto block = ssf2t::LoadBE32(a.base, G::kFighterBlockPointer);
        const auto work = ssf2t::LoadBE32(a.base, G::kFightWork);
        bool ok = np::PointerUsable(block) && np::PointerUsable(work);
        for (auto offset : np::kFighterOffsets)
          ok = ok && *ssf2t::GuestHost(a.base, block + offset + 0x39d) == archive.guest_snapshot[offset + 0x39d];
        ok = ok && ssf2t::LoadBE16(ssf2t::GuestHost(a.base, work + 1152), 0) == archive.metadata.stage;
        GuestSimulation<G> simulation(a.ctx, a.base, a.calls, np::FrameKind::kRollbackFrame);
        std::vector<uint8_t> before, before_full, readback, restored = archive.guest_snapshot;
        if (ok) ok = simulation.Save(before);
        if (ok) { before_full = before; ok = ssf2t::character::CapturePersistentUltraResources(a.base, before_full); }
        if (ok) {
          ok = ssf2t::character::PreparePersistentUltraResources(
              a.base, archive.metadata.character, restored, before.size());
          if (!ok) REXLOG_INFO("Direct state resource preparation refused native={} stored={}", before.size(), archive.guest_snapshot.size());
        }
        if (ok) {
          ok = simulation.Load(restored) && simulation.Save(readback) &&
               ssf2t::character::CapturePersistentUltraResources(a.base, readback) && readback == archive.guest_snapshot;
          if (!ok) {
            const auto count = std::min(readback.size(), archive.guest_snapshot.size());
            size_t at = 0;
            while (at < count && readback[at] == archive.guest_snapshot[at]) ++at;
            REXLOG_INFO("Direct state readback mismatch offset={} actual={} expected={}", at, readback.size(), archive.guest_snapshot.size());
            auto rollback = before_full;
            if (ssf2t::character::PreparePersistentUltraResources(
                    a.base, archive.metadata.character, rollback, before.size())) simulation.Load(rollback);
            else simulation.Load(before);
          }
        }
        if (ok) ssf2t::StoreBE32(a.base, G::kFrameCounter, archive.metadata.frames);
        a.ctx = saved;
        return ok;
      }});
      if (action == ssf2t::save_states::FrameAction::kReplay) {
        calls.step(ctx, base);
        ssf2t::save_states::AfterReplayFrame(base);
        return;
      }
      if (action == ssf2t::save_states::FrameAction::kHold) {
        g_spectator_owns_tail = true;
        ssf2t::StoreBE32(base, G::kPaceCounter, ssf2t::LoadBE32(base, G::kPaceCounter) + 1);
        return;
      }
      completion.live = true;
    }
  }
#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
  if constexpr (G::kGuest == np::GuestId::kTitleUpdate023) {
    if (g_player_viewer.awaiting_until) {
      auto& viewer = g_player_viewer;
      const bool member = ssf2t::Online().WaitingInPlayerMatch();
      if (member) viewer.Enter(ctx, base, true);
      if (!viewer.playing && member && NetplayNowMs() < viewer.awaiting_until) {
        g_spectator_owns_tail = true;
        ssf2t::StoreBE32(base, G::kPaceCounter, ssf2t::LoadBE32(base, G::kPaceCounter) + 1);
        return;
      }
      viewer.awaiting_until = 0;
      if (!viewer.playing) {
        REXLOG_WARN("spectator left before the confirmed start arrived");
        PPCContext close = ctx;
        __imp__tu023_sub_823EC0A0(close, base);
        viewer.return_to_lobby = member;
        return;
      }
    }
    if (g_player_viewer.playing) {
      if (!g_player_viewer.Tick(ctx, base, calls)) calls.step(ctx, base);
      return;
    }
  }
#endif
  ssf2t::FrameStats::Count(&ssf2t::FrameStats::Row::steps);
  ssf2t::FrameStats::Timer step_timer(&ssf2t::FrameStats::Row::sim_us);
  if (CodeMatches<G>(base) && FightRuntime<G>::Instance().Wanted()) {
    // The step counts every game frame it runs in the pace counter (one, or two when Turbo runs an extra frame inside
    // it), and after each turn of the fight loop the frame tail skips drawing to run more steps while that count is
    // behind real time. Under rollback a held tick ran no step, so it read as lateness and every picture then asked for
    // up to three ticks, advancing unevenly. Replayed frames leave the counter as it was (GuestSimulation::Advance),
    // the new frame counts itself, and a held tick adds what the last frame counted. Never write an earlier value back:
    // the game resets the counter when a fight starts. It is outside the rollback snapshot.
    np::g_new_frame_pace = -1;
    if (FightRuntime<G>::Instance().Takeover(ctx, base, calls, NetplayNowMs())) {
      static uint32_t last_frame_pace = 1;  // one guest simulation thread
      if (np::g_new_frame_pace > 0) {
        last_frame_pace = np::g_new_frame_pace;
        ssf2t::FrameStats::Count(&ssf2t::FrameStats::Row::game, np::g_new_frame_pace);
      } else if (np::g_new_frame_pace < 0) {
        ssf2t::StoreBE32(base, G::kPaceCounter, ssf2t::LoadBE32(base, G::kPaceCounter) + last_frame_pace);
      }
      return;
    }
    calls.step(ctx, base);
    return;
  }
  if (DeterminismTestOn() && CodeMatches<G>(base) &&
      FightActive(base, G::kNetActive, G::kStateFunction, G::kFightLoop, G::kArenaPointer)) {
    static const bool spectator_probe = std::getenv("SSF2T_SPECTATOR_CAPTURE") || std::getenv("SSF2T_SPECTATOR_REPLAY") ||
                                        std::getenv("SSF2T_SPECTATOR_STREAM");
    if (Phase1bDirectory() && (G::kGuest == np::GuestId::kBase013 || spectator_probe)) {
      if (RunSpectatorStreamProbe<G>(ctx, base, calls)) return;
      if (!RunPhase1b<G>(ctx, base, calls)) calls.step(ctx, base);
      return;
    }
    const np::Frame frame = ssf2t::LoadBE32(base, G::kFrameCounter);
    if (g_schedule.ShouldSample(frame)) {
      RunDeterminismSample<G>(ctx, base, calls, frame);
      return;
    }
  }
#if defined(__ANDROID__)
  const rex::AndroidTraceSection trace("SSF2T::FightStep");
  // The outer fight loop increments kFrameCounter before calling us. The step
  // itself may execute multiple scheduler passes (8223DDC4..8223DE94). Record
  // guest evidence, rather than treating a host call as one simulation frame.
  const bool diagnose = REXCVAR_GET(ssf2t_android_simulation_diagnostics) && ATrace_isEnabled();
  const uint32_t frame_before = diagnose ? ssf2t::LoadBE32(base, G::kFrameCounter) : 0;
  const uint32_t pace_before = diagnose ? ssf2t::LoadBE32(base, G::kPaceCounter) : 0;
  const uint32_t work = diagnose ? ssf2t::LoadBE32(base, G::kFightWork) : 0;
  const bool work_valid = diagnose && PointerUsable(work);
  // work+28 is a phase byte, not a monotonic simulation clock: 8223BB90
  // decrements it during hitstop. A zero net delta must not be called a no-op.
  // Unique kFrameCounter IDs identify logical guest fight-loop frames.
  const uint8_t tick_before = work_valid ? *ssf2t::GuestHost(base, work + 28) : 0;
#endif
  calls.step(ctx, base);
#if defined(__ANDROID__)
  if (diagnose) {
    const uint32_t frame_after = ssf2t::LoadBE32(base, G::kFrameCounter);
    const uint32_t pace_delta = ssf2t::LoadBE32(base, G::kPaceCounter) - pace_before;
    const uint8_t tick_delta = work_valid
        ? uint8_t(*ssf2t::GuestHost(base, work + 28) - tick_before) : 0;
    char name[128];
    std::snprintf(name, sizeof(name), "SSF2T::StepResult/%u/%u/%u/%u/%u/%u",
                  frame_before, frame_after, pace_delta, unsigned(tick_delta), work,
                  unsigned(work_valid && ssf2t::LoadBE32(base, G::kFightWork) == work));
    const rex::AndroidTraceSection result(name);
  }
#endif
}

// The game's own NetSync would run the fight over its lobby link; in a Player Match RollbackCore owns the fight.
template <typename G>
void NetSyncStart(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
  if (G::kGuest == np::GuestId::kTitleUpdate023 && g_player_viewer.playing) {
    g_player_viewer.Barrier(); return;
  }
  // A spectator present before the fight already reached InGame through
  // TU023. Its former Xbox NetSync cannot receive inputs from GGPO peers.
  if (G::kGuest == np::GuestId::kTitleUpdate023 && base[G::kGameMode] == 3 &&
      ssf2t::Online().WaitingInPlayerMatch()) {
    if (!g_player_viewer.awaiting_until) g_player_viewer.awaiting_until = NetplayNowMs() + 15000;
    REXLOG_INFO("spectator native Player Match waiting for confirmed inputs");
    return;
  }
#endif
  if (FightRuntime<G>::Instance().PlayerMatchFight(base)) {
    FightRuntime<G>::Instance().FightInitReached();
    REXLOG_INFO("player_match original netsync suppressed guest={}", G::kName);
    return;
  }
  original(ctx, base);
}

// The match-over step closes the online fight through the guest's fight close, which reads a fight state still set
// as a lost connection (warning 20). Under rollback the game's NetSync never runs and the fight state stays set to
// the end, so every normal end raised that warning on both peers. A fight the rollback session finished with the
// peer connected is closed as ended: the same teardown, without the lost-connection warning. Every other close (a
// real disconnect, another caller) is the original's.
bool g_closing_finished_fight = false;

template <typename G>
void OnlineFightClose(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
  if (G::kGuest == np::GuestId::kTitleUpdate023 && g_player_viewer.playing) {
    g_player_viewer.ended = true; original(ctx, base); return;
  }
#endif
  const bool finished = uint32_t(ctx.lr) == G::kMatchOverCloseReturn &&
                        ssf2t::LoadBE32(base, G::kStateFunction) != 0 &&
                        FightRuntime<G>::Instance().FinishedNormally(base);
  if (finished) REXLOG_INFO("player_match fight closed as finished guest={}", G::kName);
  g_closing_finished_fight = finished;
  original(ctx, base);
  g_closing_finished_fight = false;
}

// Only the fight loop's own frame tail is answered: elsewhere (the random generator, the effects gate, the frame
// pump) NetSync stays off.
template <typename G>
void NetActiveQuery(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  if (uint32_t(ctx.lr) == np::FrameTailNetCheckReturn<G>() && CodeMatches<G>(base)) {
    FightRuntime<G>& runtime = FightRuntime<G>::Instance();
    // The replay step already runs the simulation tail. The outer frame pump
    // must keep drawing without running that work a second time.
    const bool spectator = g_spectator_owns_tail && G::kGuest == np::GuestId::kTitleUpdate023;
    const bool owns = spectator || runtime.OwnsFrameTail(base);
    runtime.LogFrameTail(owns, np::InFramePump());
    if (np::AnswerFrameTailNetActive<G>(uint32_t(ctx.lr), np::InFramePump(), owns)) {
      ctx.r3.u64 = 1;
      return;
    }
  }
  original(ctx, base);
}

void FramePump(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  ++np::g_frame_pump_depth;
  original(ctx, base);
  --np::g_frame_pump_depth;
}

// Developer evidence for the fade tick (SSF2T_FADE_TRACE=1): guest frame, executed path and the live arena+0x666 byte
// before and after the tick. Reads only; it never writes guest memory.
bool FadeTraceOn() {
  static const bool on = [] {
    const char* value = std::getenv("SSF2T_FADE_TRACE");
    return value && *value == '1';
  }();
  return on;
}

uint8_t LiveFadeFlag(const uint8_t* base) {
  const uint32_t arena = ssf2t::LoadBE32(base, np::Base013Netplay::kArenaPointer);
  return PointerUsable(arena) ? *ssf2t::GuestHost(base, arena + 0x666) : uint8_t(0xEE);
}

void LogFadePath(const uint8_t* base, const char* path, uint8_t before, uint8_t after) {
  REXLOG_INFO("fade-trace frame={} path={} fade_active={} arena+0x666 before={:02X} after={:02X}",
              np::g_trace_frame, path, unsigned(base[np::Base013Netplay::kFadeActive]),
              unsigned(before), unsigned(after));
}

// Ring diagnostic (SSF2T_EOS_RANKED_TRACE=ring): read-only log of the gate decision and of every rand step.
char RandTraceMode() { return !np::InRollbackFrame() ? 'O' : np::SuppressEffects() ? 'P' : 'N'; }

void RecordGate(char kind, uint32_t caller, bool blocked, uint32_t result) {
  np::RandTrace& trace = np::RandTrace::Instance();
  if (!trace.enabled() || !np::InRollbackFrame()) return;
  np::RandEvent event;
  event.frame = np::g_trace_frame;
  event.kind = kind;
  event.mode = RandTraceMode();
  event.flag = blocked ? 1 : 0;
  event.caller = caller;
  event.result = result;
  trace.Record(event);
}

void EffectsGate(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  if (g_trace != nullptr) ++g_trace->gate_queries;
  const uint32_t caller = uint32_t(ctx.lr);
  if (np::SuppressEffects()) {
    ctx.r3.u64 = 0;
    RecordGate('G', caller, true, 0);
    return;
  }
  original(ctx, base);
  RecordGate('G', caller, false, ctx.r3.u32);
}

void TraceRand(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  if (g_trace != nullptr) {
    if (g_trace->rand_calls < kTraceCallers) g_trace->rand_callers[g_trace->rand_calls] = uint32_t(ctx.lr);
    ++g_trace->rand_calls;
  }
  np::RandTrace& trace = np::RandTrace::Instance();
  if (!trace.enabled()) {
    original(ctx, base);
    return;
  }
  constexpr uint32_t kRng = np::Base013Netplay::kRngState;
  np::RandEvent event;
  event.frame = np::g_trace_frame;
  event.kind = 'R';
  event.mode = RandTraceMode();
  event.caller = uint32_t(ctx.lr);
  event.idx_before = ssf2t::LoadBE32(base, kRng + 0x80);
  event.hash_before = np::RngBlockHash(ssf2t::GuestHost(base, kRng), np::kRngStateBytes);
  original(ctx, base);
  event.idx_after = ssf2t::LoadBE32(base, kRng + 0x80);
  event.hash_after = np::RngBlockHash(ssf2t::GuestHost(base, kRng), np::kRngStateBytes);
  event.result = ctx.r3.u32;
  trace.Record(event);
}

void TraceSideSetup(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  if (g_trace != nullptr) ++g_trace->side_setups;
  original(ctx, base);
}

}  // namespace

#ifdef SSF2T_GGPO_SYNCTEST
REX_HOOK_RAW(base013_sub_823D32F0) {
  if (!FightRuntime<np::Base013Netplay>::Instance().OwnsGgpoInputRepeat(base)) __imp__base013_sub_823D32F0(ctx, base);
}
#endif

namespace ssf2t {

bool ReadPhase1bMenuPad(const uint8_t* base, int32_t user, uint8_t* state) {
  const char* directory = Phase1bDirectory();
  static const char* menu_file = std::getenv("SSF2T_EOS_MENU_PAD");
  if ((!directory && !menu_file) || user < 0 || user >= 2 || !state) return false;
  // Whichever image is running: its Local Match select or fight, and that fight's frame counter.
  const auto local_fight_frame = [base]<typename G>(uint32_t& frame) {
    if (base[G::kGameMode] != character::kLocalVersusGameMode || LoadBE32(base, G::kStateFunction) != G::kFightLoop)
      return false;
    frame = LoadBE32(base, G::kFrameCounter);
    return true;
  };
  static const bool update = np::NetplayCodeMatches<np::TitleUpdate023Netplay>(base);
  uint32_t sequence = 0, buttons[2] = {}, frame = 0;
  if (directory && (update ? local_fight_frame.template operator()<np::TitleUpdate023Netplay>(frame)
                           : local_fight_frame.template operator()<np::Base013Netplay>(frame))) {
    // Menu wall time can change the amount of simulation before frame zero. Confirm by guest frame.
    sequence = frame + 100;
    if (frame >= 120 && frame < 132) buttons[0] = buttons[1] = 0x1000;  // Ryu / Ken
    if (frame >= 420 && frame < 432) buttons[0] = 0x1000;  // Japan
  } else {
    std::ifstream menu(directory ? std::filesystem::path(directory) / "menu.txt" : std::filesystem::path(menu_file));
    if (!(menu >> sequence >> std::hex >> buttons[0] >> buttons[1]) && !directory) return false;
  }
  std::memset(state, 0, 16);
  StoreBE32(state, 0, sequence);
  StoreBE16(state, 4, uint16_t(buttons[user]));
  return true;
}

bool SendPlayerMatchLobby(const netplay::LobbyDatagram& datagram) {
  std::lock_guard<std::mutex> lock(g_lobby_mutex);
  if (g_lobby) return g_lobby->SendLobby(datagram);
  const auto route = RouteFor(Online().Peer());
  return route && g_lobby_hold.Hold(route->tag, datagram);
}

bool TakePlayerMatchLobby(netplay::LobbyDatagram& out) {
  std::lock_guard<std::mutex> lock(g_lobby_mutex);
  return g_lobby && g_lobby->TakeLobby(out);
}

bool PollSpectatorEntry(PPCContext& ctx, uint8_t* base, bool enter) {
#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
  if (enter) {
    g_player_viewer.return_to_lobby = false;
    if (ssf2t::Online().WaitingInPlayerMatch()) g_player_viewer.Enter(ctx, base);
    return g_player_viewer.playing.has_value();
  }
  const bool done = g_player_viewer.return_to_lobby;
  g_player_viewer.return_to_lobby = false;
  return done;
#else
  return false;
#endif
}

bool ClosingFinishedOnlineFight() { return g_closing_finished_fight; }

void PumpNetplayNetwork(PPCContext& ctx, uint8_t* base) {
  PumpOnlineService();
  const uint64_t now_ms = NetplayNowMs();
  FightRuntime<np::Base013Netplay>::Instance().PumpNetwork(ctx, now_ms, base);
#if SSF2T_TITLE_UPDATE_IMAGE
  FightRuntime<np::TitleUpdate023Netplay>::Instance().PumpNetwork(ctx, now_ms, base);
#endif
}

}  // namespace ssf2t

REX_HOOK_RAW(base013_sub_823E1CF0) { TraceRand(ctx, base, __imp__base013_sub_823E1CF0); }
REX_HOOK_RAW(base013_sub_82318618) { TraceSideSetup(ctx, base, __imp__base013_sub_82318618); }
REX_HOOK_RAW(base013_sub_8223DDB8) {
  FightStep<np::Base013Netplay>(ctx, base, {__imp__base013_sub_823E90C0, __imp__base013_sub_8223DDB8});
}
#if defined(__ANDROID__)
REX_HOOK_RAW(base013_sub_823EDB18) {
  if (!REXCVAR_GET(ssf2t_android_simulation_diagnostics) || !ATrace_isEnabled()) {
    __imp__base013_sub_823EDB18(ctx, base);
    return;
  }
  using G = ssf2t::netplay::Base013Netplay;
  const uint32_t frame = ssf2t::LoadBE32(base, G::kFrameCounter);
  const uint32_t pace = ssf2t::LoadBE32(base, G::kPaceCounter);
  const uint32_t work = ssf2t::LoadBE32(base, G::kFightWork);
  const uint16_t speed = PointerUsable(work) ? ssf2t::LoadBE16(base, work + 1284) : 0;
  char name[128];
  std::snprintf(name, sizeof(name), "SSF2T::FrameTail/%u", frame);
  const rex::AndroidTraceSection tail_trace(name);
  __imp__base013_sub_823EDB18(ctx, base);
  // Original render-skip decision, read after the original tail; no guest writes.
  const uint8_t skip = *ssf2t::GuestHost(base, 0x83E3825C);
  std::snprintf(name, sizeof(name), "SSF2T::TailResult/%u/%u/%u/%u/%u/%u", frame,
                unsigned(speed), unsigned(skip), ssf2t::LoadBE32(base, G::kPaceCounter) - pace,
                ssf2t::LoadBE32(base, 0x8200D57C), ssf2t::LoadBE32(base, 0x82000CE0));
  const rex::AndroidTraceSection result(name);
}
#endif
REX_HOOK_RAW(base013_sub_8241CC48) {
  constexpr uint32_t kGateBeforeFade = 0x823E9198;
  constexpr uint32_t kFadeTickReturn = 0x823E91C8;
  constexpr uint32_t kGateHitEffect = 0x823CE460;
  const bool replay = np::SuppressEffects();
  const bool at_fade_gate = np::InRollbackFrame() && uint32_t(ctx.lr) == kGateBeforeFade;
  const bool trace = at_fade_gate && FadeTraceOn() && base[np::Base013Netplay::kFadeActive];
  const uint8_t before = trace ? LiveFadeFlag(base) : uint8_t(0);
  if (replay && np::InRollbackFrame() && uint32_t(ctx.lr) == kGateHitEffect) {
    // The function that calls the gate here (guest 0x823CE430) draws a random number through 0x823E5040 on the
    // gated path (0x823CE5F4). A replay that returns 0 skips that rand step, so the RNG ends one step behind a peer
    // that did not roll back (crossplay desync at frame 8430 / 9030). Let the guest gate decide, as in a normal step.
    __imp__base013_sub_8241CC48(ctx, base);
    RecordGate('G', kGateHitEffect, false, ctx.r3.u32);
    return;
  }
  if (replay && at_fade_gate && base[np::Base013Netplay::kFadeActive]) {
    // The gate also covers one-shot effects. Run just the fade tick that updates saved fight work, once, exactly as
    // the guest runs it after the gate in a normal step (a fade that is not active has no tick to run).
    __imp__base013_sub_8241CC48(ctx, base);
    if (ctx.r3.u32) {
      ctx.lr = kFadeTickReturn;
      __imp__base013_sub_821D1BF8(ctx, base);
      ctx.lr = kGateBeforeFade;
      RecordGate('T', kGateBeforeFade, false, 1);  // the fade tick the replay runs although the gate is blocked
    }
    if (trace) LogFadePath(base, "replay-tick", before, LiveFadeFlag(base));
  } else if (trace && replay) {
    LogFadePath(base, "replay-skipped", before, before);  // the gate returns 0 below: no tick runs
  }
  EffectsGate(ctx, base, __imp__base013_sub_8241CC48);
}
// The normal-advance tick is run by the guest itself right after the gate; wrap it only to read the byte around it.
REX_HOOK_RAW(base013_sub_821D1BF8) {
  constexpr uint32_t kFadeTickReturn = 0x823E91C8;
  if (FadeTraceOn() && np::InRollbackFrame() && !np::SuppressEffects() && uint32_t(ctx.lr) == kFadeTickReturn) {
    const uint8_t before = LiveFadeFlag(base);
    __imp__base013_sub_821D1BF8(ctx, base);
    LogFadePath(base, "normal-tick", before, LiveFadeFlag(base));
    return;
  }
  __imp__base013_sub_821D1BF8(ctx, base);
}
REX_HOOK_RAW(base013_sub_8241DEC8) { NetSyncStart<np::Base013Netplay>(ctx, base, __imp__base013_sub_8241DEC8); }
REX_HOOK_RAW(base013_sub_823EB9B0) { OnlineFightClose<np::Base013Netplay>(ctx, base, __imp__base013_sub_823EB9B0); }
REX_HOOK_RAW(base013_sub_8241CC08) {
  NetActiveQuery<np::Base013Netplay>(ctx, base, __imp__base013_sub_8241CC08);
}
REX_HOOK_RAW(base013_sub_82252B90) { FramePump(ctx, base, __imp__base013_sub_82252B90); }
#ifdef SSF2T_GGPO_SYNCTEST
REX_HOOK_RAW(base013_sub_82252AC0) { np::GgpoLive::TraceTaskSelection(ctx, base, __imp__base013_sub_82252AC0); }
#endif

#if SSF2T_TITLE_UPDATE_IMAGE
REX_HOOK_RAW(tu023_sub_8223DEE0) {
  FightStep<np::TitleUpdate023Netplay>(ctx, base, {__imp__tu023_sub_823E97F8, __imp__tu023_sub_8223DEE0});
}
REX_HOOK_RAW(tu023_sub_8241D320) {
  using G = np::TitleUpdate023Netplay;
  const bool replay = np::SuppressEffects() && np::InRollbackFrame();
  if (replay && uint32_t(ctx.lr) == G::kGateHitEffect) {
    // Preserve the random draw made on this path in a non-replayed step.
    __imp__tu023_sub_8241D320(ctx, base);
    RecordGate('G', G::kGateHitEffect, false, ctx.r3.u32);
    return;
  }
  if (replay && uint32_t(ctx.lr) == G::kGateBeforeFade && base[G::kFadeActive]) {
    __imp__tu023_sub_8241D320(ctx, base);
    if (ctx.r3.u32) {
      ctx.lr = G::kFadeTickReturn;
      __imp__tu023_sub_821D1D18(ctx, base);
      ctx.lr = G::kGateBeforeFade;
      RecordGate('T', G::kGateBeforeFade, false, 1);
    }
  }
  EffectsGate(ctx, base, __imp__tu023_sub_8241D320);
}
REX_HOOK_RAW(tu023_sub_823C2490) {
  const bool vs_step = np::SkipVsBarrierWait<np::TitleUpdate023Netplay>(uint32_t(ctx.lr), np::InRollbackFrame());
  const bool state_step = np::TitleUpdate023Netplay::kGuest == np::GuestId::kTitleUpdate023 && !np::InRollbackFrame() &&
      uint32_t(ctx.lr) == np::TitleUpdate023Netplay::kVsBarrierReturn && !base[np::TitleUpdate023Netplay::kNetActive] && base[np::TitleUpdate023Netplay::kGameMode] == 0 &&
      ssf2t::save_states::WantsFrames();
  __imp__tu023_sub_823C2490(ctx, base);
  if (state_step) {
    if (ssf2t::save_states::Replaying())
      ctx.r3.u64 = ssf2t::save_states::CurrentFrame() < ssf2t::save_states::BarrierTarget().value_or(UINT32_MAX);
    if (!(ctx.r3.u32 & 0xff)) ssf2t::save_states::AcceptedBarrier();
  }
  if (vs_step && (ctx.r3.u32 & 0xFF)) ctx.r3.u64 = 0;
}
#ifdef SSF2T_GGPO_SYNCTEST
REX_HOOK_RAW(tu023_sub_823D3968) {
#ifdef SSF2T_GGPO_SYNCTEST
  // GuestSimulation already ticks both repeat counters once per confirmed
  // frame. Nested VS presentation pumps must not add wall-clock ticks.
  if (g_player_viewer.playing && g_player_viewer.ready) return;
#endif
  if (!FightRuntime<np::TitleUpdate023Netplay>::Instance().OwnsGgpoInputRepeat(base))
    __imp__tu023_sub_823D3968(ctx, base);
}
#endif
REX_EXTERN(__imp__tu023_sub_823C55B8);
REX_HOOK_RAW(tu023_sub_823C55B8) {
#ifdef SSF2T_GGPO_SYNCTEST
  // A late viewer stayed in the lobby instead of starting a TU023 duel.
  // The title handles its result packet (type 7) in 823C5D10. Running
  // the duel close path as well scores and rotates the same fight twice.
  if (g_player_viewer.playing && g_player_viewer.joined_in_progress) {
    REXLOG_INFO("spectator late join: leaving result and rotation to the native lobby");
    return;
  }
#endif
  __imp__tu023_sub_823C55B8(ctx, base);
}
REX_EXTERN(__imp__tu023_sub_823C2330);
REX_HOOK_RAW(tu023_sub_823C2330) {
#ifdef SSF2T_GGPO_SYNCTEST
  // The frame after 823C2218, TU023 reads back the private duel picks.
  // A viewer already simulated both confirmations, but has no such records.
  // Keep the native stage refresh and restore only those two fighter IDs.
  if (g_player_viewer.playing && np::InRollbackFrame() && uint32_t(ctx.lr) == 0x823809B4) {
    constexpr uint32_t picks = 0x83CD67A4;
    const auto confirmed = ssf2t::LoadBE16(base, picks);
    __imp__tu023_sub_823C2330(ctx, base);
    ssf2t::StoreBE16(base, picks, confirmed);
    return;
  }
#endif
  __imp__tu023_sub_823C2330(ctx, base);
}
REX_EXTERN(__imp__tu023_sub_823C2218);
REX_HOOK_RAW(tu023_sub_823C2218) {
#ifdef SSF2T_GGPO_SYNCTEST
  // This TU023 routine only publishes each selection into the two private
  // duel member records. A spectator has neither record. Running it would
  // close the fight with error 2 at 0x823C2318 on the way to the VS screen.
  if (g_player_viewer.playing && np::InRollbackFrame()) return;
#endif
  __imp__tu023_sub_823C2218(ctx, base);
}
REX_EXTERN(__imp__tu023_sub_8241EDF0);
REX_HOOK_RAW(tu023_sub_8241EDF0) {
#ifdef SSF2T_GGPO_SYNCTEST
  // TU023 selects from the lobby word at 821ACD48, then queries the
  // private session again into a stack local when initializing a round.
  // That session can belong to a previous pair after a seat rotation.
  // The current fight already agreed this word in the frame-zero barrier.
  const auto caller = uint32_t(ctx.lr);
  const bool select = caller == 0x821ACD48 && ctx.r3.u32 == np::TitleUpdate023Netplay::kRngState - 4;
  const bool round = caller == 0x82239614 && ctx.r3.u32 == ctx.r1.u32 + 88;
  if ((select || round) && np::InRollbackFrame()) {
    const auto word = g_player_viewer.playing
        ? (g_player_viewer.ready ? std::optional<uint32_t>(g_player_viewer.lobby_seed) : std::nullopt)
        : np::GgpoLive::AgreedSelectionWord();
    if (word) {
      if (round && !np::SuppressEffects() && np::GgpoLive::SelectionWord(base) != *word)
        REXLOG_INFO("Player Match round using agreed seed instead of stale lobby value");
      ssf2t::StoreBE32(base, ctx.r3.u32, *word);
      ctx.r3.u64 = 0;
      return;
    }
  }
#endif
  __imp__tu023_sub_8241EDF0(ctx, base);
}
REX_HOOK_RAW(tu023_sub_8241E618) { NetSyncStart<np::TitleUpdate023Netplay>(ctx, base, __imp__tu023_sub_8241E618); }
// TU023 drains a queued achievement immediately before calling this
// wrapper. A spectator does not own either fighter's accomplishments.
// Skip the submitter before it starts the asynchronous XGI request.
REX_EXTERN(__imp__tu023_sub_8241FF00);
REX_HOOK_RAW(tu023_sub_8241FF00) {
#if defined(SSF2T_GGPO_SYNCTEST) && SSF2T_TITLE_UPDATE_IMAGE
  if (g_player_viewer.playing) return;
#endif
  __imp__tu023_sub_8241FF00(ctx, base);
}
REX_HOOK_RAW(tu023_sub_823EC0A0) { OnlineFightClose<np::TitleUpdate023Netplay>(ctx, base, __imp__tu023_sub_823EC0A0); }
REX_HOOK_RAW(tu023_sub_8241D2E0) {
  NetActiveQuery<np::TitleUpdate023Netplay>(ctx, base, __imp__tu023_sub_8241D2E0);
}
REX_HOOK_RAW(tu023_sub_82252BD8) { FramePump(ctx, base, __imp__tu023_sub_82252BD8); }
REX_HOOK_RAW(tu023_sub_823D3BC0) {
  if (const auto owner = ssf2t::save_states::ReplayStartOwner()) ctx.r3.s64 = *owner;
  else __imp__tu023_sub_823D3BC0(ctx, base);
}
REX_HOOK_RAW(tu023_sub_823E23C8) { TraceRand(ctx, base, __imp__tu023_sub_823E23C8); }
REX_HOOK_RAW(tu023_sub_82318558) { TraceSideSetup(ctx, base, __imp__tu023_sub_82318558); }
#endif
