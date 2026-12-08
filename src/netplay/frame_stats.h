#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

namespace ssf2t {

// Frame pacing counters for the rollback diagnosis. Off unless SSF2T_FRAME_STATS names a file. One row per guest
// frame (VdSwap) stays in memory; the CSV is written when a GGPO fight closes, or when <file>.dump is created.
// Read only: it never touches the simulation, inputs or checksums.
class FrameStats {
 public:
  struct Row {
    uint64_t at_us = 0;    // VdSwap time since the first one
    uint32_t sim_us = 0;   // fight steps since the previous swap: netplay poll, rollback, advance, save
    uint32_t poll_us = 0;  // of that, ggpo_idle (restores and replays happen inside it)
    uint32_t save_us = 0;  // of that, snapshot and checksum of every saved frame, replayed ones included
    uint32_t steps = 0;    // fight steps the game asked for
    uint32_t advanced = 0; // netplay: new frames simulated
    uint32_t waits = 0;    // netplay: step skipped for TIMESYNC, so the picture repeats
    uint32_t stalls = 0;   // netplay: step skipped (not synchronized or prediction window full), picture repeats
    uint32_t restores = 0;
    uint32_t replays = 0;  // frames simulated again
    uint32_t depth = 0;    // deepest restore since the previous swap
    int ping_ms = -1;
    int behind = 0;        // GGPO remote_frames_behind
    uint32_t game = 0;     // netplay: game frames run by new steps (Turbo runs two inside some steps)
  };

  static bool On() { return !Path().empty(); }

  static void Count(uint32_t Row::* field, uint32_t amount = 1) {
    if (!On()) return;
    FrameStats& self = Get();
    std::lock_guard lock(self.mutex_);
    self.current_.*field += amount;
  }

  static void Depth(uint32_t depth) {
    if (!On()) return;
    FrameStats& self = Get();
    std::lock_guard lock(self.mutex_);
    self.current_.depth = std::max(self.current_.depth, depth);
  }

  static void Network(int ping_ms, int behind) {
    if (!On()) return;
    FrameStats& self = Get();
    std::lock_guard lock(self.mutex_);
    self.current_.ping_ms = ping_ms;
    self.current_.behind = behind;
  }

  static void Swap() {
    if (!On()) return;
    FrameStats& self = Get();
    std::lock_guard lock(self.mutex_);
    const auto now = std::chrono::steady_clock::now();
    if (self.rows_.empty()) self.start_ = now;
    self.current_.at_us = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(now - self.start_).count());
    if (self.rows_.size() < kMaxRows) self.rows_.push_back(self.current_);
    self.current_ = Row{};
    std::error_code error;
    if (self.rows_.size() % 60 == 0 && std::filesystem::remove(Path() + ".dump", error)) self.WriteLocked();
  }

  static void Write() {
    if (!On()) return;
    FrameStats& self = Get();
    std::lock_guard lock(self.mutex_);
    self.WriteLocked();
  }

  // Adds the time it lived to one field of the current row.
  class Timer {
   public:
    explicit Timer(uint32_t Row::* field) : field_(field), on_(On()) {
      if (on_) start_ = std::chrono::steady_clock::now();
    }
    ~Timer() {
      if (on_)
        Count(field_, uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(
                                   std::chrono::steady_clock::now() - start_).count()));
    }
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

   private:
    uint32_t Row::* field_;
    bool on_;
    std::chrono::steady_clock::time_point start_{};
  };

 private:
  static constexpr size_t kMaxRows = 60 * 60 * 20;  // twenty minutes at 60 Hz

  static const std::string& Path() {
    static const std::string path = [] {
      const char* value = std::getenv("SSF2T_FRAME_STATS");
      return std::string(value ? value : "");
    }();
    return path;
  }

  static FrameStats& Get() {
    static FrameStats stats;
    return stats;
  }

  FrameStats() { rows_.reserve(kMaxRows); }

  void WriteLocked() const {
    std::FILE* out = std::fopen(Path().c_str(), "w");
    if (!out) return;
    std::fputs("at_us,sim_us,poll_us,save_us,steps,advanced,waits,stalls,restores,replays,depth,ping_ms,behind,game\n", out);
    for (const Row& r : rows_)
      std::fprintf(out, "%llu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u\n", static_cast<unsigned long long>(r.at_us), r.sim_us,
                   r.poll_us, r.save_us, r.steps, r.advanced, r.waits, r.stalls, r.restores, r.replays, r.depth,
                   r.ping_ms, r.behind, r.game);
    std::fclose(out);
  }

  std::mutex mutex_;
  std::chrono::steady_clock::time_point start_{};
  Row current_{};
  std::vector<Row> rows_;
};

}  // namespace ssf2t
