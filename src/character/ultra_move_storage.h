#pragma once

#include <cstdint>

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

}  // namespace ssf2t::character
