#pragma once

#include <cstdint>

namespace ssf2t::online {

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
