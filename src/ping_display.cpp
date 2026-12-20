#include "ping_display.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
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

// The EOS bridge measures the room's round trip to the peer, apart from the netcode, and publishes it in its folder.
std::optional<int> RoomPing(const char* folder) {
  static std::chrono::steady_clock::time_point next{};
  static std::optional<int> value;
  if (const auto now = std::chrono::steady_clock::now(); now >= next) {
    next = now + std::chrono::milliseconds(500);
    std::ifstream file(std::string(folder) + "/peer-ping");
    int ms = -1;
    value = file >> ms && ms >= 0 ? std::optional<int>(ms) : std::nullopt;
  }
  return value;
}

// F3 can opt out of the automatic fight HUD without rewriting the user's preference at match start.
std::atomic<bool> hide_fight_ping{false};

class PingOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit PingOverlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnDraw(ImGuiIO&) override {
    if (!REXCVAR_GET(ssf2t_online_enabled)) return;
    const bool ping = PingVisible(true, REXCVAR_GET(ssf2t_online_ping_display));
    const char* profile = g_connection_profile.load();
    const auto [link, rtt] = Online().netplay_info();
    const bool counter = FrameCounterVisible(REXCVAR_GET(ssf2t_show_frame_counter), GetGuestFrameStats());
    // Lobby probes pause during GGPO traffic. Use the active session's packet acknowledgements in fights.
    static const char* const eos = std::getenv("SSF2T_EOS_MENU_CONTROL");
    const bool room = eos && link == online::NetplayLink::kConnected;
    const bool fight = eos && link == online::NetplayLink::kFighting && !hide_fight_ping;
    if (room) DrawCornerText(PingText(RoomPing(eos)), PingSlot(counter));
    else if (fight || ping) DrawCornerText(PingText(MeasuredRtt(link, rtt)), PingSlot(counter));
    if (profile && (fight || ping || link == online::NetplayLink::kConnected))
      DrawCornerText(profile, PingSlot(counter) + (room || fight || ping ? 1 : 0));
  }
};

}  // namespace

void CreatePingDisplay(rex::ui::ImGuiDrawer* drawer) {
  new PingOverlay(drawer);  // retained by the drawer for the session
  rex::ui::RegisterBind("bind_ssf2t_ping_display", kPingDisplayKey, "Toggle ping display", [] {
    if (!REXCVAR_GET(ssf2t_online_enabled)) return;
    const bool automatic = std::getenv("SSF2T_EOS_MENU_CONTROL") &&
                           Online().netplay_info().first == online::NetplayLink::kFighting && !hide_fight_ping;
    const bool show = !automatic && !REXCVAR_GET(ssf2t_online_ping_display);
    hide_fight_ping = !show;
    rex::cvar::SetFlagByName("ssf2t_online_ping_display", show ? "true" : "false");
  });
}

}  // namespace ssf2t
