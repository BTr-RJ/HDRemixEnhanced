#include <cstdint>

#include <rex/hook.h>

#include "character/akuma_navigation.h"
#include "character/host_rollback.h"
#include "character/secret_select.h"
#include "character/roster_cells.h"
#include "character/ultra_navigation.h"
#include "guest_memory.h"
#include "netplay/fight_snapshot.h"
#include "netplay/guest_netplay.h"
#include "player_match_guest.h"
#include "title_update_image.h"

namespace ssf2t::character {
namespace {

struct Base013Move {
  static constexpr uint32_t kPad = 0x83CD52B7;
  static constexpr uint32_t kLive = 0x83CA6C9C;
  static constexpr uint32_t kSpecial = 0x83C133A8;
  static constexpr uint32_t kMode = 0x83CA294F;
  static constexpr uint32_t kHdStyle = 0x83A3876D;
  static constexpr uint32_t kSelected = 0x83CD52CE;
};

struct TitleUpdate023Move {
  static constexpr uint32_t kPad = 0x83CD57CF;
  static constexpr uint32_t kLive = 0x83CA71B4;
  static constexpr uint32_t kSpecial = 0x83C13428;
  static constexpr uint32_t kMode = 0x83CA2E67;
  static constexpr uint32_t kHdStyle = 0x83A387E5;
  static constexpr uint32_t kSelected = 0x83CD57E6;
  static constexpr uint32_t kSharedSelectPads = 0x83C13430;
  static constexpr uint32_t kOnlineMoves = 0x83A2D210;
  static constexpr uint32_t kOnlineSelectMoves = 0x83A2D298;
};

constexpr uint32_t kSideOffset = 0x381;
constexpr uint8_t kUpBit = 0x8;
constexpr uint8_t kDownBit = 0x4;
constexpr uint8_t kLeftBit = 0x2;
constexpr uint8_t kRightBit = 0x1;

AkumaNavigation g_navigation;

struct PendingMove {
  bool valid = false;
  int side = 0;
  uint8_t live = 0;
  NavDirection direction = NavDirection::kUp;
  SelectLayout layout = SelectLayout::kArcade;
};

template <typename G, typename S>
PendingMove ReadMove(const PPCContext& ctx, const uint8_t* base) {
  PendingMove move;
  const uint8_t pad = *GuestHost(base, S::kPad);
  const bool up = (pad & kUpBit) != 0;
  const bool down = !up && (pad & kDownBit) != 0;
  if (!SecretCellsFor(*GuestHost(base, G::kGameMode)).akuma || ctx.r3.u32 != 0 || (!up && !down)) return move;
  const uint32_t work = LoadBE32(GuestHost(base, G::kFightWork + 4), 0);
  if (work < 0x10000 || work >= 0xFFFF0000u) return move;
  move.side = *GuestHost(base, work + kSideOffset);
  if (move.side < 0 || move.side > 1) return move;
  move.live = *GuestHost(base, S::kLive + move.side);
  move.direction = up ? NavDirection::kUp : NavDirection::kDown;
  move.layout = SelectLayoutForMode(*GuestHost(base, S::kMode));
  move.valid = true;
  return move;
}

// The Classic move table sends every direction from id 32 to Ryu, so the host keeps the side on the cell.
template <typename G, typename S>
int ClassicAkumaSide(const PPCContext& ctx, const uint8_t* base) {
  if (!ClassicStyle(*GuestHost(base, S::kHdStyle)) || !SecretCellsFor(*GuestHost(base, G::kGameMode)).akuma) {
    return kNoColumn;
  }
  const uint32_t work = LoadBE32(GuestHost(base, G::kFightWork + 4), 0);
  if (ctx.r3.u32 != 0 || work < 0x10000 || work >= 0xFFFF0000u) return kNoColumn;
  const int side = *GuestHost(base, work + kSideOffset);
  if (side < 0 || side > 1 || *GuestHost(base, S::kLive + side) != kAkumaSelect) return kNoColumn;
  return side;
}

template <typename G, typename S>
void NavigateAkuma(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  const PendingMove move = ReadMove<G, S>(ctx, base);
  const int held_side = ClassicAkumaSide<G, S>(ctx, base);
  original(ctx, base);
  const uint8_t hd_style = *GuestHost(base, S::kHdStyle);
  const bool classic = ClassicStyle(hd_style);
  uint8_t next = 0;
  if (move.valid && g_navigation.Resolve(true, move.layout, move.side, move.live, move.direction, next)) {
    *(base + S::kLive + move.side) = next;
    *(base + S::kSpecial + move.side) = next == kAkumaSelect ? 1 : 0;
    // The cursor step sends live back unless the hover says Akuma, and the hover follows this byte within the tick.
    if (classic) StoreBE16(base, S::kSelected, next);
    return;
  }
  if (held_side == kNoColumn) return;
  *(base + S::kLive + held_side) = kAkumaSelect;
  StoreBE16(base, S::kSelected, kAkumaSelect);
}

bool ReadUltraDirection(uint8_t pad, PadDirection& direction) {
  if ((pad & kUpBit) != 0) direction = PadDirection::kUp;
  else if ((pad & kDownBit) != 0) direction = PadDirection::kDown;
  else if ((pad & kLeftBit) != 0) direction = PadDirection::kLeft;
  else if ((pad & kRightBit) != 0) direction = PadDirection::kRight;
  else return false;
  return true;
}

// Returns true when an Ultra cell consumed the move and the guest handler must not run.
template <typename G, typename S>
bool NavigateUltra(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  const uint8_t game_mode = *GuestHost(base, G::kGameMode);
  const SecretCells cells = SecretCellsFor(game_mode);
  if ((!cells.evil_ryu && !cells.violent_ken) || ctx.r3.u32 != 0) return false;
  PadDirection direction;
  if (!ReadUltraDirection(*GuestHost(base, S::kPad), direction)) return false;
  const uint32_t work = LoadBE32(GuestHost(base, G::kFightWork + 4), 0);
  if (work < 0x10000 || work >= 0xFFFF0000u) return false;
  const int side = *GuestHost(base, work + kSideOffset);
  if (side < 0 || side > 1) return false;

  const UltraMove move = GlobalUltraNavigation().Resolve(cells.evil_ryu, cells.violent_ken, side,
                                                         *GuestHost(base, S::kLive + side), direction);
  if (move.action == UltraMoveAction::kNone) return false;
  if (move.action == UltraMoveAction::kEnter) original(ctx, base);
  *(base + S::kLive + side) = move.live;
  *(base + S::kSpecial + side) = 0;
  return true;
}

template <typename G, typename S>
void NavigateSelect(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  if (NavigateUltra<G, S>(ctx, base, original)) return;
  NavigateAkuma<G, S>(ctx, base, original);
}

#if SSF2T_TITLE_UPDATE_IMAGE
void NavigateCompactRoster(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  using S = TitleUpdate023Move;
  using G = netplay::TitleUpdate023Netplay;
  const uint8_t game_mode = *GuestHost(base, G::kGameMode);
  const SecretCells cells = SecretCellsFor(game_mode);
  const uint32_t work = LoadBE32(base, G::kFightWork + 4);
  if (!cells.any() || ctx.r3.u32 != 0 || work < 0x10000 || work >= 0xFFFF0000u) return original(ctx, base);
  const int side = *GuestHost(base, work + kSideOffset);
  if (side > 1) return original(ctx, base);

  const auto layout = SelectLayoutForMode(game_mode);
  const bool arcade = layout == SelectLayout::kArcade;
  const bool classic = ClassicStyle(*GuestHost(base, S::kHdStyle));
  auto& ultra = GlobalUltraNavigation();
  if ((ultra.OnEvilRyu(side) && !cells.evil_ryu) || (ultra.OnViolentKen(side) && !cells.violent_ken)) ultra.Leave(side);
  uint8_t* live = GuestHost(base, S::kLive + side);
  const uint8_t current = *live;
  const bool on_akuma = current == kAkumaSelect && cells.akuma;
  const bool on_evil = ultra.OnEvilRyu(side);
  const bool on_violent = ultra.OnViolentKen(side);
  const bool on_secret = on_akuma || on_evil || on_violent;
  PadDirection direction;
  const bool moved = ReadUltraDirection(*GuestHost(base, S::kPad), direction);

  struct Cell {
    uint8_t live;
    FighterIdentity carrier;
    bool available;
  };
  const Cell akuma{kAkumaSelect, FighterIdentity::kGuest, cells.akuma};
  const Cell evil{kEvilRyuCarrierLive, FighterIdentity::kEvilRyu, cells.evil_ryu};
  const Cell violent{kViolentKenCarrierLive, FighterIdentity::kViolentKen, cells.violent_ken};
  const Cell top{arcade ? uint8_t(9) : uint8_t(17), FighterIdentity::kGuest, true};
  const Cell middle{9, FighterIdentity::kGuest, true};
  const Cell bottom{8, FighterIdentity::kGuest, true};
  Cell target{current, FighterIdentity::kGuest, false};

  if (moved && !on_secret && direction == PadDirection::kRight) {
    if (current == top.live) target = arcade && !akuma.available ? evil : akuma;
    else if (!arcade && current == middle.live) target = evil;
    else if (current == bottom.live) target = violent;
  } else if (moved && on_akuma) {
    if (direction == PadDirection::kLeft) target = top;
    else if (direction == PadDirection::kRight && arcade) target = evil;
    else if (direction == PadDirection::kDown) target = !arcade && evil.available ? evil : violent.available ? violent : bottom;
  } else if (moved && on_evil) {
    if (direction == PadDirection::kLeft) target = arcade && akuma.available ? akuma : middle;
    else if (direction == PadDirection::kDown) target = violent.available ? violent : bottom;
    else if (direction == PadDirection::kUp && !arcade) target = akuma.available ? akuma : top;
  } else if (moved && on_violent) {
    if (direction == PadDirection::kLeft) target = bottom;
    else if (direction == PadDirection::kUp) target = evil.available ? evil : akuma.available ? akuma : middle;
  }

  // The guest's direction handler owns native cells and its usual side effects.
  if (!on_secret || !moved) original(ctx, base);
  if (target.available) {
    ultra.Highlight(side, target.carrier);
    *live = target.live;
  } else if (on_secret) {
    *live = current;
  } else if (*live == kAkumaSelect && moved) {
    // The native grid has an upward shortcut from under the old portrait on the map.
    const int column = TopRowColumn(layout, current);
    *live = column == kNoColumn ? current : BottomRowAt(layout, column);
  } else {
    return;
  }
  *GuestHost(base, S::kSpecial + side) = *live == kAkumaSelect ? 1 : 0;
  if (classic && (on_akuma || *live == kAkumaSelect)) StoreBE16(base, S::kSelected, *live);
}
#endif

}  // namespace

AkumaNavigation& GlobalAkumaNavigation() { return g_navigation; }

}  // namespace ssf2t::character

REX_EXTERN(__imp__base013_sub_82243D78);
REX_HOOK_RAW(base013_sub_82243D78) {
  ssf2t::character::NavigateSelect<ssf2t::netplay::Base013Netplay, ssf2t::character::Base013Move>(
      ctx, base, __imp__base013_sub_82243D78);
}

#if SSF2T_TITLE_UPDATE_IMAGE
REX_EXTERN(__imp__tu023_sub_82244728);
REX_HOOK_RAW(tu023_sub_82244728) {
  using namespace ssf2t;
  using namespace ssf2t::character;
  using S = TitleUpdate023Move;
  const uint8_t mode = *GuestHost(base, S::kMode);
  if (!OnlineSelectMode(mode) || SecretCellsFor(mode).akuma) return __imp__tu023_sub_82244728(ctx, base);
  // This TU023 caller ORs the two directional inputs and runs the native
  // movement and portrait updates for both slots. Remove only the blocked
  // player's Up before it can also advance the other portrait.
  const auto layout = SelectLayoutForMode(mode);
  const uint16_t first = LoadBE16(base, S::kSharedSelectPads);
  const uint16_t second = LoadBE16(base, S::kSharedSelectPads + 2);
  const bool block_first = BlocksNativeAkumaMove(layout, *GuestHost(base, S::kLive), (first & kUpBit) != 0);
  const bool block_second = BlocksNativeAkumaMove(layout, *GuestHost(base, S::kLive + 1), (second & kUpBit) != 0);
  if (!block_first && !block_second) return __imp__tu023_sub_82244728(ctx, base);
  if (block_first) StoreBE16(base, S::kSharedSelectPads, uint16_t(first & ~kUpBit));
  if (block_second) StoreBE16(base, S::kSharedSelectPads + 2, uint16_t(second & ~kUpBit));
  __imp__tu023_sub_82244728(ctx, base);
  if (block_first) StoreBE16(base, S::kSharedSelectPads, first);
  if (block_second) StoreBE16(base, S::kSharedSelectPads + 2, second);
}

REX_EXTERN(__imp__tu023_sub_82243DE0);
REX_HOOK_RAW(tu023_sub_82243DE0) {
  using namespace ssf2t;
  using namespace ssf2t::character;
  using G = netplay::TitleUpdate023Netplay;
  using S = TitleUpdate023Move;
  const auto navigate = [&] {
    ssf2t::character::NavigateCompactRoster(ctx, base, __imp__tu023_sub_82243DE0);
  };
  const uint8_t mode = *GuestHost(base, S::kMode);
  const uint32_t work = LoadBE32(base, G::kFightWork + 4);
  if (!OnlineSelectMode(mode) || SecretCellsFor(mode).akuma ||
      !netplay::PlausibleGuestPointer(work)) return navigate();
  const uint8_t side = *GuestHost(base, work + kSideOffset);
  if (side > 1) return navigate();
  uint8_t& live = *GuestHost(base, S::kLive + side);
  const uint8_t before = live;
  PadDirection direction;
  if (before <= kAkumaSelect && ReadUltraDirection(*GuestHost(base, S::kPad), direction)) {
    // TU023 has two online movement tables. Read the destination before the
    // guest updates the fighter, portrait and name, including the alternate caller.
    const uint32_t table = *GuestHost(base, S::kHdStyle) && ctx.r3.u32 == 0
                               ? S::kOnlineSelectMoves : S::kOnlineMoves;
    const auto destination = *GuestHost(base, table + uint32_t(before) * 4 + uint32_t(direction));
    if (destination == kAkumaSelect ||
        BlocksNativeAkumaMove(SelectLayoutForMode(mode), before, direction == PadDirection::kUp)) {
      // The caller queues the portrait update using the same direction byte.
      *GuestHost(base, S::kPad) &= 0xF0;
      return;
    }
  }
  navigate();
  if (live == kAkumaSelect) {
    live = before == kAkumaSelect ? uint8_t{0} : before;
    *GuestHost(base, S::kSpecial + side) = 0;
    if (ClassicStyle(*GuestHost(base, S::kHdStyle))) StoreBE16(base, S::kSelected, live);
  }
}
#endif
