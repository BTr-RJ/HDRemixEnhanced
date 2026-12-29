#pragma once
#include <SDL3/SDL.h>

namespace ssf2t::save_states {
// Borrow only pads already owned and assigned by the runtime. The per-frame
// shortcut must not initialize SDL, allocate an enumeration, open another pad,
// pump window events or consume hotplug events needed by the input driver.
inline bool ReadOwnedGamepadShortcut() {
  if (!(SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD)) return false;
  SDL_LockJoysticks();
  bool pressed = false;
  for (int slot = 0; slot < 4; ++slot) {
    if (auto* pad = SDL_GetGamepadFromPlayerIndex(slot))
      pressed = pressed || (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK) &&
                            SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START));
  }
  SDL_UnlockJoysticks();
  return pressed;
}
}
