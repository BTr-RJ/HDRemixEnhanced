#include "save_states/ui.h"
#include "save_states/runtime.h"
#include "modal_dialog.h"
#include "localization/ui_text.h"
#include "online/desktop_eos.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/window.h>
#include <atomic>
#include <algorithm>
#include <ctime>
#include <memory>
#if defined(__ANDROID__)
#include <jni.h>
extern "C" JNIEXPORT void JNICALL Java_org_ssf2t_hdremix_dev_MainActivity_openSaveStates(JNIEnv*, jclass) {
  ssf2t::save_states::RequestOpen();
}
#endif

REXCVAR_DEFINE_STRING(ssf2t_save_states_key, "F4", "SSF2T", "Open Save States");
REXCVAR_DEFINE_STRING(ssf2t_quick_save_key, "F5", "SSF2T", "Quick Save (offline only)");
REXCVAR_DEFINE_STRING(ssf2t_quick_load_key, "F12", "SSF2T", "Quick Load (offline only)");

namespace ssf2t::save_states {
namespace {
std::atomic<bool> open_requested{false};
rex::ui::Window* window = nullptr;
constexpr const char* names[] = {"Ryu", "E. Honda", "Blanka", "Guile", "Ken", "Chun-Li", "Zangief", "Dhalsim",
    "Balrog", "Vega", "Sagat", "M. Bison", "Cammy", "T. Hawk", "Fei Long", "Dee Jay", "Akuma", "Evil Ryu", "Violent Ken"};
const char* Name(uint8_t id) { return id < std::size(names) ? names[id] : "?"; }
class Slots final : public ModalDialog {
 public:
  explicit Slots(rex::ui::ImGuiDrawer* drawer) : ModalDialog(drawer) { Submit(Request::kList); }
 protected:
  void DrawContent(ImGuiIO& io) override {
    ReadView(state_);
    const auto& state = state_;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * .5f, io.DisplaySize.y * .5f), ImGuiCond_Always, ImVec2(.5f,.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(650.f, io.DisplaySize.x * .95f), std::min(580.f, io.DisplaySize.y * .92f)));
    if (ImGui::Begin(Tr("Save States"), nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
      ImGui::TextWrapped("%s", Tr("Arcade only. Loading reconstructs the campaign and may take as long as the saved play time."));
      if (!state.message.empty()) ImGui::TextWrapped("%s", Tr(state.message.c_str()));
      if (state.total && (state.phase == Phase::kReplaying || state.phase == Phase::kNavigating || state.phase == Phase::kReturning)) {
        ImGui::ProgressBar(float(state.frame) / state.total, ImVec2(-1, 0));
        if (ImGui::Button(Tr("Cancel loading"))) Submit(Request::kCancel);
      }
      ImGui::Separator();
      for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
        const auto& item = state.slots[slot];
        ImGui::PushID(int(slot));
        if (slot == 0) ImGui::TextUnformatted(Tr("Quick Save"));
        else ImGui::Text(Tr("Slot %d"), int(slot));
        if (item.state == StorageWorker::Slot::State::kReady) {
          const auto& m = item.metadata;
          ImGui::Text("%s / %s - %s", Name(m.character[0]), Name(m.character[1]), m.style ? "HD Remix" : "Classic Arcade");
          ImGui::Text(Tr("Stage %d - Campaign %d - Difficulty %d"), int(m.stage)+1, int(m.campaign)+1, int(m.difficulty)+1);
          const time_t when = time_t(m.utc_seconds); char date[40]{};
          if (auto* calendar = std::localtime(&when)) std::strftime(date, sizeof date, "%Y-%m-%d %H:%M", calendar);
          ImGui::TextDisabled("%s", date);
        } else ImGui::TextDisabled("%s", Tr(item.state == StorageWorker::Slot::State::kEmpty ? "Empty" : "Invalid state"));
        ImGui::BeginDisabled(!state.can_save);
        if (ImGui::Button(Tr("Save"))) { Submit(Request::kSave, slot); RequestClose(); }
        ImGui::EndDisabled(); ImGui::SameLine();
        ImGui::BeginDisabled(!state.can_load || item.state != StorageWorker::Slot::State::kReady);
        if (ImGui::Button(Tr("Load"))) { Submit(Request::kLoad, slot); RequestClose(); }
        ImGui::EndDisabled();
        ImGui::Separator(); ImGui::PopID();
      }
      if (ImGui::Button(Tr("Close"))) RequestClose();
    }
    ImGui::End();
  }
 private:
  View state_;
};
class Keys final : public rex::ui::WindowInputListener {
 public:
  void OnKeyDown(rex::ui::KeyEvent& event) override {
    if (!window || event.target() != window || !window->HasFocus() || online::DesktopEosInputCaptured()) return;
    if (!ReadView().offline) return;
    const auto key = event.virtual_key();
    const bool open = key == rex::ui::ParseVirtualKey(REXCVAR_GET(ssf2t_save_states_key));
    const bool save = key == rex::ui::ParseVirtualKey(REXCVAR_GET(ssf2t_quick_save_key));
    const bool load = key == rex::ui::ParseVirtualKey(REXCVAR_GET(ssf2t_quick_load_key));
    if (!open && !save && !load) return;
    event.set_handled(true);
    if (event.prev_state()) return;
    if (open) RequestOpen();
    else if (!ModalDialog::AnyOpen()) Submit(save ? Request::kSave : Request::kLoad);
  }
} keys;
class Access final : public rex::ui::ImGuiDialog {
 public:
  Access(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer), drawer_(drawer) {}
 protected:
  void OnDraw(ImGuiIO& io) override {
    if (!window || !window->HasFocus() || online::DesktopEosInputCaptured()) return;
    ReadView(state_);
    const auto& state = state_;
    const bool pressed = state.offline && !ModalDialog::AnyOpen() && pad_.ReadSaveStateShortcut();
    if (pressed && !held_) RequestOpen();
    held_ = pressed;
    if (open_requested.exchange(false) && !ModalDialog::AnyOpen()) {
      if (state.offline) new Slots(drawer_);
      else Submit(Request::kList); // authoritative denial also explains the unavailable action
    }
    if (!ModalDialog::AnyOpen() && !state.message.empty() && state.message != last_) {
      last_ = state.message; until_ = ImGui::GetTime() + 4;
    }
    if (!ModalDialog::AnyOpen() && (ImGui::GetTime() < until_ || state.phase == Phase::kReplaying)) {
      ImGui::SetNextWindowPos(ImVec2(12, io.DisplaySize.y - 12), ImGuiCond_Always, ImVec2(0,1));
      if (ImGui::Begin("##save_state_status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
          ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextUnformatted(Tr(state.message.c_str()));
        if (state.phase == Phase::kReplaying) ImGui::Text("%u / %u", state.frame, state.total);
      }
      ImGui::End();
    }
  }
 private:
  rex::ui::ImGuiDrawer* drawer_;
  ImGuiGamepad pad_;
  bool held_ = false;
  double until_ = 0;
  std::string last_;
  View state_;
};
}
void RequestOpen() { open_requested.store(true); }
void CreateUi(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* target) {
  DetachUi(); window = target; window->AddInputListener(&keys, 1001); new Access(drawer);
  REXLOG_DEBUG("Save States UI attached keys={}/{}/{}", REXCVAR_GET(ssf2t_save_states_key), REXCVAR_GET(ssf2t_quick_save_key), REXCVAR_GET(ssf2t_quick_load_key));
}
void DetachUi() { if (window) window->RemoveInputListener(&keys); window = nullptr; open_requested.store(false); }
}
