#include <array>
#include <cstdio>
#include <stdexcept>

#include "character/cursor_presentation.h"

using namespace ssf2t;
using namespace ssf2t::character;

int main() {
  int failures = 0, checks = 0;
  auto check = [&](bool ok, const char* description) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL %s\n", description); }
  };
  // The physical Windows/Android desync was exactly this 144 -> 137 shift.
  check(PresentedCursor(SelectLayout::kVersus, {144, 48}, false, false, false, true).x == 137,
        "desktop retains the compact bracket position");
  check(PresentedCursor(SelectLayout::kVersus, {144, 48}, false, false, false, false).x == 144,
        "Android retains the original bracket position");
  for (const auto layout : {SelectLayout::kArcade, SelectLayout::kVersus}) {
    for (int character = 0; character < 4; ++character) {
      for (const bool compact : {false, true}) {
        for (int column = 0; column < 10; ++column) {
          const CursorPosition native{int16_t(80 + column * 32), 48};
          const auto shown = PresentedCursor(layout, native, character == 1, character == 2,
                                              character == 3, compact);
          if (character == 2) check(shown.y == 16, "Violent Ken stays on the bottom row");
          if (character == 1) check(shown.y == 48, "Evil Ryu stays on the top row");
          std::array<uint8_t, 128> memory{};
          for (size_t i = 0; i < memory.size(); ++i) memory[i] = uint8_t(i * 71);
          constexpr uint32_t sprite = 32;
          StoreBE16(memory.data(), sprite + 12, uint16_t(native.x - 3));
          StoreBE16(memory.data(), sprite + 14, uint16_t(native.y + 5));
          const auto snapshot = memory;
          {
            const CursorSpriteLoan loan(memory.data(), sprite, native, shown);
            check(int16_t(LoadBE16(memory.data(), sprite + 12)) == shown.x - 3 &&
                  int16_t(LoadBE16(memory.data(), sprite + 14)) == 2 * native.y + 5 - shown.y,
                  "drawing preserves sprite offsets for both sides and every cell");
          }
          check(memory == snapshot, "all simulation bytes unchanged after drawing");
          try {
            const CursorSpriteLoan loan(memory.data(), sprite, native, shown);
            throw std::runtime_error("draw aborted");
          } catch (const std::runtime_error&) {}
          check(memory == snapshot, "aborted drawing restores every byte");
        }
      }
    }
  }
  std::printf("Cursor presentation: %d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
