#include "save_states/native_entry.h"
#include "save_states/runtime.h"
#include "netplay/guest_simulation.h"
#include "netplay/fight_snapshot.h"
#include "character/fighter_identity.h"

#if SSF2T_TITLE_UPDATE_IMAGE

namespace ssf2t::save_states {
namespace { using G = netplay::TitleUpdate023Netplay; }
bool BeginDirectMatch(PPCContext& ctx, uint8_t* base, const Archive& archive) {
  if (archive.guest_snapshot.size() < netplay::kArenaSaveSize || base[G::kNetActive] ||
      base[G::kGameMode] != 0) return false;
  const auto work = LoadBE32(base, G::kFightWork);
  const auto block = LoadBE32(base, G::kFighterBlockPointer);
  if (!netplay::PointerUsable(work) || !netplay::PointerUsable(block)) return false;
  const auto* state = archive.guest_snapshot.data();
  if (archive.guest_snapshot.size() < netplay::kSimBlobSize + netplay::HostStateBytes()) return false;
  netplay::LoadHostState(state + netplay::kSimBlobSize);
  for (int side = 0; side < 2; ++side) {
    auto identity = character::FighterIdentity::kGuest;
    if (archive.metadata.character[side] == 17) identity = character::FighterIdentity::kEvilRyu;
    if (archive.metadata.character[side] == 18) identity = character::FighterIdentity::kViolentKen;
    character::SetRequestedIdentity(side, identity);
  }
  // Recreate local resource ownership through the title's load transition.
  // Only fixed scalar fields are copied before resources exist in this process.
  *GuestHost(base, work + 901) = archive.metadata.difficulty;
  GuestStoreBE16(base, work + 1152, archive.metadata.stage);
  GuestStoreBE16(base, work + 1232, archive.metadata.campaign);
  for (auto offset : netplay::kFighterOffsets) {
    for (auto field : {0x382u, 0x39du, 0x3b1u, 0x3b6u, 0x3c1u})
      *GuestHost(base, block + offset + field) = state[offset + field];
  }
  (void)ctx;
  return true;
}
void PrepareNativeEntry(PPCContext&, uint8_t* base) {
  MenuInitialization(base, true, [&] {
    // A normal campaign must use the title's own initialization, RNG and
    // control configuration. Persistent loads restore only after its local
    // resources are ready; no menu snapshot is reapplied to ordinary play.
    return netplay::NetplayCodeMatches<G>(base) &&
           netplay::PointerUsable(LoadBE32(base, G::kArenaPointer)) &&
           netplay::PointerUsable(LoadBE32(base, G::kFightWork));
  });
}
}
#else
namespace ssf2t::save_states {
void PrepareNativeEntry(PPCContext&, uint8_t*) {}
bool BeginDirectMatch(PPCContext&, uint8_t*, const Archive&) { return false; }
}
#endif
