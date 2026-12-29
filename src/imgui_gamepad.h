#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <vector>

#include <SDL3/SDL_gamepad.h>

#if defined(_WIN32)
#include "pad_slot_scan.h"
#endif

struct ImGuiIO;

namespace ssf2t {

// Feeds controllers to Dear ImGui, so the launcher and the in-game overlays navigate with a pad. The runtime's input
// system cannot be used for this: it starts only with the game, and an open overlay keeps the game from reading it.
//
// SDL provides the same positional buttons for the launcher and for the runtime. On Windows, XInput remains
// a fallback for controllers SDL cannot open. Input is released when the window loses focus.
//
// Call Update() once per frame while the dialog is open and Release() when it closes. Release() lets go of every
// key, so nothing read here is left held in the game. A pad unplugged while a button is held has its key released
// on the next Update.
class ImGuiGamepad {
 public:
  static constexpr size_t kButtonCount = 12;
  static constexpr size_t kStickCount = 4;

  ImGuiGamepad() = default;
  ~ImGuiGamepad();
  ImGuiGamepad(const ImGuiGamepad&) = delete;
  ImGuiGamepad& operator=(const ImGuiGamepad&) = delete;

  bool Update(ImGuiIO& io, bool capture_cancel = false);
  void Release(ImGuiIO& io);

  struct SocialButtons {
    bool back = false;
    bool invite = false;
    bool voice = false;
#if defined(_WIN32)
    uint16_t lobby_buttons = 0;
#endif
  };
  SocialButtons ReadSocialButtons();
  bool ReadSaveStateShortcut();

#if defined(_WIN32)
  enum class OverlayDirection { kNone, kUp, kDown, kLeft, kRight };
  struct OverlayButtons {
    bool cancel = false;
    bool confirm = false;
    OverlayDirection direction = OverlayDirection::kNone;
  };
  OverlayButtons ReadOverlayButtons();
#endif

 private:
  struct Input {
    std::array<bool, kButtonCount> down{};
    std::array<float, kStickCount> amount{};
  };

  bool Read(Input& input);

  bool ReadSdl(Input& input);
  void DrainEvents();
  void CloseAll();

  std::vector<SDL_Gamepad*> pads_;
  bool subsystem_ = false;
#if defined(_WIN32)
  bool ReadXInput(Input& input);
  PadSlotScan scan_;
#endif
};

}  // namespace ssf2t
