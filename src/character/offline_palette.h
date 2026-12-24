#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace ssf2t::character {

// A draw-only choice. TU023 may clear the round counters either side of the VS screen.
struct OfflinePalette {
  std::optional<uint8_t> choice;
  bool preview = false;

  void BeginFight() {
    if (!preview) choice.reset();
  }

  template<class Pick>
  uint8_t Cpu(bool vs, std::string_view policy, uint8_t native, uint8_t human,
              bool mirror, int count, Pick pick) {
    if (vs && !preview) choice.reset();
    preview = vs;
    if (policy != "classic" && policy != "random") return native;
    if (!choice) {
      uint8_t colour = policy == "classic" ? 8 : pick();
      if (mirror && colour == human) {
        colour = policy == "classic" && native != human ? native : uint8_t((colour + 1) % count);
      }
      choice = colour;
    }
    return *choice;
  }
};

struct DrawColours {
  uint8_t &human, &cpu;
  const uint8_t old_human = human, old_cpu = cpu;
  ~DrawColours() { human = old_human; cpu = old_cpu; }
};
}  // namespace ssf2t::character
