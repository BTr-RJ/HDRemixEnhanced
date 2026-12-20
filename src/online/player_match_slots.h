#pragma once

#include <cstdint>
#include <string_view>

namespace ssf2t::online {

// Shared by the game's XNet shim and the authenticated EOS roster.
inline uint64_t PlayerMatchXuid(std::string_view code) {
  uint64_t hash = 0xCBF29CE484222325ull;
  for (const auto part : {std::string_view("ssf2t-xuid:"), code})
    for (const unsigned char ch : part) hash = (hash ^ ch) * 0x100000001B3ull;
  const uint64_t bits = hash & 0x0000FFFFFFFFFFFFull;
  return 0x0009000000000000ull | (bits ? bits : 1);
}

// The host always occupies one public place. The TU023 tournament selector
// has a different range and never uses this policy.
struct PlayerMatchSlots {
  static constexpr uint32_t kMaximum = 6;
  uint32_t total = 2;
  uint32_t reserved = 0;

  bool Valid() const { return total >= 2 && total <= kMaximum && reserved < total; }
  uint32_t PublicCapacity() const { return Valid() ? total - reserved : 0; }
  bool PublicOpen(uint32_t members) const { return members && members < PublicCapacity(); }
  bool InviteOnly(uint32_t members) const { return !PublicOpen(members); }

  // While public, enforce the reservation at the service itself, including
  // simultaneous joins through cached search results. Never enlarge a public
  // lobby to expose its reserved seats.
  uint32_t MemberLimit(uint32_t members) const {
    return PublicOpen(members) ? PublicCapacity() : total;
  }
};

}  // namespace ssf2t::online
