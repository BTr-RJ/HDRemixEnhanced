#include "character/akuma.h"
#include "character/akuma_bug_fixes.h"
#include "character/ultra_fighters.h"

namespace ssf2t::character {

REXCVAR_DEFINE_BOOL(ssf2t_enable_akuma, kDefaultEnableAkuma, "SSF2T",
                    "Enable the original HD Remix Akuma without the secret input sequence");
REXCVAR_DEFINE_BOOL(ssf2t_akuma_bug_fixes, kDefaultAkumaBugFixes, "SSF2T",
                    "Fix the unintended HD Remix Akuma behaviors documented by David Sirlin");
REXCVAR_DEFINE_BOOL(ssf2t_enable_ultra_fighters, kDefaultEnableUltraFighters, "SSF2T",
                    "Enable Evil Ryu and Violent Ken as selectable fighters");

bool AkumaEnabled() { return REXCVAR_GET(ssf2t_enable_akuma); }
REXCVAR_DEFINE_BOOL(ssf2t_enable_evil_ryu, false, "SSF2T", "Enable Evil Ryu");
REXCVAR_DEFINE_BOOL(ssf2t_enable_violent_ken, false, "SSF2T", "Enable Violent Ken");

// A direct launch can precede the first save by the new Marquee.
bool EvilRyuEnabled() {
  return REXCVAR_GET(ssf2t_enable_ultra_fighters) || REXCVAR_GET(ssf2t_enable_evil_ryu);
}
bool ViolentKenEnabled() {
  return REXCVAR_GET(ssf2t_enable_ultra_fighters) || REXCVAR_GET(ssf2t_enable_violent_ken);
}
bool UltraFightersEnabled() { return EvilRyuEnabled() || ViolentKenEnabled(); }

}  // namespace ssf2t::character
