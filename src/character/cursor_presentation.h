#pragma once

#include <cmath>
#include <cstdint>

#include "character/akuma_navigation.h"
#include "character/ultra_navigation.h"
#include "guest_memory.h"

namespace ssf2t::character {

struct CursorPosition {
  int16_t x;
  int16_t y;
};

// Layout is local presentation. It must never change the cursor object, live
// character id, position tables or sprite lists produced by a simulation step.
inline CursorPosition PresentedCursor(SelectLayout layout, CursorPosition native,
                                      bool evil, bool violent, bool akuma, bool compact) {
  CursorPosition result = native;
  if (evil || violent) {
    result.x = int16_t(EvilRyuCursorX(layout));
    result.y = int16_t(violent ? kViolentKenCursorY : kEvilRyuCursorY);
  }
  if (!compact) return result;
  const bool arcade = layout == SelectLayout::kArcade;
  if (evil || violent || akuma) {
    result.x = int16_t(arcade ? (akuma ? 336 : 368) : 304);
    result.y = int16_t(akuma ? (arcade ? 48 : 80) : (violent ? 16 : 48));
  }
  const float left = arcade ? 64.0f : 96.0f;
  const float scale = arcade ? 8.0f / 10.0f : 6.0f / 7.0f;
  result.x = int16_t(std::lround(left + (float(result.x) - left) * scale));
  return result;
}

// Only the current draw sees the translation. Preserve offsets within the
// sprite, restore both words even on unwinding, and allocate nothing per draw.
class CursorSpriteLoan {
 public:
  CursorSpriteLoan(uint8_t* base, uint32_t sprite, CursorPosition native, CursorPosition shown)
      : position_(GuestHost(base, sprite + 12)), x_(LoadBE16(position_, 0)), y_(LoadBE16(position_, 2)) {
    StoreBE16(position_, 0, uint16_t(int16_t(x_) + int(shown.x) - native.x));
    // Cursor object coordinates are Y-up; the emitted sprite is Y-down.
    StoreBE16(position_, 2, uint16_t(int16_t(y_) - int(shown.y) + native.y));
  }
  ~CursorSpriteLoan() {
    StoreBE16(position_, 0, x_);
    StoreBE16(position_, 2, y_);
  }
  CursorSpriteLoan(const CursorSpriteLoan&) = delete;
  CursorSpriteLoan& operator=(const CursorSpriteLoan&) = delete;

 private:
  uint8_t* position_;
  uint16_t x_, y_;
};

}  // namespace ssf2t::character
