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
  puts("Offline palettes: 10 slots, VS, fight, rounds, mirrors, restore and rematch passed");
}
