#include "ping_display.h"

#include <cstdlib>
#include <string>

#include <rex/cvar.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/keybinds.h>

#include "corner_overlay.h"
#include "frame_counter.h"
#include "online_runtime.h"
#include "settings.h"

REXCVAR_DECLARE(bool, ssf2t_online_ping_display);

namespace ssf2t {
namespace {

class PingOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit PingOverlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnDraw(ImGuiIO&) override {
    if (!REXCVAR_GET(ssf2t_online_enabled)) return;
    const auto [link, rtt] = Online().netplay_info();
    // Marquee defaults to showing ping, but an untouched preference has no environment override.
    static const bool automatic = std::getenv("SSF2T_EOS_MENU_CONTROL") && !std::getenv("SSF2T_ANDROID_PING");
    if (!REXCVAR_GET(ssf2t_online_ping_display) &&
        !(automatic && (link == online::NetplayLink::kConnected || link == online::NetplayLink::kFighting))) return;
    const bool counter = FrameCounterVisible(REXCVAR_GET(ssf2t_show_frame_counter), GetGuestFrameStats());
    DrawCornerText(PingText(MeasuredRtt(link, rtt)), PingSlot(counter));
  }
};

}  // namespace

void CreatePingDisplay(rex::ui::ImGuiDrawer* drawer) {
  new PingOverlay(drawer);  // retained by the drawer for the session
  rex::ui::RegisterBind("bind_ssf2t_ping_display", kPingDisplayKey, "Toggle ping display", [] {
    if (!REXCVAR_GET(ssf2t_online_enabled)) return;
    rex::cvar::SetFlagByName("ssf2t_online_ping_display", REXCVAR_GET(ssf2t_online_ping_display) ? "false" : "true");
  });
}

}  // namespace ssf2t
