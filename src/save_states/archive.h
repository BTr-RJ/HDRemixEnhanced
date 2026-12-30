#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssf2t::save_states {

using Digest = std::array<uint8_t, 32>;
inline constexpr uint32_t kFormatVersion = 3;
inline constexpr uint32_t kDirectFormatVersion = 4;
inline constexpr uint32_t kSlotCount = 10;  // slot 0 is Quick Save
inline constexpr uint32_t kMaxFrames = 6 * 60 * 60 * 60;
inline constexpr size_t kMaxFileBytes = 16 * 1024 * 1024;

enum class Architecture : uint8_t { kX64 = 1, kArm64 = 2 };
enum class Mode : uint8_t { kArcade, kTraining, kLocalVersus };

// An unknown context is denied. Being signed in alone is not an online session.
struct Context {
  bool known_offline = false;
  bool lobby = false, queue = false, spectator = false, match = false;
  bool ranked = false, tournament = false, connecting = false;
};
constexpr bool Allowed(const Context& c) {
  return c.known_offline && !c.lobby && !c.queue && !c.spectator && !c.match &&
         !c.ranked && !c.tournament && !c.connecting;
}

struct Metadata {
  Architecture architecture = Architecture::kX64;
  Mode mode = Mode::kArcade;
  uint8_t style = 0, difficulty = 0;
  std::array<uint8_t, 2> character{}, colour{};
  uint8_t stage = 0, campaign = 0;
  uint8_t cpu_side = 1;
  uint32_t score = 0;
  uint64_t utc_seconds = 0;
  uint32_t frames = 0;
  // Bind to the verified reconstruction implementation, TU023 and gameplay options.
  Digest implementation{}, game{}, configuration{}, initial_state{}, final_state{};
  friend bool operator==(const Metadata&, const Metadata&) = default;
};

struct Checkpoint {
  uint32_t frame = 0;
  Digest state{};
  friend bool operator==(const Checkpoint&, const Checkpoint&) = default;
};

// A typed reconstruction journal. No guest/native addresses, memory images,
// online results, account identifiers or achievement records are stored here.
struct Archive {
  Metadata metadata;
  std::array<uint32_t, 33> random_state{};
  std::vector<uint8_t> input_journal;  // input_journal.h, validated typed scalar deltas
  std::vector<uint32_t> asset_barriers;
  std::vector<Checkpoint> checkpoints;
  // TU023 guest callback state and the port's scalar host-state codec.
  // Guest references are 32-bit addresses in the verified title layout.
  // Native pointers, PPCContext, kernel objects and GPU allocations are excluded.
  // Resources must be initialized through the local title before applying it.
  std::vector<uint8_t> guest_snapshot;
  friend bool operator==(const Archive&, const Archive&) = default;
};

std::vector<uint8_t> Encode(const Archive& archive, std::string& error);
std::optional<Archive> Decode(std::span<const uint8_t> bytes, std::string& error);
bool Compatible(const Metadata& saved, const Metadata& current);

// Call from the storage worker, never the fight callback. The root is always
// the resolved Standard/Portable user-data directory, not a package directory.
class Store {
 public:
  explicit Store(std::filesystem::path user_data) : root_(std::move(user_data) / "save_states") {}
  bool Save(uint32_t slot, const Archive& archive, const Context& context, std::string& error) const;
  std::optional<Archive> Load(uint32_t slot, const Context& context, std::string& error) const;
  std::filesystem::path Path(uint32_t slot) const;
 private:
  std::filesystem::path root_;
};

}  // namespace ssf2t::save_states
