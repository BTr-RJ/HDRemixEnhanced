#include "save_states/native_entry.h"
#include "save_states/runtime.h"
#include "save_states/guest_input.h"
#include "netplay/guest_simulation.h"
#include <rex/logging.h>
#include <cstring>

#if SSF2T_TITLE_UPDATE_IMAGE
REX_EXTERN(__imp__tu023_sub_823E97F8);
REX_EXTERN(__imp__tu023_sub_8223DEE0);

namespace ssf2t::save_states {
namespace {
using G = netplay::TitleUpdate023Netplay;
// Volatile initialization of this runtime, captured before any game starts.
// It never enters an archive, source package or disk cache. Resource pointers
// are valid only for the current process and its unchanged arena allocation.
std::vector<uint8_t> initial;
uint8_t* owner = nullptr;
uint32_t arena = 0;
const netplay::GuestCalls calls{__imp__tu023_sub_823E97F8, __imp__tu023_sub_8223DEE0};
struct ContextGuard { PPCContext& ctx; PPCContext saved; ~ContextGuard() { ctx = saved; } };
}
void ClearNativeEntry() { initial.clear(); owner = nullptr; arena = 0; }
void CaptureNativeEntry(PPCContext& ctx, uint8_t* base) {
  MenuInitialization(base, false, [&] {
    if (!initial.empty()) return true;
    if (!netplay::NetplayCodeMatches<G>(base)) return false;
    const uint32_t current = LoadBE32(base, G::kArenaPointer);
    if (!netplay::PointerUsable(current)) return false;
    ContextGuard guard{ctx, ctx};
    netplay::GuestSimulation<G> simulation(ctx, base, calls, netplay::FrameKind::kRollbackFrame);
    if (!simulation.Save(initial)) return false;
    owner = base; arena = current;
    REXLOG_DEBUG("Save States captured volatile menu initialization");
    return true;
  });
}
void PrepareNativeEntry(PPCContext& ctx, uint8_t* base) {
  MenuInitialization(base, true, [&] {
    if (initial.empty() || owner != base || arena != LoadBE32(base, G::kArenaPointer)) return false;
    ContextGuard guard{ctx, ctx};
    const uint32_t work = LoadBE32(base, G::kFightWork);
    if (!netplay::PointerUsable(work)) return false;
    const uint8_t difficulty = *GuestHost(base, work + 901), style = base[0x83A387E5], mode = base[G::kGameMode];
    // SetGameDifficulty writes both the fight field and this menu option.
    // The native load callback restores the latter as part of its globals.
    const uint8_t difficulty_option = base[G::kButtonConfigB + 16];
    const uint8_t button_flag = base[G::kButtonConfigFlag];
    uint8_t buttons[2][2][netplay::kButtonConfigBytes];
    for (unsigned table = 0; table < 2; ++table)
      for (unsigned side = 0; side < 2; ++side)
        std::memcpy(buttons[table][side], base + netplay::ButtonConfigAddress<G>(table != 0, side), netplay::kButtonConfigBytes);
    FrameInput controls{};
    if (!CaptureInput(base, controls)) return false;
    std::array<uint32_t, 33> random{};
    for (uint32_t i = 0; i < random.size(); ++i) random[i] = LoadBE32(base, G::kRngState + i * 4);
    netplay::GuestSimulation<G> simulation(ctx, base, calls, netplay::FrameKind::kRollbackFrame);
    if (!simulation.Load(initial)) return false;
    // These settings were just selected by the native menu. They do not come
    // from a memory image or pointer supplied by a save file.
    *GuestHost(base, work + 901) = difficulty; base[0x83A387E5] = style; base[G::kGameMode] = mode;
    base[G::kButtonConfigB + 16] = difficulty_option;
    base[G::kButtonConfigFlag] = button_flag;
    for (unsigned table = 0; table < 2; ++table)
      for (unsigned side = 0; side < 2; ++side)
        std::memcpy(base + netplay::ButtonConfigAddress<G>(table != 0, side), buttons[table][side], netplay::kButtonConfigBytes);
    for (uint32_t i = 0; i < random.size(); ++i) StoreBE32(base, G::kRngState + i * 4, random[i]);
    return ApplyInput(base, controls);
  });
}
}
#else
namespace ssf2t::save_states {
void ClearNativeEntry() {}
void CaptureNativeEntry(PPCContext&, uint8_t*) {}
void PrepareNativeEntry(PPCContext&, uint8_t*) {}
}
#endif
