// Online settings: Online play defaults to Off and, with the ping readout, persists and reaches the runtime cvars and the
// launcher; Infinite Time is locked out while Online play is on; the Ping display toggle; the developer-only Netplay Test
// controls; the small Online page. Headless: no window, no game runtime.
// Run: ssf2t_online_setting_tests

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "corner_overlay.h"
#include "online_page.h"
#include "online_setting.h"
#include "ping_display.h"

#include "trg/settings.h"

using namespace ssf2t;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                 \
  do {                                                              \
    ++g_checks;                                                     \
    if (!(cond)) {                                                  \
      ++g_failures;                                                 \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
    }                                                               \
  } while (0)

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  std::string source = text.str();
  source.erase(std::remove(source.begin(), source.end(), '\r'), source.end());
  return source;
}

std::string ReadSource(const char* name) { return ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "src" / name); }

bool Has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

void TestCornerReadoutsStackWithoutOverlap() {
  CHECK(FrameCounterSlot() == 0 && PingSlot(true) == 1 && PingSlot(false) == 0);
  for (const float scale : {1.0f, 1.5f, 2.25f}) {
    const float font = 18.0f * scale;
    const float width = 1920.0f * scale;
    const CornerPanel fps = CornerPanelAt(width, font, 9.0f * font, font, FrameCounterSlot());
    const CornerPanel ping = CornerPanelAt(width, font, 6.0f * font, font, PingSlot(true));
    const CornerPanel alone = CornerPanelAt(width, font, 6.0f * font, font, PingSlot(false));
    CHECK(fps.x1 == ping.x1 && fps.x1 == width - font);
    CHECK(ping.y0 > fps.y1 && ping.y0 - fps.y1 == font * 0.25f);
    CHECK(ping.y1 - ping.y0 == fps.y1 - fps.y0);
    CHECK(alone.y0 == fps.y0 && alone.x1 == fps.x1);
    CHECK(fps.x0 > 0 && fps.y0 == font);
    CHECK(std::abs(ping.text_x - ping.x0 - font * 0.6f) < 0.01f && std::abs(ping.text_y - ping.y0 - font * 0.3f) < 0.01f);
  }
}

void TestNoDebugOverlayText() {
  CHECK(Has(ReadSource("launcher.cpp"), "\"Shows the game's frame rate in the corner. F2 switches it while playing.\""));
  for (const char* source : {"launcher.cpp", "online_page.cpp", "online_setting.h", "ping_display.h"}) {
    const std::string text = ReadSource(source);
    // F9 is the lobby voice panel (src/social_ui.cpp); only the SDK's removed debug overlays must not be offered.
    CHECK(!Has(text, "F9 debug") && !Has(text, "F4 debug") && !Has(text, "F4 settings") && !Has(text, "debug overlay"));
    CHECK(!Has(text, "settings overlay"));
  }
  for (const char* doc : {"README.md", "docs/online.md", "docs/save-and-achievements.md"}) {
    const std::string text = ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / doc);
    CHECK(!Has(text, "**F9**") && !Has(text, "F9 debug") && !Has(text, "debug overlay") && !Has(text, "F4 settings") &&
          !Has(text, "F3 debug"));
  }
  CHECK(Has(ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "docs/online.md"), "**F3** shows or hides it"));
}

void TestOnlineDefaultsToOff() {
  CHECK(!kDefaultOnlineEnabled);
  CHECK(!kDefaultOnlinePing);
  CHECK(std::string_view(kOnlineEnabledSetting) == "ssf2t_online_enabled");
  CHECK(std::string_view(kOnlinePingSetting) == "ssf2t_online_ping_display");
  const std::string runtime = ReadSource("online_runtime.cpp");
  CHECK(Has(runtime, "REXCVAR_DEFINE_BOOL(ssf2t_online_enabled, ssf2t::kDefaultOnlineEnabled, \"SSF2T\""));
  CHECK(!Has(runtime, "ssf2t_online_name") && !Has(runtime, "ssf2t_online_lobby_visible") && !Has(runtime, "ssf2t_online_connection_test"));
  CHECK(Has(runtime, "REXCVAR_DEFINE_BOOL(ssf2t_online_ping_display, ssf2t::kDefaultOnlinePing, \"SSF2T\""));
}

void TestOnlineSettingPersists() {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ssf2t_online_setting_tests";
  std::filesystem::create_directories(dir);
  const std::string path = (dir / "settings.toml").string();
  std::ofstream(path) << "# player settings\n";

  CHECK(!trg::TextFileSettings(path).GetBool(kOnlineEnabledSetting, kDefaultOnlineEnabled));

  trg::TextFileSettings writer(path);
  writer.Set(kOnlineEnabledSetting, "true");
  writer.Set(kOnlinePingSetting, "true");
  CHECK(writer.Save());
  CHECK(trg::TextFileSettings(path).GetBool(kOnlineEnabledSetting, false));
  CHECK(trg::TextFileSettings(path).GetBool(kOnlinePingSetting, false));
  std::filesystem::remove_all(dir);
}

void TestSettingsReachTheRuntime() {
  const std::string settings = ReadSource("settings.cpp");
  CHECK(Has(settings, "      kOnlineEnabledSetting,\n"));
  CHECK(!Has(settings, "kOnlineNameSetting") && !Has(settings, "kOnlineLobbySetting") && !Has(settings, "kConnectionTestSetting"));
  CHECK(Has(settings, "      kOnlinePingSetting,\n"));
}

void TestInfiniteTimeIsLockedOutWhileOnline() {
  CHECK(InfiniteTimeActive(true, false));
  CHECK(!InfiniteTimeActive(true, true));
  CHECK(!InfiniteTimeActive(false, false));
  CHECK(InfiniteTimeToggleAllowed(false));
  CHECK(!InfiniteTimeToggleAllowed(true));
  CHECK(std::string_view(kInfiniteTimeOnlineNotice) == "Infinite Time is disabled while Online play is enabled.");

  const std::string settings = ReadSource("settings.cpp");
  CHECK(Has(settings, "InfiniteTimeActive(REXCVAR_GET(ssf2t_infinite_time), REXCVAR_GET(ssf2t_online_enabled))"));
  CHECK(Has(settings, "if (!InfiniteTimeToggleAllowed(REXCVAR_GET(ssf2t_online_enabled)))"));
  const std::string app = ReadSource("ssf2t_hd_remix_app.h");
  CHECK(Has(app, "ShowInfiniteTimeMessage(kInfiniteTimeOnlineNotice"));
  CHECK(Has(app, "InfiniteTimeActive(REXCVAR_GET(ssf2t_infinite_time), REXCVAR_GET(ssf2t_online_enabled))"));

  const std::string launcher = ReadSource("launcher.cpp");
  CHECK(Has(launcher, "ui.Info(kInfiniteTimeLabel, kInfiniteTimeOnlineNotice)"));
  const size_t gate = launcher.find("GetBool(kOnlineEnabledSetting, kDefaultOnlineEnabled)) {\n      ui.Info(kInfiniteTimeLabel");
  const size_t toggle = launcher.find("ui.Toggle(kInfiniteTimeLabel");
  CHECK(gate != std::string::npos && toggle != std::string::npos && gate < toggle);
  const std::string page = ReadSource("online_page.cpp");
  CHECK(Has(page, "settings.Set(kInfiniteTimeSetting, \"false\")"));
}

void TestOnlyInfiniteTimeIsLockedAndVisualSettingsStayAvailable() {
  const std::string launcher = ReadSource("launcher.cpp");
  size_t uses = 0;
  for (size_t at = launcher.find("kOnlineEnabledSetting"); at != std::string::npos;
       at = launcher.find("kOnlineEnabledSetting", at + 1)) {
    ++uses;
  }
  CHECK(uses == 1);
  const std::string settings = ReadSource("settings.cpp");
  size_t gates = 0;
  for (size_t at = settings.find("ssf2t_online_enabled"); at != std::string::npos;
       at = settings.find("ssf2t_online_enabled", at + 1)) {
    ++gates;
  }
  CHECK(gates == 2);
}

void TestPingDisplayRules() {
  CHECK(PingText(32) == "Ping: 32 ms");
  CHECK(PingText(std::nullopt) == "Ping: -- ms");
  CHECK(!PingVisible(false, true));
  CHECK(!PingVisible(true, false));
  CHECK(PingVisible(true, true));
  // Without a connected peer the readout stays up and says "--".
  CHECK(PingText(MeasuredRtt(online::NetplayLink::kNone, 40)) == "Ping: -- ms");
  CHECK(PingText(MeasuredRtt(online::NetplayLink::kConnecting, 40)) == "Ping: -- ms");
  CHECK(PingText(MeasuredRtt(online::NetplayLink::kConnected, std::nullopt)) == "Ping: -- ms");
  CHECK(PingText(MeasuredRtt(online::NetplayLink::kConnected, 42)) == "Ping: 42 ms");
  CHECK(PingText(MeasuredRtt(online::NetplayLink::kFighting, 42)) == "Ping: 42 ms");
  CHECK(std::string_view(kPingDisplayKey) == "F3");
  const std::string ping = ReadSource("ping_display.cpp");
  CHECK(Has(ping, "kPingDisplayKey") && !Has(ping, "\"F9\""));
  CHECK(Has(ping, "Online().netplay_info()"));
  CHECK(Has(ping, "DrawCornerText(PingText(MeasuredRtt(link, rtt)), PingSlot(counter));"));
  CHECK(Has(ping, "DrawCornerText(PingText(RoomPing(eos)), PingSlot(counter));"));
  CHECK(Has(ReadSource("frame_counter.cpp"), "DrawCornerText(FrameCounterText(stats), FrameCounterSlot());"));
  CHECK(!Has(ping, "AddRect"));
}

void TestOnlinePageIsSmallAndHasNoLegacyControls() {
  const std::string launcher = ReadSource("launcher.cpp");
  CHECK(Has(launcher, "MakePage(LauncherPage::kOnline, "));
  CHECK(Has(launcher, "online_page_.Draw(ui)"));
  CHECK(Has(launcher, "online_page_.Tick(settings_)"));
  CHECK(!Has(launcher, "BugReport") && !Has(launcher, "PlayNeedsTest") && !Has(launcher, "kConnectionTestRequired"));
  const std::string page = ReadSource("online_page.cpp");
  CHECK(Has(page, "kOnlineEnabledLabel") && Has(page, "kOnlinePingLabel") && Has(page, "Epic Games account"));
  // The legacy online's own controls. Epic friends, invites and lobby chat are the Social feature (F6, F7, F9), which
  // the page only points to.
  for (const char* gone : {"friend code", "Friend code", "Lobby code", "Lobby server", "Connection test", "Online name",
                           "7001", "wss://", "workers.dev", "token"}) {
    CHECK(!Has(page, gone));
  }
  for (const char* file : {"bug_report.cpp", "invite_ui.cpp", "friend_code_field.cpp", "online_tabs.h", "connection_test_gate.h"}) {
    CHECK(!std::filesystem::exists(std::filesystem::path(SSF2T_SOURCE_DIR) / "src" / file));
  }
}

void TestNetplayTestControlsAreDeveloperOnly() {
  const std::string launcher = ReadSource("launcher.cpp");
  const size_t gate = launcher.find("if (DeveloperControlsEnabled()) {");
  const size_t role = launcher.find("ui.Choice(kNetplayRoleLabel");
  const size_t peer = launcher.find("ui.InputText(kNetplayPeerAddressLabel");
  const size_t names = launcher.find("ui.Section(kPlayerNamesTitle");
  CHECK(gate != std::string::npos && gate < role && role < peer && peer < names);
  CHECK(std::string_view(kDeveloperControlsEnv) == "SSF2T_DEVELOPER");
}

void TestPlayerMatchAssignmentDrivesTheSessionNotTheDeveloperSetting() {
  const std::string hook = ReadSource("netplay_hook.cpp");
  CHECK(Has(hook, "(!online_driven_ || base[G::kGameMode] == kOnlineGameMode)"));
  CHECK(Has(hook, "player_match rollback takeover guest={}"));
  const size_t online = hook.find("ssf2t::Online().Assignment()");
  const size_t legacy = hook.find("REXCVAR_GET(ssf2t_netplay_role)", online);
  CHECK(online != std::string::npos && legacy != std::string::npos && online < legacy);
  CHECK(Has(hook, "PumpOnlineService();"));
  CHECK(Has(hook, "Online().SetNetplayLink("));
  CHECK(Has(hook, "session_->rtt_ms()"));
}

void TestGameRuntimeReconnectsWithoutTheLauncher() {
  const std::string app = ReadSource("ssf2t_hd_remix_app.h");
  const size_t skipped = app.find("if (!show_launcher_) {");
  const size_t configured = app.find("ConfigureOnline(defaults.user_data_root, guest_);", skipped);
  const size_t applied = app.find("ApplyMultisampling();", skipped);
  CHECK(skipped != std::string::npos && configured != std::string::npos && configured < applied);
  const std::string runtime = ReadSource("online_runtime.cpp");
  CHECK(Has(runtime, "online runtime reconnect begin"));
  CHECK(!Has(runtime, "kLockAttempts") && !Has(runtime, "InstanceLock") && !Has(runtime, "online_identity"));
  CHECK(Has(ReadSource("window_host.cpp"), "ssf2t::PumpNetplayNetwork(base);"));
}

void TestPlayerMatchHooksCoverBothGuests() {
  const std::string hook = ReadSource("player_match_hook.cpp");
  for (const char* name : {"base013_sub_823C6DF8", "tu023_sub_823C73F0", "base013_sub_839C34D0", "tu023_sub_839C3C30",
                           "base013_sub_839C2B00", "tu023_sub_839C3260", "base013_sub_839C23E0", "tu023_sub_839C2B40",
                           "base013_sub_823CCA10", "tu023_sub_823CCFF0"}) {
    CHECK(Has(hook, (std::string("REX_HOOK_RAW(") + name + ")").c_str()));
  }
  const size_t tu = hook.find("#if SSF2T_TITLE_UPDATE_IMAGE");
  CHECK(tu != std::string::npos && hook.find("tu023_sub_", 0) > tu);
  CHECK(!Has(hook, "token"));
  const std::string cmake = ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "CMakeLists.txt");
  CHECK(Has(cmake, "src/player_match_hook.cpp"));
}

void TestOnlineOffIsTheOnlyGateForTheNetwork() {
  const std::string runtime = ReadSource("online_runtime.cpp");
  CHECK(Has(runtime, "settings.enabled = REXCVAR_GET(ssf2t_online_enabled);"));
  const std::string service = ReadSource("online/online_service.cpp");
  CHECK(Has(service, "if (!settings_.enabled) return;"));
}

void TestDefaultServiceAddressAndVersionSource() {
  const std::string service = ReadSource("online/online_service.h");
  CHECK(!Has(service, "workers.dev") && !Has(service, "kDefaultServiceUrl"));  // no default server of another project
  CHECK(Has(ReadSource("online/online_service.cpp"), "if (config_.url.empty() || !config_.open_channel)"));
  CHECK(!Has(ReadSource("online_runtime.cpp"), "SSF2T_LOBBY") && !Has(ReadSource("online_setting.h"), "SSF2T_LOBBY"));
  const std::string runtime = ReadSource("online_runtime.cpp");
  CHECK(Has(runtime, "config.version = SSF2T_PORT_VERSION;"));
  CHECK(!Has(runtime, "0.2.2"));
}

void TestGameplaySocketLifecycleIsUntouched() {
  const std::string runtime = ReadSource("online_runtime.cpp");
  CHECK(Has(runtime, "if (settings.enabled) EnsureOnlineGameSocket();"));
  CHECK(Has(runtime, "g_game_socket.Open({kNetplayHostPort, kNetplayJoinPort})"));
}

}  // namespace

int main() {
  TestCornerReadoutsStackWithoutOverlap();
  TestNoDebugOverlayText();
  TestOnlineDefaultsToOff();
  TestOnlineSettingPersists();
  TestSettingsReachTheRuntime();
  TestInfiniteTimeIsLockedOutWhileOnline();
  TestOnlyInfiniteTimeIsLockedAndVisualSettingsStayAvailable();
  TestPingDisplayRules();
  TestOnlinePageIsSmallAndHasNoLegacyControls();
  TestNetplayTestControlsAreDeveloperOnly();
  TestPlayerMatchAssignmentDrivesTheSessionNotTheDeveloperSetting();
  TestGameRuntimeReconnectsWithoutTheLauncher();
  TestPlayerMatchHooksCoverBothGuests();
  TestOnlineOffIsTheOnlyGateForTheNetwork();
  TestDefaultServiceAddressAndVersionSource();
  TestGameplaySocketLifecycleIsUntouched();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
