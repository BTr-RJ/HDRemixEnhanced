#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rex::memory { class Memory; }

namespace ssf2t::character {

// The TU023 arena stores guest addresses at fighter+0x1C, +0x30 and +0x34.
// Keep them identical across peers, even after playing different modes locally.
// This is a reservation in the SDK virtual system heap, never a host pointer.
struct UltraMoveStorage {
  static constexpr uint32_t kStart = 0x38000000;
  static constexpr uint32_t kStride = 0x11000;
  static constexpr uint32_t kSize = 2 * kStride;
  static constexpr uint32_t kPage = 0x1000;
  static constexpr uint32_t kLastPage = kStart + kSize - kPage;
  enum Offset : uint32_t {
    kEvilActions = 0, kEvilPack = 0x4000, kViolentActions = 0x6000,
    kViolentPack = 0xE000, kEvilWalk = 0x10000, kViolentWalk = 0x10010
  };
  static constexpr uint32_t Address(bool classic, Offset offset) {
    return kStart + (classic ? kStride : 0) + offset;
  }
};

bool ReserveUltraMoveStorage(rex::memory::Memory* memory);

// Persistent offline loads recreate derived tables in the existing fixed
// reservation before restoring guest references. Does not change fighters,
// allocate a new bank, or affect online/rollback initialization.

// Optional versioned tail of an offline native snapshot: four movement rows,
// each eight 16-bit title scalars. It never stores host/resource pointers.
struct PersistentWalkRows {
  static constexpr size_t kCount = 4, kRowBytes = 16, kEncodedBytes = 80;
  static constexpr std::array<uint8_t, 8> kMagic{'U','L','T','R','O','W','0','1'};
  uint8_t mask = 0;
  std::array<std::array<uint8_t, kRowBytes>, kCount> row{};
  bool Valid() const {
    if (mask > 15) return false;
    for (size_t slot = 0; slot < kCount; ++slot) {
      const auto& bytes = row[slot];
      if (mask & (1u << slot)) {
        if (!(bytes[0] | bytes[1]) || !(bytes[4] | bytes[5])) return false;
      } else for (auto byte : bytes) if (byte) return false;
    }
    return true;
  }
  bool Append(std::vector<uint8_t>& state) const {
    if (!Valid()) return false;
    if (!mask) return true;
    const auto start = state.size();
    state.resize(start + kEncodedBytes, 0);
    std::copy(kMagic.begin(), kMagic.end(), state.begin() + start);
    state[start + 11] = 1; state[start + 15] = mask;
    for (size_t slot = 0; slot < kCount; ++slot)
      std::copy(row[slot].begin(), row[slot].end(), state.begin() + start + 16 + slot * kRowBytes);
    return true;
  }
  static bool Read(std::span<const uint8_t> state, size_t native_bytes, PersistentWalkRows& result) {
    PersistentWalkRows decoded;
    if (state.size() == native_bytes) { result = decoded; return true; }
    if (native_bytes > state.size() || state.size() - native_bytes != kEncodedBytes) return false;
    const auto tail = state.subspan(native_bytes);
    if (!std::equal(kMagic.begin(), kMagic.end(), tail.begin()) ||
        tail[8] || tail[9] || tail[10] || tail[11] != 1 ||
        tail[12] || tail[13] || tail[14] || !tail[15]) return false;
    decoded.mask = tail[15];
    for (size_t slot = 0; slot < kCount; ++slot)
      std::copy_n(tail.begin() + 16 + slot * kRowBytes, kRowBytes, decoded.row[slot].begin());
    if (!decoded.Valid()) return false;
    result = decoded; return true;
  }
};

bool CapturePersistentUltraResources(uint8_t* base, std::vector<uint8_t>& state);
bool PreparePersistentUltraResources(uint8_t* base, const std::array<uint8_t, 2>& characters,
                                     std::vector<uint8_t>& state, size_t native_bytes);


}  // namespace ssf2t::character
