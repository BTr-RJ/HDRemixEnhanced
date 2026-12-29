#include "character/cpu_fight_palette.h"
#include <cstdio>
#include <cstring>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#endif

namespace ssf2t::character {
bool selecting = false;
bool CharacterSelectActive() { return selecting; }
VersusCpuOpponent& GlobalVersusCpu() { static VersusCpuOpponent cpu; return cpu; }
}
struct Game {
  static constexpr uint32_t kGameMode = 0x100;
  static constexpr uint32_t kFighterBlockPointer = 0x104;
  static constexpr uint32_t kStateFunction = 0x108;
  static constexpr uint32_t kFightLoop = 0x200;
};
struct Image {
  using Netplay = Game;
  static constexpr uint32_t kColourP1 = 0x110;
  static constexpr uint32_t kColourP2 = 0x111;
};
int main() {
  using namespace ssf2t;
  using namespace ssf2t::character;
  constexpr size_t bytes = size_t(1) << 32;
  constexpr uint32_t pages[] = {0, 0x10000, 0x83A21000, 0x83A38000};
#ifdef _WIN32
  auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_NOACCESS));
  if (!base) return 90;
  for (auto page : pages)
    if (!VirtualAlloc(base + page, 0x1000, MEM_COMMIT, PAGE_READWRITE)) return 91;
#else
  auto* base = static_cast<uint8_t*>(mmap(nullptr, bytes, PROT_READ | PROT_WRITE,
      MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
  if (base == MAP_FAILED) return 90;
#endif
  auto set32 = [&](uint32_t at, uint32_t value) { StoreBE32(base, at, value); };
  const uint32_t human0 = 0x10000 + netplay::kFighterOffsets[0] + kFighterHumanOffset;
  const uint32_t human1 = 0x10000 + netplay::kFighterOffsets[1] + kFighterHumanOffset;
  base[Game::kGameMode] = kArcadeGameMode;
  base[0x83A387E5] = 0; // Classic Arcade.
  set32(Game::kFighterBlockPointer, 0x10000);
  set32(Game::kStateFunction, Game::kFightLoop);
  set32(0x83A2130C, 0);
  base[0x10000 + netplay::kFighterOffsets[1] + netplay::kCharacterOffset] = 4;
  int checks = 0;
  auto draw = [&](OfflinePalettePass pass, const char* policy, uint8_t p1, uint8_t p2, bool throws = false) {
    base[Image::kColourP1] = 2; base[Image::kColourP2] = 4;
    std::vector<uint8_t> before;
    for (auto page : pages) before.insert(before.end(), base + page, base + page + 0x1000);
    bool called = false, matched = false;
    try {
      DrawCpuFightPalette<Image>(base, policy, true, pass, [&] {
        called = true;
        matched = base[Image::kColourP1] == p1 && base[Image::kColourP2] == p2;
        if (throws) throw 7;
      });
    } catch (int value) { if (!throws || value != 7) return false; }
    size_t offset = 0;
    for (auto page : pages) {
      if (std::memcmp(before.data() + offset, base + page, 0x1000)) return false;
      offset += 0x1000;
    }
    ++checks;
    return called && matched;
  };
  for (bool random : {false, true}) {
    const char* policy = random ? "random" : "classic";
    const uint8_t cpu = random ? 5 : 8;
    offline_palette = {};
    if (random) offline_palette.choice = cpu;
    base[human0] = 1; base[human1] = 0;
    if (!draw(OfflinePalettePass::kFight, policy, 8, cpu)) return 1;
    // Actual TU023 transition: both human flags clear while presentation is
    // still the fight for about 600 ms, then becomes Results and Continue.
    base[human0] = 0;
    if (!draw(OfflinePalettePass::kFight, policy, 8, cpu)) {
      puts("FAIL: final knockout draw lost the retained fight colours"); return 2;
    }
    if (!draw(OfflinePalettePass::kFight, policy, 8, cpu, true)) return 3;
    for (uint32_t phase : {5u, 6u, 7u}) {
      set32(0x83A2130C, phase);
      if (!draw(OfflinePalettePass::kResults, policy, 8, cpu)) return 4;
    }
    set32(0x83A2130C, 0);
    base[human0] = base[human1] = 1;
    if (!draw(OfflinePalettePass::kFight, policy, 2, 4)) return 5;
    base[human0] = base[human1] = 0;
    selecting = true;
    if (!draw(OfflinePalettePass::kFight, policy, 2, 4)) return 6;
    selecting = false;
    set32(Game::kStateFunction, 0);
    if (!draw(OfflinePalettePass::kFight, policy, 2, 4)) return 7;
    set32(Game::kStateFunction, Game::kFightLoop);
    base[Game::kGameMode] = kOnlineSelectMode;
    if (!draw(OfflinePalettePass::kFight, policy, 2, 4)) return 8;
    base[Game::kGameMode] = kArcadeGameMode;
    offline_palette.BeginFight();
    if (!draw(OfflinePalettePass::kFight, policy, 2, 4)) return 9;
  }
#ifdef _WIN32
  VirtualFree(base, 0, MEM_RELEASE);
#else
  munmap(base, bytes);
#endif
  std::printf("CPU palette adapter: %d draw/restoration cases passed\n", checks);
}
