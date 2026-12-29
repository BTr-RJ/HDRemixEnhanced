#pragma once

#include <cstdint>
#include <optional>
#include <random>
#include <string_view>

#include <rex/logging.h>

#include "character/evil_ryu_palette.h"
#include "character/offline_palette.h"
#include "character/select_activity.h"
#include "character/versus_cpu.h"
#include "netplay/fight_snapshot.h"

namespace ssf2t::character {

inline OfflinePalette offline_palette;

inline int CpuPaletteSide(uint8_t mode, const netplay::GuestMemory& memory, uint32_t block) {
  if (mode == kLocalVersusGameMode) return GlobalVersusCpu().SideIn(mode);
  if (mode != kArcadeGameMode && mode != kTrainingGameMode) return -1;
  const bool p1_human = memory.U8(block + netplay::kFighterOffsets[0] + kFighterHumanOffset) != 0;
  const bool p2_human = memory.U8(block + netplay::kFighterOffsets[1] + kFighterHumanOffset) != 0;
  if (p1_human == p2_human) return -1;
  return p1_human ? 1 : 0;
}

template <typename H, typename Draw>
void DrawCpuFightPalette(uint8_t* base, std::string_view palette, bool player_classic,
                         OfflinePalettePass pass, Draw draw) {
  using Game = typename H::Netplay;
  const netplay::GuestMemory memory{base};
  const auto mode = memory.U8(Game::kGameMode);
  if (OnlineSelectMode(mode)) return draw();
  player_classic = player_classic && mode == kArcadeGameMode && ClassicStyle(memory.U8(0x83A387E5));
  if (!player_classic && palette != "classic" && palette != "random") return draw();
  if (pass == OfflinePalettePass::kResults) {
    // TU023 clears both fighter human flags before the result screen. Replay
    // the effective P1/P2 colours, without consulting those expired flags.
    if (!offline_palette.displayed) return draw();
    auto& p1 = *GuestHost(base, H::kColourP1);
    auto& p2 = *GuestHost(base, H::kColourP2);
    DrawColours restore{p1, p2};
    p1 = (*offline_palette.displayed)[0];
    p2 = (*offline_palette.displayed)[1];
    return draw();
  }
  // The sprite callback also runs on every VS frame. Never count those draws as round starts.
  if (pass == OfflinePalettePass::kFight && (memory.U32(0x83A2130C) == 3 || CharacterSelectActive() ||
              memory.U32(Game::kStateFunction) != Game::kFightLoop)) return draw();
  const uint32_t block = memory.U32(Game::kFighterBlockPointer);
  if (!netplay::PlausibleGuestPointer(block)) return draw();
  const int side = CpuPaletteSide(mode, memory, block);
  if (side < 0) {
    // TU023 clears both human flags before the final KO presentation ends.
    // Keep the colours already drawn until Results takes over; do not infer
    // new roles or consume another random choice from the expired fighters.
    if (pass == OfflinePalettePass::kFight && memory.U32(0x83A2130C) == 0 &&
        offline_palette.displayed &&
        memory.U8(block + netplay::kFighterOffsets[0] + kFighterHumanOffset) == 0 &&
        memory.U8(block + netplay::kFighterOffsets[1] + kFighterHumanOffset) == 0) {
      auto& p1 = *GuestHost(base, H::kColourP1);
      auto& p2 = *GuestHost(base, H::kColourP2);
      DrawColours restore{p1, p2};
      p1 = (*offline_palette.displayed)[0];
      p2 = (*offline_palette.displayed)[1];
      return draw();
    }
    return draw();
  }

  const auto colour = [&](int player) -> uint8_t& {
    const bool fighter_colour = pass == OfflinePalettePass::kSelect || pass == OfflinePalettePass::kVs;
    const auto address = fighter_colour ? block + netplay::kFighterOffsets[player] + 0x3B1
                                        : (player == 0 ? H::kColourP1 : H::kColourP2);
    return *GuestHost(base, address);
  };
  DrawColours colours{colour(1 - side), colour(side)};
  if (player_classic) colours.human = 8;
  const auto cpu = netplay::FighterCharacter(memory, block + netplay::kFighterOffsets[side]);
  const auto human = netplay::FighterCharacter(memory, block + netplay::kFighterOffsets[1 - side]);
  const bool mirror = cpu >= 0 && cpu == human;
  const bool vs = pass == OfflinePalettePass::kVs;
  const bool first = (vs || pass == OfflinePalettePass::kFight) &&
                     (!offline_palette.choice || vs != offline_palette.preview);
  colours.cpu = offline_palette.ForDraw(pass, palette, colours.cpu, colours.human, mirror, kPaletteColours, [] {
    static std::mt19937 engine(std::random_device{}());
    return uint8_t(std::uniform_int_distribution<int>(0, kPaletteColours - 1)(engine));
  });
  if (player_classic && mirror && colours.cpu == colours.human) colours.cpu = (colours.cpu + 1) % kPaletteColours;
  if (pass == OfflinePalettePass::kFight)
    offline_palette.displayed = std::array<uint8_t, 2>{colour(0), colour(1)};
  if (first && offline_palette.choice)
    REXLOG_DEBUG("Offline palette: vs={} cpuSide={} cpu={} player={}", vs, side + 1, int(colours.cpu), int(colours.human));
  draw();
}

}  // namespace ssf2t::character
