#pragma once

#include <atomic>
#include <cstdint>
#include <optional>

namespace ssf2t::save_states {

// Process-local ownership only. This token is never read from a save file.
// The replay coordinator acquires the online service reservation first and
// retains this gate until verified completion or cancellation has unwound.
class EffectsGate {
 public:
  bool Begin(uint64_t token) {
    if (!token) return false;
    uint64_t empty = 0;
    return owner_.compare_exchange_strong(empty, token, std::memory_order_acq_rel);
  }
  void End(uint64_t token) {
    if (token) owner_.compare_exchange_strong(token, 0, std::memory_order_acq_rel);
  }
  bool Active() const { return owner_.load(std::memory_order_acquire) != 0; }
 private:
  std::atomic<uint64_t> owner_{0};
};

inline EffectsGate g_reconstruction_effects;
inline bool PersistentEffectsSuppressed() { return g_reconstruction_effects.Active(); }

enum class MessageKind { kSynchronous, kSystemProcess, kIoRequest };
inline constexpr uint32_t kXgiApplication = 0xfb;
inline constexpr uint32_t kWriteAchievements = 0x000b0008;
inline constexpr uint32_t kWriteSessionStats = 0x000b0025;
inline constexpr uint32_t kIoPending = 997;

// Reads, sign-in, input and audio requests still use the SDK. During replay,
// persistent writes complete successfully without modifying account records.
// The payload is deliberately not read, restored, or passed to the SDK.
template <typename Complete>
std::optional<uint32_t> InterceptPersistentMessage(const EffectsGate& gate, uint32_t app,
    uint32_t message, MessageKind kind, uint32_t overlapped, Complete&& complete) {
  if (!gate.Active() || app != kXgiApplication ||
      (message != kWriteAchievements && message != kWriteSessionStats)) return {};
  if (kind == MessageKind::kIoRequest) {
    complete(overlapped);  // Also clears last error when overlapped is zero.
    return overlapped ? kIoPending : 0;
  }
  return 0;
}

// Profile writes bypass XGI. Preserve the SDK's validation/completion contract,
// but never dereference or install a replay-supplied profile payload.
template <typename Complete>
std::optional<uint32_t> InterceptProfileWrite(const EffectsGate& gate, uint32_t user,
    uint32_t count, uint32_t settings, uint32_t overlapped, Complete&& complete) {
  if (!gate.Active()) return {};
  if (!count || !settings) return 87;  // ERROR_INVALID_PARAMETER; no completion.
  const uint32_t result = user ? 1317 : 0;  // ERROR_NO_SUCH_USER, as in the SDK.
  if (overlapped) {
    complete(overlapped, result);
    return kIoPending;
  }
  return result;
}

}  // namespace ssf2t::save_states
