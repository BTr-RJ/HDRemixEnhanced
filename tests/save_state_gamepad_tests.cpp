#include "save_states/gamepad_shortcut.h"
#include <cassert>
#include <cstdio>

namespace {
SDL_malloc_func original_malloc;
SDL_calloc_func original_calloc;
SDL_realloc_func original_realloc;
SDL_free_func original_free;
thread_local unsigned allocations = 0;
void* SDLCALL Allocate(size_t n) { ++allocations; return original_malloc(n); }
void* SDLCALL ZeroAllocate(size_t n, size_t bytes) { ++allocations; return original_calloc(n, bytes); }
void* SDLCALL Reallocate(void* p, size_t n) { ++allocations; return original_realloc(p, n); }
void SDLCALL Free(void* p) { original_free(p); }
}

int main() {
  using ssf2t::save_states::ReadOwnedGamepadShortcut;
  assert(!ReadOwnedGamepadShortcut());
  assert(SDL_WasInit(0) == 0);
  SDL_GetMemoryFunctions(&original_malloc, &original_calloc, &original_realloc, &original_free);
  assert(SDL_SetMemoryFunctions(Allocate, ZeroAllocate, Reallocate, Free));
  assert(SDL_Init(SDL_INIT_GAMEPAD));
  SDL_VirtualJoystickDesc description{};
  SDL_INIT_INTERFACE(&description);
  description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  description.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
  description.name = "Enhanced save-state shortcut test";
  SDL_JoystickID ids[2]; SDL_Gamepad* pads[2]; SDL_Joystick* sticks[2];
  for (int side = 0; side < 2; ++side) {
    ids[side] = SDL_AttachVirtualJoystick(&description); assert(ids[side]);
    pads[side] = SDL_OpenGamepad(ids[side]); assert(pads[side]);
    assert(SDL_SetGamepadPlayerIndex(pads[side], side));
    sticks[side] = SDL_GetGamepadJoystick(pads[side]); assert(sticks[side]);
  }
  assert(SDL_SetJoystickVirtualButton(sticks[0], SDL_GAMEPAD_BUTTON_BACK, true));
  assert(SDL_SetJoystickVirtualButton(sticks[1], SDL_GAMEPAD_BUTTON_START, true));
  SDL_UpdateGamepads();
  assert(!ReadOwnedGamepadShortcut()); // Two people cannot accidentally form one chord.
  assert(SDL_SetJoystickVirtualButton(sticks[0], SDL_GAMEPAD_BUTTON_START, true));
  SDL_UpdateGamepads(); assert(ReadOwnedGamepadShortcut());
  SDL_Event marker{}; marker.type = SDL_EVENT_GAMEPAD_ADDED; marker.gdevice.which = ids[0];
  assert(SDL_PushEvent(&marker));
  const int before = SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST);
  assert(before > 0);
  const unsigned initial_allocations = allocations;
  for (int frame = 0; frame < 10000; ++frame) assert(ReadOwnedGamepadShortcut());
  assert(allocations == initial_allocations);
  assert(SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) == before);
  SDL_CloseGamepad(pads[0]); assert(SDL_DetachVirtualJoystick(ids[0]));
  assert(!ReadOwnedGamepadShortcut());
  SDL_CloseGamepad(pads[1]); assert(SDL_DetachVirtualJoystick(ids[1]));
  assert(!ReadOwnedGamepadShortcut());
  SDL_Quit();
  assert(!ReadOwnedGamepadShortcut());
  puts("Save-state shortcut: 10000 allocation-free reads, preserved events, same-pad chord and disconnect passed");
}
