#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "netplay/guest_netplay.h"

namespace ssf2t::netplay {

// TU023 Player Match starts at character select. Only scalar fields and local
// resource indices cross the wire. Never deserialize a remote save buffer.
// Both sides must still produce the complete, unmodified GGPO checksum.
class PlayerMatchStart {
 public:
  static constexpr size_t kLimit = 896;
  struct Settings {
    uint8_t stage, secrets, rotation;
    uint32_t lobby_seed;
  };

  static std::optional<Settings> Read(std::string_view record) {
    if (!record.starts_with("PM05") || record.size() != Size() ||
        uint8_t(record[4]) > 31 || uint8_t(record[5]) > 7 || uint8_t(record[10]) >= 16) return {};
    return Settings{uint8_t(record[4]), uint8_t(record[5]), uint8_t(record[10]), LoadBE32(reinterpret_cast<const uint8_t*>(record.data()), 6)};
  }

  static std::string Encode(std::span<const uint8_t> state, uint32_t stage, uint8_t secrets, uint32_t lobby_seed, uint8_t rotation) {
    if (state.size() != kSnapshotBytes || stage > 31 || secrets > 7 || rotation >= 16 || !Valid(state)) return {};
    std::string record = "PM05";
    record.reserve(Size());
    record.push_back(char(stage));
    record.push_back(char(secrets));
    // TU023 queries the session again when both sides confirm their fighters.
    // That value lives outside the frame-zero save, unlike kSelectRngSeed.
    for (int shift = 24; shift >= 0; shift -= 8) record.push_back(char((lobby_seed >> shift) & 255));
    record.push_back(char(rotation));
    for (const auto field : kScalars)
      record.append(reinterpret_cast<const char*>(state.data() + field.offset), field.bytes);
    for (const auto& slot : kResources) {
      const auto value = LoadBE32(state.data(), slot.offset);
      const auto it = std::find(slot.values.begin(), slot.values.end(), value);
      if (it == slot.values.end() || (!value && slot.values[0])) return {};
      record.push_back(char(it - slot.values.begin()));
    }
    record.push_back(char(state.back()));
    return record;
  }

  // Only operate on a private copy of the locally created selection scene.
  // The caller checks the full candidate hash before invoking guest Load.
  static bool Reconstruct(std::string_view record, std::span<uint8_t> local) {
    if (!Read(record) || local.size() != kSnapshotBytes) return false;
    size_t pos = 11;
    for (const auto field : kScalars) {
      std::copy_n(record.data() + pos, field.bytes, local.data() + field.offset);
      pos += field.bytes;
    }
    for (const auto& slot : kResources) {
      const auto index = uint8_t(record[pos++]);
      if (index >= slot.values.size() || (index && !slot.values[index])) return false;
      StoreBE32(local.data(), slot.offset, slot.values[index]);
    }
    // The online entry has already retired the menu draw commands.
    std::fill_n(local.data() + 0x9110, 64, 0);
    // On rotation TU023 can still have a pending zero-delay fade. Only a
    // boolean travels over the wire. The guest task must already exist locally.
    if (local[kFade + 3] > 1) return false;
    local[0x666] = 0;
    StoreBE32(local.data(), kFade + 4, 0);
    StoreBE32(local.data(), kFade + 8, local[kFade + 3] ? kSelectionFade : 0);
    StoreBE32(local.data(), kSnapshotBytes - 4, uint8_t(record[pos]));
    return Valid(local);
  }

 private:
  static constexpr size_t kSnapshotBytes = 0x39ec4;
  static constexpr uint32_t kSelectionFade = 0x821d3a38;
  static constexpr size_t kFade = kSnapshotBytes - 9 - kTrailHistoryBytes - 12;
  static constexpr size_t kRing = kGuestStateSize + kInputTableStateBytes;
  static constexpr size_t kRng = kRing + kInputRingBytes;
  struct Field { size_t offset, bytes; };
  // Fixed big-endian TU023 fields. No packet-supplied offsets or lengths.
  static constexpr Field kScalars[] = {
      {0x1c, 6}, {0x30, 4}, {0x44, 4}, {0x5c, 12}, {0x70, 14}, {0x108, 4},
      {0x310, 4}, {0x31e, 1}, {0x3a0, 8}, {0x3c0, 20}, {0x414, 4}, {0x43e, 1},
      {0x5d0, 9}, {0x6da, 4}, {0xa80, 5}, {0xe80, 5}, {0xe9c, 1},
      {0xa9c, 1}, {0xab2, 1}, {0xeb2, 1}, {kFade + 3, 1},
      {0x5c20, 2}, {0x5e20, 2}, {0x103ee, 18}, {0x113d0, 16}, {0x113e8, 4},
      {0x11474, 2}, {0x114f8, 1}, {0x11510, 1}, {0x34fc8, 8},
      {0x38970, 20}, {0x38994, 28}, {0x38fee, 2}, {0x391b6, 10}, {0x39470, 32},
      {0x399dc, 4}, {0x399e0, 1}, {kRing, kInputRingBytes}, {kRng, kRngStateBytes},
      {kRng + kRngStateBytes, kSideOrderBytes}, {kSelectSeedOffset, 2}};

  // Each ordinal resolves only to a resource valid for that slot in TU023.
  // Reject unknown layouts instead of accepting an address from a peer.
  struct Slot { size_t offset; std::array<uint32_t, 16> values; };
  static constexpr Slot kResources[] = {
      {0x5f8, {0, 0x83de2068, 0x83de2066}}, {0x5fc, {0, 0x83de2048}},
      {0x610, {0, 0x83de2028}}, {0x614, {0, 0x83de1fe8}}, {0x618, {0, 0x83de1fa8}},
      {0x640, {0, 0x83de1f64, 0x83de1f68}}, {0x644, {0, 0x83de1e78}}, {0x648, {0, 0x83de1d88}},
      {0x64c, {0, 0x83de1c84, 0x83de1c8c, 0x83de1c98}}, {0x650, {0, 0x83de1ba8}},
      {0x654, {0, 0x83de1ab8}}, {0x658, {0, 0x83de19c8}}, {0x65c, {0, 0x83de18d8}},
      {0x113ac, {0x83de2120}}, {0x113b0, {0x84a265f8}}, {0x113c4, {0xfc2a1000}},
      // TU023 retains any one of sixteen ring slots across Results. Keep
      // the original PM03 ordinals 0..3 and append the remaining slots.
      {0x38968, {0xfc2aa000, 0xfc2aa080, 0xfc2aa0f0, 0xfc2aa090,
                 0xfc2aa010, 0xfc2aa020, 0xfc2aa030, 0xfc2aa040,
                 0xfc2aa050, 0xfc2aa060, 0xfc2aa070, 0xfc2aa0a0,
                 0xfc2aa0b0, 0xfc2aa0c0, 0xfc2aa0d0, 0xfc2aa0e0}},
      {0x389b4, {0xfc2f8000}},
      {0x389b8, {0xfc2a5200}}, {0x389bc, {0, 0x84a77882, 0x84a787a8, 0xfc303a58}},
      {0x389c0, {0, 0xfc2aa000, 0x84b148c8, 0xfc2ac000, 0xfc2ab000, 0x84b148e8}}, {0x389c4, {0xfc2a0e80}},
      {0x389cc, {0xfc2a05c0}}, {0x399d8, {0, 0xfc2a0700, 0xfc2a0b00}}};

  static constexpr size_t Size() {
    size_t bytes = 12 + std::size(kResources);
    for (const auto field : kScalars) bytes += field.bytes;
    return bytes;
  }

  static bool Valid(std::span<const uint8_t> state) {
    static_assert(Size() <= kLimit);
    return !state[0x666] && state[0x399e0] <= 1 && state[kFade + 3] <= 1 &&
           !LoadBE32(state.data(), kFade + 4) &&
           LoadBE32(state.data(), kFade + 8) == (state[kFade + 3] ? kSelectionFade : 0u) &&
           LoadBE32(state.data(), kRng + kRngStateBytes - 4) < 31 &&
           LoadBE32(state.data(), kSnapshotBytes - 4) < 32 &&
           std::all_of(state.begin() + 0x9110, state.begin() + 0x9150, [](uint8_t v) { return v == 0; });
  }
};

}  // namespace ssf2t::netplay
