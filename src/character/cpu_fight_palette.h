#pragma once

#include <cstdint>
#include <optional>
#include <random>
#include <string_view>

#include <rex/logging.h>

#include "character/evil_ryu_palette.h"
#include "character/select_activity.h"
#include "character/versus_cpu.h"
#include "netplay/fight_snapshot.h"

namespace ssf2t::character {

// Host-side state used only while drawing the offline CPU opponent.
inline std::optional<uint8_t> cpu_fight_palette;
inline bool cpu_fight_palette_pending = false;

inline void BeginCpuFightPalette() {
  cpu_fight_palette.reset();
  cpu_fight_palette_pending = true;
}

inline int CpuPaletteSide(uint8_t mode, const netplay::GuestMemory& memory, uint32_t block) {
  if (mode == kLocalVersusGameMode) return GlobalVersusCpu().SideIn(mode);
  if (mode != kArcadeGameMode && mode != kTrainingGameMode) return -1;
  const bool p1_human = memory.U8(block + netplay::kFighterOffsets[0] + kFighterHumanOffset) != 0;
  const bool p2_human = memory.U8(block + netplay::kFighterOffsets[1] + kFighterHumanOffset) != 0;
  if (p1_human == p2_human) return -1;
  return p1_human ? 1 : 0;
}

template <typename H, typename Draw>
void DrawCpuFightPalette(uint8_t* base, std::string_view palette, Draw draw) {
  using Game = typename H::Netplay;
  const netplay::GuestMemory memory{base};
  const auto mode = memory.U8(Game::kGameMode);
  if ((palette != "classic" && palette != "random") || OnlineSelectMode(mode) || CharacterSelectActive() ||
      memory.U32(Game::kStateFunction) != Game::kFightLoop) return draw();
  if (palette == "random" && !cpu_fight_palette && !cpu_fight_palette_pending) return draw();

  const uint32_t block = memory.U32(Game::kFighterBlockPointer);
  if (!netplay::PlausibleGuestPointer(block)) return draw();
  const int side = CpuPaletteSide(mode, memory, block);
  if (side < 0) return draw();

  uint8_t& colour = *GuestHost(base, side == 0 ? H::kColourP1 : H::kColourP2);
  const uint8_t saved = colour;
  uint8_t selected = 8;  // TU023's native jab slot is the classic CPU palette.
  if (palette == "classic" || !cpu_fight_palette) {
    const int cpu = netplay::FighterCharacter(memory, block + netplay::kFighterOffsets[side]);
    const int human = netplay::FighterCharacter(memory, block + netplay::kFighterOffsets[1 - side]);
    const auto human_colour = memory.U8(side == 0 ? H::kColourP2 : H::kColourP1);
    const bool mirror = cpu >= 0 && cpu == human;
    if (palette == "random") {
      static std::mt19937 engine(std::random_device{}());
      selected = uint8_t(std::uniform_int_distribution<int>(0, kPaletteColours - 1)(engine));
      if (mirror && selected == human_colour) selected = uint8_t((selected + 1) % kPaletteColours);
      cpu_fight_palette = selected;
      cpu_fight_palette_pending = false;
      REXLOG_DEBUG("CPU opponent palette drawn for fight: side={} colour={}", side + 1, int(selected));
    } else if (mirror && selected == human_colour) {
      selected = saved;
    }
  }
  if (palette == "random") selected = *cpu_fight_palette;

  // This substitution lives inside the native draw and never reaches a game update.
  colour = selected;
  draw();
  colour = saved;
}

}  // namespace ssf2t::character
