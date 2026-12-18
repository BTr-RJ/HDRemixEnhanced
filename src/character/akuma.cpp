#include "character/akuma.h"

#include <cstdint>

#include <rex/hook.h>

#include "character/akuma_select.h"
#include "character/secret_select.h"
#include "guest_memory.h"
#include "netplay/guest_netplay.h"
#include "title_update_image.h"

namespace ssf2t::character {

REXCVAR_DEFINE_BOOL(ssf2t_enable_akuma, false, "SSF2T",
                    "Enable the original HD Remix Akuma without the secret input sequence");

bool AkumaEnabled() { return REXCVAR_GET(ssf2t_enable_akuma); }

namespace {

template <typename G, uint32_t kCommitReturn, uint32_t kWindowReturn>
void UnlockAkuma(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  const uint32_t caller = uint32_t(ctx.lr);
  original(ctx, base);
  if (LoadBE32(base, G::kStateFunction) != G::kFightLoop) return;
  const uint8_t game_mode = *GuestHost(base, G::kGameMode);
  const bool online = OnlineSelectMode(game_mode);
  // The same query also controls the trial roster, confirmation and timeout defaults. Keep the actual
  // license result for those online calls. Only the guest's Akuma window and commit use the room's choice.
  if (online && caller != kCommitReturn && caller != kWindowReturn) return;
  ctx.r3.u64 = AkumaUnlockFor(online, SecretCellsFor(game_mode).akuma, ctx.r3.u32);
}

}  // namespace
}  // namespace ssf2t::character

REX_EXTERN(__imp__base013_sub_823C9668);
REX_HOOK_RAW(base013_sub_823C9668) {
  ssf2t::character::UnlockAkuma<ssf2t::netplay::Base013Netplay, 0x822408B8, 0x82245338>(
      ctx, base, __imp__base013_sub_823C9668);
}

#if SSF2T_TITLE_UPDATE_IMAGE
REX_EXTERN(__imp__tu023_sub_823C9C60);
REX_HOOK_RAW(tu023_sub_823C9C60) {
  ssf2t::character::UnlockAkuma<ssf2t::netplay::TitleUpdate023Netplay, 0x822409E8, 0x822453A0>(
      ctx, base, __imp__tu023_sub_823C9C60);
}
#endif
