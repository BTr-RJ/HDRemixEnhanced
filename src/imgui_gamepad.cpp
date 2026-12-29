#include "imgui_gamepad.h"
#include "save_states/gamepad_shortcut.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

#include <imgui.h>
#include <SDL3/SDL.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>
#endif

#include "online/desktop_eos.h"

namespace ssf2t {
namespace {

// The left stick dead zone the launcher has always used (XInput's).
constexpr int kStickDeadZone = 7849;

float StickAmount(int value) {
  return std::clamp(float(value - kStickDeadZone) / float(32767 - kStickDeadZone), 0.0f, 1.0f);
}

#if defined(_WIN32)

struct XInputButtonKey {
  ImGuiKey key;
  WORD mask;
};
constexpr XInputButtonKey kXInputButtons[] = {
    {ImGuiKey_GamepadStart, XINPUT_GAMEPAD_START},
    {ImGuiKey_GamepadBack, XINPUT_GAMEPAD_BACK},
    {ImGuiKey_GamepadFaceDown, XINPUT_GAMEPAD_A},
    {ImGuiKey_GamepadFaceRight, XINPUT_GAMEPAD_B},
    {ImGuiKey_GamepadFaceLeft, XINPUT_GAMEPAD_X},
    {ImGuiKey_GamepadFaceUp, XINPUT_GAMEPAD_Y},
    {ImGuiKey_GamepadDpadLeft, XINPUT_GAMEPAD_DPAD_LEFT},
    {ImGuiKey_GamepadDpadRight, XINPUT_GAMEPAD_DPAD_RIGHT},
    {ImGuiKey_GamepadDpadUp, XINPUT_GAMEPAD_DPAD_UP},
    {ImGuiKey_GamepadDpadDown, XINPUT_GAMEPAD_DPAD_DOWN},
    {ImGuiKey_GamepadL1, XINPUT_GAMEPAD_LEFT_SHOULDER},
    {ImGuiKey_GamepadR1, XINPUT_GAMEPAD_RIGHT_SHOULDER},
};

// XInput's Y axis points up.
struct XInputStickKey {
  ImGuiKey key;
  bool horizontal;
  int direction;
};
constexpr XInputStickKey kXInputSticks[] = {
    {ImGuiKey_GamepadLStickLeft, true, -1},
    {ImGuiKey_GamepadLStickRight, true, 1},
    {ImGuiKey_GamepadLStickUp, false, 1},
    {ImGuiKey_GamepadLStickDown, false, -1},
};

using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);

XInputGetStateFn LoadXInput() {
  for (const wchar_t* name : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
    if (HMODULE dll = LoadLibraryW(name)) {
      if (FARPROC proc = GetProcAddress(dll, "XInputGetState")) {
        return reinterpret_cast<XInputGetStateFn>(reinterpret_cast<void*>(proc));
      }
    }
  }
  return nullptr;
}

DWORD GetPadState(DWORD pad, XINPUT_STATE* state) {
  static const XInputGetStateFn get_state = LoadXInput();
  return get_state ? get_state(pad, state) : ERROR_DEVICE_NOT_CONNECTED;
}

static_assert(std::size(kXInputButtons) == ImGuiGamepad::kButtonCount);
static_assert(std::size(kXInputSticks) == ImGuiGamepad::kStickCount);

#endif

// SDL names the buttons by position (south, east, ...), so a Steam Controller's or a DualSense's face buttons map
// exactly as an Xbox pad's.
struct ButtonKey {
  ImGuiKey key;
  SDL_GamepadButton button;
};
constexpr ButtonKey kButtons[] = {
    {ImGuiKey_GamepadStart, SDL_GAMEPAD_BUTTON_START},
    {ImGuiKey_GamepadBack, SDL_GAMEPAD_BUTTON_BACK},
    {ImGuiKey_GamepadFaceDown, SDL_GAMEPAD_BUTTON_SOUTH},
    {ImGuiKey_GamepadFaceRight, SDL_GAMEPAD_BUTTON_EAST},
    {ImGuiKey_GamepadFaceLeft, SDL_GAMEPAD_BUTTON_WEST},
    {ImGuiKey_GamepadFaceUp, SDL_GAMEPAD_BUTTON_NORTH},
    {ImGuiKey_GamepadDpadLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {ImGuiKey_GamepadDpadRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {ImGuiKey_GamepadDpadUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {ImGuiKey_GamepadDpadDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {ImGuiKey_GamepadL1, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {ImGuiKey_GamepadR1, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
};

// SDL's Y axis points down.
struct StickKey {
  ImGuiKey key;
  SDL_GamepadAxis axis;
  int direction;
};
constexpr StickKey kSticks[] = {
    {ImGuiKey_GamepadLStickLeft, SDL_GAMEPAD_AXIS_LEFTX, -1},
    {ImGuiKey_GamepadLStickRight, SDL_GAMEPAD_AXIS_LEFTX, 1},
    {ImGuiKey_GamepadLStickUp, SDL_GAMEPAD_AXIS_LEFTY, -1},
    {ImGuiKey_GamepadLStickDown, SDL_GAMEPAD_AXIS_LEFTY, 1},
};

bool Tracks(const std::vector<SDL_Gamepad*>& pads, SDL_JoystickID id) {
  for (SDL_Gamepad* pad : pads) {
    if (SDL_GetGamepadID(pad) == id) {
      return true;
    }
  }
  return false;
}

void OpenPad(std::vector<SDL_Gamepad*>& pads, SDL_JoystickID id) {
  if (Tracks(pads, id)) {
    return;
  }
  if (SDL_Gamepad* pad = SDL_OpenGamepad(id)) {
    pads.push_back(pad);
  }
}

void ClosePad(std::vector<SDL_Gamepad*>& pads, SDL_JoystickID id) {
  for (auto it = pads.begin(); it != pads.end(); ++it) {
    if (SDL_GetGamepadID(*it) == id) {
      SDL_CloseGamepad(*it);
      pads.erase(it);
      return;
    }
  }
}

static_assert(std::size(kButtons) == ImGuiGamepad::kButtonCount);
static_assert(std::size(kSticks) == ImGuiGamepad::kStickCount);

bool ButtonDown(const std::array<bool, ImGuiGamepad::kButtonCount>& buttons, ImGuiKey key) {
  for (size_t i = 0; i < std::size(kButtons); ++i) {
    if (kButtons[i].key == key) return buttons[i];
  }
  return false;
}

// XInput reads controllers whichever program is in front.
bool ProgramInForeground() {
#if defined(_WIN32)
  DWORD process = 0;
  const HWND window = GetForegroundWindow();
  return window != nullptr && GetWindowThreadProcessId(window, &process) != 0 && process == GetCurrentProcessId();
#else
  return true;
#endif
}

}  // namespace

ImGuiGamepad::~ImGuiGamepad() { CloseAll(); }

bool ImGuiGamepad::ReadSaveStateShortcut() {
  if (!ProgramInForeground()) return false;
  bool pressed = save_states::ReadOwnedGamepadShortcut();
#if defined(_WIN32)
  scan_.Poll(ImGui::GetTime(), [&pressed](int slot) {
    XINPUT_STATE state{};
    if (GetPadState(DWORD(slot), &state) != ERROR_SUCCESS) return false;
    constexpr WORD chord = XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START;
    pressed = pressed || (state.Gamepad.wButtons & chord) == chord;
    return true;
  });
#endif
  return pressed;
}

ImGuiGamepad::SocialButtons ImGuiGamepad::ReadSocialButtons() {
  if (!ProgramInForeground()) return {};
  Input input;
  Read(input);
#if defined(_WIN32)
  constexpr WORD kLobbyButtons = XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_DPAD_UP |
                                XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
  WORD lobby_buttons = 0;
  for (size_t i = 0; i < std::size(kXInputButtons); ++i) {
    if (input.down[i]) lobby_buttons |= kXInputButtons[i].mask & kLobbyButtons;
  }
#endif
  return {
#if defined(_WIN32)
      ButtonDown(input.down, ImGuiKey_GamepadBack),
#else
      false,
#endif
      ButtonDown(input.down, ImGuiKey_GamepadFaceLeft), ButtonDown(input.down, ImGuiKey_GamepadFaceUp),
#if defined(_WIN32)
      lobby_buttons,
#endif
  };
}

#if defined(_WIN32)
ImGuiGamepad::OverlayButtons ImGuiGamepad::ReadOverlayButtons() {
  if (!ProgramInForeground()) return {};
  Input sdl;
  Input xinput;
  ReadSdl(sdl);
  ReadXInput(xinput);
  const auto pressed = [](const Input& input, ImGuiKey digital, ImGuiKey analog) {
    if (ButtonDown(input.down, digital)) return true;
    for (size_t i = 0; i < std::size(kSticks); ++i) {
      if (kSticks[i].key == analog) return input.amount[i] > 0.45f;
    }
    return false;
  };
  const auto direction = [&](const Input& input) {
    if (pressed(input, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp)) return OverlayDirection::kUp;
    if (pressed(input, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown)) return OverlayDirection::kDown;
    if (pressed(input, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft)) return OverlayDirection::kLeft;
    if (pressed(input, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight)) return OverlayDirection::kRight;
    return OverlayDirection::kNone;
  };
  // EOS already reads XInput on PC. Only translate actions it won't be seeing from that device.
  const auto movement = direction(sdl);
  return {
      ButtonDown(sdl.down, ImGuiKey_GamepadFaceRight) || ButtonDown(xinput.down, ImGuiKey_GamepadFaceRight),
      ButtonDown(sdl.down, ImGuiKey_GamepadFaceDown) && !ButtonDown(xinput.down, ImGuiKey_GamepadFaceDown),
      movement == direction(xinput) ? OverlayDirection::kNone : movement,
  };
}
#endif

bool ImGuiGamepad::Update(ImGuiIO& io, bool capture_cancel) {
  // The union of every connected pad, so any of them navigates. All-false when none is connected or another program
  // is in front, which is what releases the keys of a pad that was unplugged or is in use elsewhere.
  Input input;
  bool available = false;
#if defined(_WIN32)
  if (capture_cancel) {
    available = ReadSdl(input);
    Input xinput;
    if (ReadXInput(xinput)) {
      if (!available) input = xinput;
      // A mapped joystick must not mask an Xbox controller's cancel button.
      for (size_t i = 0; i < std::size(kButtons); ++i) {
        if (kButtons[i].key == ImGuiKey_GamepadFaceRight) input.down[i] |= xinput.down[i];
      }
      available = true;
    }
    available |= subsystem_;
  } else
#endif
  {
    available = Read(input);
  }
  if (!available) return false;
  io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
  if (!ProgramInForeground() || online::DesktopEosInputCaptured()) {
    input.down = {};
    input.amount = {};
  }
  bool cancel = false;
  for (size_t i = 0; i < std::size(kButtons); ++i) {
    const bool cancel_key = kButtons[i].key == ImGuiKey_GamepadFaceRight;
    if (cancel_key) cancel = input.down[i];
    io.AddKeyEvent(kButtons[i].key, input.down[i] && !(capture_cancel && cancel_key));
  }
  for (size_t i = 0; i < std::size(kSticks); ++i) {
    io.AddKeyAnalogEvent(kSticks[i].key, input.amount[i] > 0.1f, input.amount[i]);
  }
  return cancel;
}

void ImGuiGamepad::Release(ImGuiIO& io) {
  for (const ButtonKey& b : kButtons) {
    io.AddKeyEvent(b.key, false);
  }
  for (const StickKey& s : kSticks) {
    io.AddKeyAnalogEvent(s.key, false, 0.0f);
  }
#if defined(_WIN32)
  scan_.Reset();
#endif
  CloseAll();
}

bool ImGuiGamepad::Read(Input& input) {
  if (ReadSdl(input)) return true;
#if defined(_WIN32)
  if (ReadXInput(input)) return true;
#endif
  // Queue releases for disconnected controls.
  return subsystem_;
}

#if defined(_WIN32)

bool ImGuiGamepad::ReadXInput(Input& input) {
  bool connected = false;
  scan_.Poll(ImGui::GetTime(), [&input, &connected](int slot) {
    XINPUT_STATE state{};
    if (GetPadState(DWORD(slot), &state) != ERROR_SUCCESS) return false;
    connected = true;
    const XINPUT_GAMEPAD& pad = state.Gamepad;
    for (size_t i = 0; i < std::size(kXInputButtons); ++i) {
      input.down[i] |= (pad.wButtons & kXInputButtons[i].mask) != 0;
    }
    for (size_t i = 0; i < std::size(kXInputSticks); ++i) {
      const auto& stick = kXInputSticks[i];
      const int value = stick.direction * int(stick.horizontal ? pad.sThumbLX : pad.sThumbLY);
      input.amount[i] = std::max(input.amount[i], StickAmount(value));
    }
    return true;
  });
  return connected;
}

#endif

bool ImGuiGamepad::ReadSdl(Input& input) {
  if (!subsystem_) {
    // Started here and quit in Release; the runtime shares this SDL and counts the same starts, so the game's own
    // input is unaffected.
    if (!(subsystem_ = SDL_InitSubSystem(SDL_INIT_GAMEPAD))) {
      return false;
    }
    // Controllers connected before this started do not arrive as events; take the ones already there.
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i) {
      OpenPad(pads_, ids[i]);
    }
    SDL_free(ids);
  }
  DrainEvents();
  for (SDL_Gamepad* pad : pads_) {
    for (size_t i = 0; i < std::size(kButtons); ++i) {
      input.down[i] = input.down[i] || SDL_GetGamepadButton(pad, kButtons[i].button);
    }
    for (size_t i = 0; i < std::size(kSticks); ++i) {
      const int value = kSticks[i].direction * int(SDL_GetGamepadAxis(pad, kSticks[i].axis));
      input.amount[i] = std::max(input.amount[i], StickAmount(value));
    }
  }
  return !pads_.empty();
}

void ImGuiGamepad::DrainEvents() {
  // Social panels also poll from the render thread. Update only controllers
  // here and let the application's event loop pump the window.
  SDL_UpdateGamepads();
  SDL_Event event;
  while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_FINGER_DOWN - 1) > 0) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
      OpenPad(pads_, event.gdevice.which);
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
      ClosePad(pads_, event.gdevice.which);
    }
  }
}

void ImGuiGamepad::CloseAll() {
  for (SDL_Gamepad* pad : pads_) {
    SDL_CloseGamepad(pad);
  }
  pads_.clear();
  if (subsystem_) {
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    subsystem_ = false;
  }
}

}  // namespace ssf2t
