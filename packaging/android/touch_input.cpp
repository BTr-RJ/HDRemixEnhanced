#include "touch_input.h"
#include "touch_keystrokes.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <utility>

#include <jni.h>
#include <rex/cvar.h>
#include <rex/input/device_assignment.h>
#include <rex/input/input_driver.h>
#include <rex/input/input_system.h>
#include <rex/ui/virtual_key.h>

REXCVAR_DECLARE(bool, input_keyboard_own_user);
#ifdef SSF2T_GGPO_SYNCTEST
// Defined by netplay_hook.cpp, which exists with this cvar only in the GGPO SyncTest build.
REXCVAR_DECLARE(int32_t, ssf2t_ggpo_synctest_depth);
#endif

namespace ssf2t {
namespace {

using namespace rex::input;
using rex::X_RESULT;
using rex::X_STATUS;
using rex::ui::VirtualKey;

constexpr auto kTouchDevice = static_cast<DeviceId>(0x544F554348);
constexpr uint16_t kButtons = X_INPUT_GAMEPAD_DPAD_UP | X_INPUT_GAMEPAD_DPAD_DOWN |
                              X_INPUT_GAMEPAD_DPAD_LEFT | X_INPUT_GAMEPAD_DPAD_RIGHT |
                              X_INPUT_GAMEPAD_START | X_INPUT_GAMEPAD_BACK |
                              X_INPUT_GAMEPAD_LEFT_SHOULDER | X_INPUT_GAMEPAD_RIGHT_SHOULDER | X_INPUT_GAMEPAD_A |
                              X_INPUT_GAMEPAD_B | X_INPUT_GAMEPAD_X | X_INPUT_GAMEPAD_Y;
constexpr std::array<std::pair<uint32_t, VirtualKey>, 12> kKeys{{
    {X_INPUT_GAMEPAD_DPAD_UP, VirtualKey::kXInputPadDpadUp},
    {X_INPUT_GAMEPAD_DPAD_DOWN, VirtualKey::kXInputPadDpadDown},
    {X_INPUT_GAMEPAD_DPAD_LEFT, VirtualKey::kXInputPadDpadLeft},
    {X_INPUT_GAMEPAD_DPAD_RIGHT, VirtualKey::kXInputPadDpadRight},
    {X_INPUT_GAMEPAD_START, VirtualKey::kXInputPadStart},
    {X_INPUT_GAMEPAD_BACK, VirtualKey::kXInputPadBack},
    {X_INPUT_GAMEPAD_RIGHT_SHOULDER, VirtualKey::kXInputPadRShoulder},
    {X_INPUT_GAMEPAD_A, VirtualKey::kXInputPadA},
    {X_INPUT_GAMEPAD_B, VirtualKey::kXInputPadB},
    {X_INPUT_GAMEPAD_X, VirtualKey::kXInputPadX},
    {X_INPUT_GAMEPAD_Y, VirtualKey::kXInputPadY},
    {X_INPUT_GAMEPAD_LEFT_SHOULDER, VirtualKey::kXInputPadLShoulder},
}};

#ifdef SSF2T_GGPO_SYNCTEST
// Developer-only guest user 1 for the local SyncTest, which needs a second local player but may have no gamepad.
// It needs SSF2T_DEVELOPER=1, SSF2T_SYNCTEST_P2_DEVICE=1 and --ssf2t_ggpo_synctest_depth to be non-zero.
constexpr auto kSyncTestPadDevice = static_cast<DeviceId>(0x53545032ull);

bool SyncTestPadEnabled() {
  static const bool opted_in = [] {
    const char* developer = std::getenv("SSF2T_DEVELOPER");
    const char* device = std::getenv("SSF2T_SYNCTEST_P2_DEVICE");
    return developer && device && !std::strcmp(developer, "1") && !std::strcmp(device, "1");
  }();
  return opted_in && REXCVAR_GET(ssf2t_ggpo_synctest_depth) != 0;
}

// SlotAssignment plus one rule: the test device takes guest user 1 only while no physical pad holds it.
// IsGuestUser stays as it is; a physical controller in slot 1 always wins.
class SyncTestAssignment final : public DeviceAssignment {
 public:
  SyncTestAssignment() : slots_(REXCVAR_GET(input_keyboard_own_user)) {}

  void OnDevicesChanged(const std::vector<DeviceInfo>& devices) override {
    slots_.OnDevicesChanged(devices);
    test_present_ = std::any_of(devices.begin(), devices.end(),
                                [](const DeviceInfo& d) { return d.id == kSyncTestPadDevice; });
  }

  void DevicesForUser(uint32_t user_index, std::vector<DeviceId>& out) const override {
    slots_.DevicesForUser(user_index, out);
    out.erase(std::remove(out.begin(), out.end(), kSyncTestPadDevice), out.end());
    if (user_index == 1 && test_present_ && out.empty()) out.push_back(kSyncTestPadDevice);
  }

  uint32_t PadUserOffset() const override { return slots_.PadUserOffset(); }

 private:
  SlotAssignment slots_;
  bool test_present_ = false;
};
#endif

std::mutex g_mutex;
uint32_t g_held = 0;
uint32_t g_pressed = 0;
TouchKeystrokes<X_INPUT_KEYSTROKE> g_keystrokes;

void UpdateTouch(uint32_t buttons, bool cancelled) {
  const std::lock_guard lock(g_mutex);
  if (cancelled) {
    g_pressed = 0;
    g_keystrokes.Clear();
    buttons = 0;
  }
  buttons &= kButtons;
  const uint32_t changed = g_held ^ buttons;
  g_pressed |= changed & buttons;
  g_held = buttons;
  for (const auto& [button, key] : kKeys) {
    if (!(changed & button)) continue;
    X_INPUT_KEYSTROKE stroke{};
    stroke.virtual_key = static_cast<uint16_t>(key);
    stroke.flags = buttons & button ? X_INPUT_KEYSTROKE_KEYDOWN : X_INPUT_KEYSTROKE_KEYUP;
    g_keystrokes.Push(stroke);
  }
}

class TouchInputDriver final : public InputDriver {
 public:
  TouchInputDriver() : InputDriver(nullptr, 0) {}

  X_STATUS Setup() override { return X_STATUS_SUCCESS; }

  void EnumerateDevices(std::vector<DeviceInfo>& out) override {
    out.push_back({.id = kTouchDevice, .name = "Touchscreen", .guid = {},
                   .synthetic = true, .virtual_gamepad = true});
#ifdef SSF2T_GGPO_SYNCTEST
    if (SyncTestPadEnabled()) {
      out.push_back({.id = kSyncTestPadDevice, .name = "SyncTest P2 (test)", .guid = {},
                     .synthetic = true, .virtual_gamepad = true});
    }
#endif
  }

  X_RESULT GetDeviceState(DeviceId id, X_INPUT_STATE* out) override {
#ifdef SSF2T_GGPO_SYNCTEST
    if (id == kSyncTestPadDevice) {  // Connected and neutral: the test pads arrive through the Phase1b menu file.
      if (!out) return X_ERROR_BAD_ARGUMENTS;
      *out = {};
      out->packet_number = 1;
      return X_ERROR_SUCCESS;
    }
#endif
    if (id != kTouchDevice) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (!out) return X_ERROR_BAD_ARGUMENTS;
    const std::lock_guard lock(g_mutex);
    // Deliver quick taps at the next guest poll, even if release arrived first.
    uint32_t sample = is_active() ? g_held | g_pressed : 0;
    g_pressed = 0;
    for (uint32_t axis : {X_INPUT_GAMEPAD_DPAD_LEFT | X_INPUT_GAMEPAD_DPAD_RIGHT,
                          X_INPUT_GAMEPAD_DPAD_UP | X_INPUT_GAMEPAD_DPAD_DOWN}) {
      if ((sample & axis) == axis) sample = (sample & ~axis) | (g_held & axis);
    }
    if (sample != previous_) {
      previous_ = sample;
      ++packet_;
    }
    *out = {};
    out->packet_number = packet_;
    out->gamepad.buttons = static_cast<uint16_t>(sample);
    return X_ERROR_SUCCESS;
  }

  X_RESULT GetDeviceCapabilities(DeviceId id, uint32_t, X_INPUT_CAPABILITIES* out) override {
#ifdef SSF2T_GGPO_SYNCTEST
    if (id == kSyncTestPadDevice) {
      if (!out) return X_ERROR_BAD_ARGUMENTS;
      *out = {};
      out->type = XINPUT_DEVTYPE_GAMEPAD;
      out->sub_type = 1;
      out->gamepad.buttons = kButtons;
      return X_ERROR_SUCCESS;
    }
#endif
    if (id != kTouchDevice) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (!out) return X_ERROR_BAD_ARGUMENTS;
    *out = {};
    out->type = XINPUT_DEVTYPE_GAMEPAD;
    out->sub_type = 1;
    out->gamepad.buttons = kButtons;
    return X_ERROR_SUCCESS;
  }

  X_RESULT SetDeviceVibration(DeviceId id, X_INPUT_VIBRATION*) override {
#ifdef SSF2T_GGPO_SYNCTEST
    if (id == kSyncTestPadDevice) return X_ERROR_SUCCESS;
#endif
    return id == kTouchDevice ? X_ERROR_SUCCESS : X_ERROR_DEVICE_NOT_CONNECTED;
  }

  X_RESULT GetDeviceKeystroke(DeviceId id, uint32_t, X_INPUT_KEYSTROKE* out) override {
#ifdef SSF2T_GGPO_SYNCTEST
    if (id == kSyncTestPadDevice) return X_ERROR_EMPTY;
#endif
    if (id != kTouchDevice) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (!out) return X_ERROR_BAD_ARGUMENTS;
    const std::lock_guard lock(g_mutex);
    if (!is_active() || !g_keystrokes.Pop(*out)) return X_ERROR_EMPTY;
    return X_ERROR_SUCCESS;
  }

 private:
  uint32_t previous_ = 0;
  uint32_t packet_ = 1;
};

}  // namespace

std::unique_ptr<rex::system::IInputSystem> CreateAndroidInputSystem(bool tool_mode) {
  auto input = CreateDefaultInputSystem(tool_mode);
  if (!tool_mode) {
    input->AddDriver(std::make_unique<TouchInputDriver>());
#ifdef SSF2T_GGPO_SYNCTEST
    // The assignment only differs from the default while the explicit SyncTest opt-in enumerates the test device.
    input->SetDeviceAssignment(std::make_unique<SyncTestAssignment>());
#endif
  }
  return input;
}

}  // namespace ssf2t

extern "C" JNIEXPORT void JNICALL
Java_org_ssf2t_hdremix_dev_MainActivity_updateTouch(JNIEnv*, jclass, jint buttons, jboolean cancel) {
  ssf2t::UpdateTouch(static_cast<uint32_t>(buttons), cancel == JNI_TRUE);
}
