#include "character/offline_palette.h"
#include <cassert>
#include <cstdio>

int main() {
  using namespace ssf2t::character;
  for (int index = 0; index < 10; ++index) {
    OfflinePalette state;
    uint8_t cpu = 4, player = 2;
    int picks = 0;
    auto choose = [&](bool vs, const char* policy, bool mirror = false) {
      return state.Cpu(vs, policy, cpu, player, mirror, 10, [&] { ++picks; return uint8_t(index); });
    };
    assert(choose(true, "remix") == 4 && picks == 0);
    assert(choose(false, "classic") == 8 && picks == 0);
    state.BeginFight();
    {
      DrawColours backup{player, cpu};
      player = 8;
      cpu = choose(true, "random");
      assert(cpu == index && choose(true, "random") == index);
      state.BeginFight();
      for (int round = 0; round < 3; ++round)
        assert(choose(false, "random") == index && picks == 1);
    }
    assert(player == 2 && cpu == 4);
    assert(choose(true, "random", true) != player && picks == 2);
    assert(choose(false, "random", true) != player && picks == 2);
    state.BeginFight();
    assert(choose(false, "random") == index && picks == 3);
  }
  for (int index = 0; index < 10; ++index) {
    OfflinePalette state;
    int picks = 0;
    auto draw = [&](OfflinePalettePass pass, const char* policy = "random") {
      return state.ForDraw(pass, policy, 4, 2, false, 10,
                           [&] { ++picks; return uint8_t(index); });
    };
    // A cold result screen and selection never invent a random matchup.
    for (int frame = 0; frame < 30; ++frame) {
      assert(draw(OfflinePalettePass::kSelect) == 4);
      assert(draw(OfflinePalettePass::kResults) == 4);
      assert(picks == 0 && !state.choice && !state.preview);
    }
    assert(draw(OfflinePalettePass::kVs) == index && picks == 1);
    state.BeginFight();
    for (int round = 0; round < 3; ++round)
      for (int frame = 0; frame < 120; ++frame)
        assert(draw(OfflinePalettePass::kFight) == index && picks == 1);
    state.displayed = std::array<uint8_t, 2>{8, uint8_t(index)};
    // Results outlive the fighter human flags; colours must remain available
    // independently, with the same P1/P2 order and without another RNG call.
    assert(draw(OfflinePalettePass::kResults) == index);
    assert(state.displayed && (*state.displayed)[0] == 8 && (*state.displayed)[1] == index);
    for (int frame = 0; frame < 60; ++frame) {
      assert(draw(OfflinePalettePass::kResults) == index && picks == 1);
      assert(draw(OfflinePalettePass::kSelect) == 4 && picks == 1);
      assert(!state.displayed);
      assert(!state.preview);
    }
    assert(draw(OfflinePalettePass::kVs) == index && picks == 2);
    state.BeginFight();
    assert(!state.displayed);
    assert(draw(OfflinePalettePass::kResults) == index && state.preview);
    assert(draw(OfflinePalettePass::kFight) == index && picks == 2);
    assert(draw(OfflinePalettePass::kResults, "remix") == 4 && picks == 2);
  }
  puts("Offline palettes: 10 slots, selection, VS, rounds, results, mirrors, restore and rematch passed");
}
