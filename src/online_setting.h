#pragma once

#include <cstdlib>

namespace ssf2t {

inline constexpr char kOnlineEnabledSetting[] = "ssf2t_online_enabled";
inline constexpr bool kDefaultOnlineEnabled = false;
inline constexpr char kOnlineEnabledLabel[] = "Online play";
inline constexpr char kOnlineEnabledHelp[] =
    "Lets the game's own Online Match menu create and join matches. Players meet through the online service; the "
    "fight itself runs directly between your PCs.";

inline constexpr char kOnlinePingSetting[] = "ssf2t_online_ping_display";
inline constexpr bool kDefaultOnlinePing = false;
inline constexpr char kOnlinePingLabel[] = "Ping display";
inline constexpr char kOnlinePingHelp[] =
    "Shows the round trip to the other player in game. F3 switches it while playing.";

// Connection profile the host offers: both peers then use its delay and rollback window (netplay/session.h).
inline constexpr char kNetProfileSetting[] = "ssf2t_net_profile";
inline constexpr char kDefaultNetProfile[] = "competitive";
inline constexpr char kNetProfileLabel[] = "Connection profile";
inline constexpr char kNetProfileHelp[] =
    "Used when you create the match; the other player gets the same. Competitive: delay 1, rollback 8. Balanced: "
    "delay 2, rollback 8. High Latency: delay 3, rollback 12, for distant players.";

// This PC's own input delay with the Competitive profile, as SSF2T_INPUT_DELAY did.
inline constexpr char kInputDelaySetting[] = "ssf2t_input_delay";
inline constexpr char kDefaultInputDelay[] = "profile";
inline constexpr char kInputDelayLabel[] = "Input delay (this PC)";
inline constexpr char kInputDelayHelp[] =
    "Competitive only. 0 answers sooner and corrects more often; the profile's own value is 1.";

inline constexpr char kNetRouteSetting[] = "ssf2t_net_route";
inline constexpr char kDefaultNetRoute[] = "auto";
inline constexpr char kNetRouteLabel[] = "Connection route";
inline constexpr char kNetRouteHelp[] =
    "Auto connects directly when both networks allow it and through Epic's relay otherwise. Direct and Relay force one "
    "of them; both players should choose the same.";

inline constexpr char kVoiceChatSetting[] = "ssf2t_voice_chat";
inline constexpr bool kDefaultVoiceChat = true;
inline constexpr char kVoiceChatLabel[] = "Voice chat";
inline constexpr char kVoiceChatHelp[] =
    "Lets lobbies offer voice. In a lobby, F9 turns your voice on and picks the microphone, output and volume; hold "
    "F8 to talk.";

// Infinite Time changes the simulation both players run, so it cannot be used while Online play is on.
inline constexpr char kInfiniteTimeOnlineNotice[] = "Infinite Time is disabled while Online play is enabled.";
constexpr bool InfiniteTimeActive(bool setting, bool online_enabled) { return setting && !online_enabled; }
constexpr bool InfiniteTimeToggleAllowed(bool online_enabled) { return !online_enabled; }

// Developer only: shows the Netplay Test and Netplay Determinism Test controls in the launcher.
inline constexpr char kDeveloperControlsEnv[] = "SSF2T_DEVELOPER";

inline bool DeveloperControlsEnabled() {
  const char* value = std::getenv(kDeveloperControlsEnv);
  return value && *value && *value != '0';
}

}  // namespace ssf2t
