#include "modal_dialog.h"

#include <atomic>
#include <cstddef>

#include <imgui_internal.h>

#include <rex/ui/virtual_key.h>
#include <rex/ui/window.h>

#if defined(__ANDROID__)
#include <jni.h>
#include "social_ui.h"
#endif
#include "window_host.h"

namespace ssf2t {
namespace {

// Above the ImGui drawer (64), so Escape is consumed before the drawer or the game see it.
constexpr size_t kInputZOrder = 1000;
constexpr ImGuiConfigFlags kNavFlags = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;

std::atomic<ModalDialog*> g_open{nullptr};
#if defined(__ANDROID__)
std::atomic_bool g_system_back{false};
#endif

class EscapeKey final : public rex::ui::WindowInputListener {
 public:
  explicit EscapeKey(rex::ui::Window* window) : window_(window) {}

  void OnKeyDown(rex::ui::KeyEvent& e) override {
    if (e.target() != window_ || e.virtual_key() != rex::ui::VirtualKey::kEscape) {
      return;
    }
    if (ModalDialog* open = g_open.load(std::memory_order_acquire)) {
      e.set_handled(true);
      if (!e.prev_state()) {
        open->RequestClose();
      }
    }
  }

 private:
  rex::ui::Window* window_;
};

EscapeKey* g_escape = nullptr;
rex::ui::Window* g_escape_window = nullptr;

}  // namespace

bool ModalDialog::AnyOpen() {
  return g_open.load(std::memory_order_acquire) != nullptr;
}

void ModalDialog::AttachEscapeKey(rex::ui::Window* window) {
  DetachEscapeKey();
  g_escape = new EscapeKey(window);
  g_escape_window = window;
  window->AddInputListener(g_escape, kInputZOrder);
}

void ModalDialog::DetachEscapeKey() {
  if (g_escape) {
    g_escape_window->RemoveInputListener(g_escape);
    delete g_escape;
    g_escape = nullptr;
    g_escape_window = nullptr;
  }
}

ModalDialog::ModalDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {
#if defined(__ANDROID__)
  g_system_back.store(false);
#endif
  g_open.store(this, std::memory_order_release);
  ::SetCursorOverlayOpen(true);
}

ModalDialog::~ModalDialog() {
  ModalDialog* self = this;
  g_open.compare_exchange_strong(self, nullptr, std::memory_order_acq_rel);
  ::SetCursorOverlayOpen(false);
}

void ModalDialog::OnDraw(ImGuiIO& io) {
#if defined(__ANDROID__)
  DeliverAndroidUiTouchEvents(io);
  if (g_system_back.exchange(false)) close_.Request();
#endif
  if (!started_) {
    started_ = true;
    if (const ImGuiWindow* focused = ImGui::GetCurrentContext()->NavWindow) previous_focus_ = focused->ID;
    saved_nav_flags_ = io.ConfigFlags & kNavFlags;
    saved_has_gamepad_ = io.BackendFlags & ImGuiBackendFlags_HasGamepad;
    io.ConfigFlags |= kNavFlags;
  }
  // The modal owns cancel, even if an ImGui widget or a child window holds the navigation key.
  close_.SampleCancel(gamepad_.Update(io, true));
  TrackPressedKeys();
  if (close_.requested()) {
    if (close_.Step(pressed_.any(), ImGui::GetTime())) {
      Close();
    }
    return;
  }
  DrawContent(io);
}

void ModalDialog::OnClose() {
  ImGuiIO& io = GetIO();
  gamepad_.Release(io);
  io.ConfigFlags = (io.ConfigFlags & ~kNavFlags) | saved_nav_flags_;
  io.BackendFlags = (io.BackendFlags & ~ImGuiBackendFlags_HasGamepad) | saved_has_gamepad_;
  ImGui::FocusWindow(previous_focus_ ? ImGui::FindWindowByID(previous_focus_) : nullptr);
}

// The keys and buttons that went down while the dialog was open, until they come up again.
void ModalDialog::TrackPressedKeys() {
  for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
    if (key >= ImGuiKey_MouseLeft && key <= ImGuiKey_MouseWheelY) {
      continue;
    }
    const size_t index = size_t(key - ImGuiKey_NamedKey_BEGIN);
    if (ImGui::IsKeyPressed(ImGuiKey(key), false)) {
      pressed_.set(index);
    } else if (!ImGui::IsKeyDown(ImGuiKey(key))) {
      pressed_.reset(index);
    }
  }
}

}  // namespace ssf2t

#if defined(__ANDROID__)
extern "C" JNIEXPORT jboolean JNICALL Java_org_ssf2t_hdremix_dev_MainActivity_requestModalBack(JNIEnv*, jclass) {
  if (!ssf2t::ModalDialog::AnyOpen()) return JNI_FALSE;
  ssf2t::g_system_back.store(true);
  return JNI_TRUE;
}
#endif
