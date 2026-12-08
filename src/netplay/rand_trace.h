#pragma once

// Diagnostic only (SSF2T_EOS_RANKED_TRACE=ring): a circular log of every call to the game's rand step and of every
// EffectsGate decision, tagged with the rollback frame, the call site and the mode. It only reads guest memory; it
// never changes the RNG, the gate result, the snapshot or any checksum. Identical copy in android-arm64 and phase1b.

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

namespace ssf2t::netplay {

struct RandEvent {
  uint64_t seq = 0;
  int32_t frame = -1;
  char kind = 0;  // 'R' rand step, 'G' EffectsGate decision, 'T' fade tick run by the replay exception
  char mode = 0;  // 'N' normal advance, 'P' replay, 'O' outside the rollback frame
  uint8_t flag = 0;  // G: 1 = blocked without calling the guest gate, 0 = guest gate ran
  uint32_t caller = 0;
  uint32_t idx_before = 0, idx_after = 0;    // RNG index word (block+0x80)
  uint32_t hash_before = 0, hash_after = 0;  // FNV-1a/32 over the 0x84-byte RNG block
  uint32_t result = 0;                       // R: r3 returned by the rand step; G: r3 the caller sees
};

inline uint32_t RngBlockHash(const uint8_t* block, size_t bytes) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < bytes; ++i) hash = (hash ^ block[i]) * 16777619u;
  return hash;
}

class RandTrace {
 public:
  static RandTrace& Instance() {
    static RandTrace instance;
    return instance;
  }

  void Enable() {
    if (!events_) events_ = std::make_unique<RandEvent[]>(kCapacity);
    head_.store(0, std::memory_order_relaxed);
    enabled_.store(true, std::memory_order_release);
  }
  bool enabled() const { return enabled_.load(std::memory_order_acquire); }

  void Record(const RandEvent& event) {
    if (!enabled()) return;
    const uint64_t seq = head_.fetch_add(1, std::memory_order_relaxed);
    RandEvent& slot = events_[seq % kCapacity];
    slot = event;
    slot.seq = seq;
  }

  // Writes the events whose frame is in [first, last], in call order. Returns the number written.
  size_t Export(const std::filesystem::path& path, int first, int last, int side) const {
    if (!enabled()) return 0;
    std::ofstream out(path);
    if (!out) return 0;
    const uint64_t head = head_.load(std::memory_order_acquire);
    const uint64_t begin = head > kCapacity ? head - kCapacity : 0;
    char line[256];
    std::snprintf(line, sizeof line,
                  "side=%d frames=%d..%d events_total=%llu oldest_kept=%llu\n"
                  "mode: N=normal advance P=replay O=outside rollback frame; kind: R=rand G=EffectsGate T=fade tick in replay\n",
                  side, first, last, static_cast<unsigned long long>(head), static_cast<unsigned long long>(begin));
    out << line;
    size_t written = 0;
    for (uint64_t seq = begin; seq < head; ++seq) {
      const RandEvent& e = events_[seq % kCapacity];
      if (e.seq != seq || e.frame < first || e.frame > last) continue;
      if (e.kind == 'R') {
        std::snprintf(line, sizeof line, "%llu f=%d %c R lr=%08X idx=%u->%u hash=%08X->%08X ret=%08X\n",
                      static_cast<unsigned long long>(e.seq), e.frame, e.mode, e.caller, e.idx_before, e.idx_after,
                      e.hash_before, e.hash_after, e.result);
      } else {
        std::snprintf(line, sizeof line, "%llu f=%d %c %c lr=%08X %s ret=%u\n",
                      static_cast<unsigned long long>(e.seq), e.frame, e.mode, e.kind, e.caller,
                      e.flag ? "blocked" : "allowed", e.result);
      }
      out << line;
      ++written;
    }
    return written;
  }

 private:
  static constexpr uint64_t kCapacity = 1u << 18;
  std::unique_ptr<RandEvent[]> events_;
  std::atomic<uint64_t> head_{0};
  std::atomic<bool> enabled_{false};
};

}  // namespace ssf2t::netplay
