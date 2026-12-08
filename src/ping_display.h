#pragma once

#include <atomic>
#include <optional>
#include <string>

#include "online/online_service.h"

namespace rex::ui {
class ImGuiDrawer;
}  // namespace rex::ui

namespace ssf2t {

// "Ping: 32 ms", or "Ping: -- ms" while the connection has not measured a round trip yet.
inline std::string PingText(const std::optional<int>& rtt_ms) {
  return rtt_ms ? "Ping: " + std::to_string(*rtt_ms) + " ms" : "Ping: -- ms";
}

// Shown with Online play on and the display switched on; without a connected peer it reads "Ping: -- ms".
constexpr bool PingVisible(bool online_enabled, bool display_on) { return online_enabled && display_on; }

inline std::optional<int> MeasuredRtt(online::NetplayLink link, const std::optional<int>& rtt_ms) {
  return link >= online::NetplayLink::kConnected ? rtt_ms : std::nullopt;
}

inline constexpr char kPingDisplayKey[] = "F3";

// Connection profile of the connected GGPO session, as both peers got it from the handshake; null without one. Shown
// in the lobby even with Ping off, so the joiner knows the host's profile before the match; in a fight it follows Ping.
inline std::atomic<const char*> g_connection_profile{nullptr};

// Adds the in-game Ping panel and its F3 toggle.
void CreatePingDisplay(rex::ui::ImGuiDrawer* drawer);

}  // namespace ssf2t
