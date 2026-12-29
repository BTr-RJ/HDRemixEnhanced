#pragma once

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/input/input_system.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/system.h>
#include <rex/version.h>
#include <rex/system/kernel_state.h>
#include <rex/system/user_module.h>
#include <rex/ui/flags.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/windowed_app_context.h>

#include "achievement_toast.h"
#include "achievement_ui.h"
#include "achievements_overlay.h"
#include "active_log.h"
#include "save_states/runtime.h"
#include "save_states/ui.h"
#include "aspect_ratio.h"
#include "character/character_packages.h"
#include "character/ultra_move_storage.h"
#include "character/evil_ryu_audio.h"
#include "character/evil_ryu_palette.h"
#include "character/evil_ryu_sprites.h"
#include "character/roster_cells_hook.h"
#include "character/violent_ken_audio.h"
#include "character/ultra_ending.h"
#include "character/violent_ken_data.h"
#include "diagnostics.h"
#include "frame_counter.h"
#include "message_box_ui.h"
#include "social_ui.h"
#include "game_files.h"
#include "guest_functions.h"
#include "guest_image.h"
#include "infinite_time.h"
#include "infinite_time_ui.h"
#include "diagnostics/input_latency.h"
#include "online/desktop_eos.h"
#include "online/online_session.h"
#include "updater/install_transaction.h"
#include "updater/update_lock.h"
#include "updater/update_platform.h"
#include "online_runtime.h"
#include "online_setting.h"
#include "ping_display.h"
#include "input_summary.h"
#include "internal_render_scale.h"
#include "launcher.h"
#include "log_filter.h"
#include "log_path.h"
#include "bootstrap_refresh.h"
#include "update_config.h"
#include "modal_dialog.h"
#include "overlay_rules.h"
#include "platform.h"
#include "session_log.h"
#include "settings.h"
#include "system_info.h"
#include "trg/game_helpers.h"
#include "user_data.h"
#include "window_host.h"

namespace ssf2t {
namespace music { void configure(const std::filesystem::path&, bool); void shutdown(); }

class SuperStreetFighterApp : public rex::ReXApp {
 public:
  SuperStreetFighterApp(rex::ui::WindowedAppContext& ctx, GuestVersion guest)
      : rex::ReXApp(ctx, "ssf2t_hd_remix", GuestImageConfig(guest)), guest_(guest) {}

  // The recompiled image is fixed when the app is built, so it follows the game files found now. Files that are not
  // ready show the launcher, and Play restarts the program if the files it installs call for the other image.
  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    const auto selected = SelectGuest(CheckGameFiles(DefaultGameDataRoot()));
    if (const char* probe = std::getenv("HDREMIX_VERIFY_LOCAL_BUILD"); probe && std::string_view(probe) == "1") {
      std::exit(selected == GuestVersion::kTitleUpdate023 ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    SetApplicationId();
    const GuestVersion guest = selected.value_or(GuestVersion::kBase013);
    InstallGuestFunctionTable(GuestImageConfig(guest).func_mappings);
    return std::make_unique<SuperStreetFighterApp>(ctx, guest);
  }

 protected:
  void OnConfigurePaths(rex::PathConfig& paths) override {
    shipped_config_ = paths.config_path;
    const std::filesystem::path port_folder = PortFolder();
    if (paths.game_data_root.empty()) {
      paths.game_data_root = DefaultGameDataRoot();
    }
    ChooseUserData(paths, port_folder);
    if (ConfigureLogDestination(PlayerSettingsPath(paths.user_data_root))) return;
    if (const auto inherited = TakeInheritedSessionLog({port_folder / "logs", paths.user_data_root / "logs"})) {
      rex::cvar::SetFlagFromCommandLine("log_file", Utf8(*inherited));
      InstallCrashReports();
    }
    // ReXGlue writes its logs beside the executable, which is read-only inside an AppImage.
    if (!paths.user_data_root.empty() && rex::cvar::GetFlagByName("log_file").empty()) {
      const auto logs = paths.user_data_root / "logs";
      if (const std::filesystem::path file = NextLogFile(logs, "ssf2t_hd_remix"); !file.empty()) {
        rex::cvar::SetFlagByName("log_file", Utf8(file));
      }
    }
  }

  bool SetupPresentation() override {
    if (rex::ReXApp::SetupPresentation()) {
      return true;
    }
    REXLOG_WARN("Graphics unavailable; opening the launcher without graphics");
    RunLauncherWithoutGraphics(DescribeGameFiles());
    return false;
  }

  void OnPostInitLogging() override {
    InitializeProcessUptime();
    if (!std::getenv("HDREMIX_NO_LOG_FILES")) InstallCrashReports();
    const UserDataMessage message = DescribeUserData(user_data_);
    if (message.warning) {
      REXLOG_WARN("{}", message.text);
    } else {
      REXLOG_INFO("{}", message.text);
    }
    LoadPlayerSettings(PlayerSettingsPath(user_data_root()));
    ApplyDetailedLogging();
    InstallSessionLogCleanup();
    RemoveDiscardedSessionLogs();
    TrimSessionLogs(user_data_root()/"logs",false);
    const ApplicationIdentity identity{
        .product = "Super Street Fighter II Turbo HD Remix",
        .version = SSF2T_PORT_VERSION,
        .build_config = BuildConfigurationName(),
        .architecture = ArchitectureName(),
        .sdk = REXGLUE_VERSION_STRING,
        .backend = GraphicsBackendName(),
    };
    REXLOG_INFO("{}", FormatApplicationVersion(identity));
    REXLOG_INFO("{}", FormatBuildIdentity(identity));
    REXLOG_INFO("{}", GameFilesLogText(CheckGameFiles(game_data_root())));
    SetUpCharacterPackages();
    ApplyGraphicsAdapter();
  }

  void OnConfigureFonts(ImFontAtlas* atlas) override {
    LoadLauncherFonts(atlas, window() ? float(window()->GetDpi()) / float(window()->GetMediumDpi()) : 1.0f);
  }

  void OnConfigureStyle(ImGuiStyle&, rex::ui::Style& ui_style) override {
    ApplyAchievementsStyle(ui_style.achievements);
  }

  void OnDpiScaleChanged(float scale) override {
    UpdateLauncherFonts(imgui_drawer(), immediate_drawer(), scale);
  }

  // Online play on: the EOS service, its ports and the Epic sign-in, from the launcher's Online page.
  void StartOnlineSession() {
    if (!REXCVAR_GET(ssf2t_online_enabled)) return;
    online::OnlineChoices choices;
    choices.profile = REXCVAR_GET(ssf2t_net_profile);
    choices.input_delay = REXCVAR_GET(ssf2t_input_delay);
    choices.route = REXCVAR_GET(ssf2t_net_route);
    choices.voice = REXCVAR_GET(ssf2t_voice_chat);
    std::string error;
    if (online::StartOnlineSession(user_data_root(), choices, error)) {
      REXLOG_INFO("Online session ready: EOS {} channel, profile {}, route {}",
                  online::EosChannelName(online::BuildEosChannel()), choices.profile, choices.route);
    } else {
      REXLOG_WARN("Online play is unavailable: {}", error);
    }
  }

  // No update replaces this installation while a game (a match, online or not) runs from it: another launcher's
  // download stops at the lock this process holds until it exits.
  void HoldInstallationWhilePlaying() {
    if (play_lock_) return;
    std::string error;
    play_lock_ = trg::update::UpdateLock::Acquire(PortFolder(), error);
    if (!play_lock_) REXLOG_WARN("Update lock not taken: {}", error);
  }

  void OnPreSetup(rex::RuntimeConfig&) override {
#if defined(_WIN32)
    // An update that stopped halfway (power loss, a killed helper) left its journal: the helper restores the previous
    // files, which this running program cannot replace itself, and starts the game again.
    if (trg::update::InterruptedInstallPending(PortFolder())) {
      std::string error;
      REXLOG_WARN("An update was interrupted; restoring the previous version");
      if (trg::update::StartInterruptedUpdateRecovery(PortFolder(), trg::update::CurrentExecutablePath(), error)) {
        PrepareHardExit();
        std::_Exit(0);
      }
      REXLOG_ERROR("Update recovery could not start: {}", error);
    }
#endif
    if (!ManagedByRecompLauncher() && user_data_root().filename()=="user" &&
        !bootstrap::Refresh(user_data_root().parent_path())) {
      REXLOG_WARN("External launcher update deferred. Start the updated runtime to retry.");
    }
    game_settings_.Capture(PlayerSettingsPath(user_data_root()), shipped_config_);
    show_launcher_ = ShouldShowLauncher(game_data_root());
    if (show_launcher_) {
      PrepareLauncherWindow();
    } else {
      StartOnlineSession();
      online::StartDesktopEos();
    }
    game_settings_.MarkWindowCreated();
  }

  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
    if (window()) {
      window()->SetTitle(kWindowTitle);
    }
    ApplyWindowIcon();
    game_settings_.CaptureLateRegistered();
    if (!show_launcher_ && ShiftHeldAfterWindowOpened()) {
      show_launcher_ = true;
    }
    if (!show_launcher_) {
      HoldInstallationWhilePlaying();
      ConfigureOnline(defaults.user_data_root, guest_);
      ApplyMultisampling();
      ApplyAspectRatio();
      ApplyInternalRenderPath();
      ApplyLanguage();
      ApplyPlayerNames();
      ApplyFightArea();
      ApplyInfiniteTime();
      return defaults;
    }
    if (!imgui_drawer()) {
      ConfigureOnline(defaults.user_data_root, guest_);
      game_settings_.Apply();
      return defaults;
    }
    REXLOG_INFO("Launcher shown");
    LauncherCallbacks callbacks;
    callbacks.play = [this, resume, defaults] {
      app_context().CallInUIThreadDeferred([this, resume, defaults] {
        game_settings_.Apply();
        ApplyDetailedLogging();
        // The online session starts before graphics (the Epic overlay hooks the swap chain), so online play starts
        // a fresh instance that skips the launcher.
        if (REXCVAR_GET(ssf2t_online_enabled) && !online::OnlineSessionStarted() &&
            !std::getenv("SSF2T_EOS_MENU_CONTROL") && RelaunchForOnline(L"--ssf2t_skip_launcher=true")) {
          REXLOG_INFO("Online play starts in a new instance; hard-exiting the launcher.");
          PrepareHardExit();
          std::_Exit(0);
        }
        HoldInstallationWhilePlaying();
        resume(defaults);
      });
    };
    callbacks.window_changed = [this] { return game_settings_.WindowChanged(); };
    callbacks.guest_changed = [this] { return NeedsOtherGuest(CheckGameFiles(game_data_root()), guest_); };
    callbacks.restart = [this] {
      if (!RelaunchSelf(L"--ssf2t_skip_launcher=true")) {
        return false;
      }
      app_context().CallInUIThreadDeferred([] {
        REXLOG_INFO("Restarted in a new window; hard-exiting this process.");
        PrepareHardExit();
        std::_Exit(0);
      });
      return true;
    };
    callbacks.quit = [this] { app_context().CallInUIThreadDeferred([this] { app_context().QuitFromUIThread(); }); };
    callbacks.window_handle = [this] { return window() ? window()->GetNativeWindowHandle() : nullptr; };
    callbacks.window_fullscreen = [this] { return window() && window()->IsFullscreen(); };
    callbacks.set_window_fullscreen = [this](bool fullscreen) {
      if (window()) {
        window()->SetFullscreen(fullscreen);
      }
    };
    const std::filesystem::path port_folder = PortFolder();
    const std::filesystem::path logs_dir = LogsFolder(port_folder, defaults.user_data_root, ActiveLogFile(),
                                                      port_folder != rex::filesystem::GetExecutableFolder());
    ShowLauncher(imgui_drawer(),
                 {defaults.game_data_root, defaults.user_data_root, PlayerSettingsPath(defaults.user_data_root),
                  logs_dir, user_data_.outcome, immediate_drawer()},
                 game_settings_, std::move(callbacks));
    return std::nullopt;
  }

  // The recompiled code belongs to one executable version; any other image in guest memory must not run.
  void OnPostLoadXexImage() override {
    const std::string loaded = LoadedExecutableVersion();
    if (LoadedVersionMatches(guest_, loaded)) {
      REXLOG_INFO("Game executable: version {}", loaded);
      if ((character::EvilRyuPackagesReady() || character::ViolentKenPackagesReady()) &&
          !character::ReserveUltraMoveStorage(runtime()->memory())) {
        constexpr auto message = "Unable to reserve guest memory for the Ultra fighters.";
        REXLOG_ERROR("{}", message);
        rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, message);
        PrepareHardExit();
        std::_Exit(1);
      }
      return;
    }
    const std::string message = DescribeLoadedVersionMismatch(guest_, loaded);
    REXLOG_ERROR("{}", message);
    rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, message);
    PrepareHardExit();
    std::_Exit(1);
  }

  void LaunchModule() override {
    const int monitor = game_settings_.GetInt("monitor", std::atoi(rex::cvar::GetFlagByName("monitor").c_str()));
    StartupWindowInfo startup_window;
    startup_window.fullscreen = window() != nullptr && window()->IsFullscreen();
    startup_window.selected_width =
        game_settings_.GetInt("window_width", std::atoi(rex::cvar::GetFlagByName("window_width").c_str()));
    startup_window.selected_height =
        game_settings_.GetInt("window_height", std::atoi(rex::cvar::GetFlagByName("window_height").c_str()));
    startup_window.configured_width =
        window() != nullptr ? int(window()->GetDesiredLogicalWidth()) : startup_window.selected_width;
    startup_window.configured_height =
        window() != nullptr ? int(window()->GetDesiredLogicalHeight()) : startup_window.selected_height;
    const DrawableSize drawable = CurrentDrawableSize(window());
    startup_window.output_width = drawable.width;
    startup_window.output_height = drawable.height;
    startup_window.controller = ControllerSummary();
    LogStartupDiagnostics(game_settings_, MonitorForSetting(monitor), monitor, game_data_root(), startup_window);
    SetInfiniteTimeXexSupported(InfiniteTimeXexSupported(game_data_root()));
    if (window()) {
      AttachInfiniteTimeKey(window(), [this] {
        if (!InfiniteTimeToggleAllowed(REXCVAR_GET(ssf2t_online_enabled))) {
          ShowInfiniteTimeMessage(kInfiniteTimeOnlineNotice, kInfiniteTimeToggleNoticeSeconds);
          return;
        }
        ShowInfiniteTimeNotice(ToggleInfiniteTime(game_settings_), kInfiniteTimeToggleNoticeSeconds);
      });
    }
    QueueStartupInfiniteTimeNotice(
        InfiniteTimeActive(REXCVAR_GET(ssf2t_infinite_time), REXCVAR_GET(ssf2t_online_enabled)));
    music::configure(user_data_root(),game_settings_.GetBool("audio_mute",false));
    save_states::Configure(user_data_root(), game_data_root());
    ReXApp::LaunchModule();
  }

  // ReXGlue's debug (F3), console (Backtick) and settings (F4) overlays are developer tools; F3 is the Ping display here.
  void OnCreateDialogs(rex::ui::ImGuiDrawer*) override {
    for (const char* bind : kRemovedSdkBinds) rex::ui::UnregisterBind(bind);
  }

  void OnPostSetup() override {
#ifndef __ANDROID__
    {
      std::error_code ec;
      const auto pending = user_data_root() / "direct-start.pending";
      if (std::filesystem::is_directory(std::filesystem::symlink_status(pending, ec)))
        std::filesystem::remove(pending, ec);
    }
#endif
    REXLOG_INFO("{}", DescribeInternalRenderResolution(
                          std::max(1, std::atoi(rex::cvar::GetFlagByName("resolution_scale").c_str())),
                          std::atoi(rex::cvar::GetFlagByName("ssf2t_internal_render_scale").c_str()),
                          GuestWidth(ParseAspectRatio(rex::cvar::GetFlagByName("ssf2t_aspect_ratio")))));
#if defined(_WIN32)
    REXLOG_INFO("Scheduling: {}", trg::TuneProcessScheduling());
#endif
    AttachWindowHost(window(), app_context(), [this] {
      rex::ui::ImGuiDrawer* drawer = imgui_drawer();
      return drawer && drawer->GetIO().WantCaptureMouse;
    });
    if (window()) {
      CheckWindowDisplay(window()->GetNativeWindowHandle(), REXCVAR_GET(monitor));
    }
    if (window() && imgui_drawer()) {
      CreateFrameCounter(imgui_drawer());
      save_states::CreateUi(imgui_drawer(), window());
      CreatePingDisplay(imgui_drawer());
      CreateMessageBoxUi(imgui_drawer(),
                         [this](std::function<void()> work) { app_context().CallInUIThreadDeferred(std::move(work)); });
      CreateInfiniteTimeNotice(imgui_drawer());
      CreateSocialUi(imgui_drawer(), window(),
                     [this](std::function<void()> work) { app_context().CallInUIThreadDeferred(std::move(work)); });
      CreateCursorSync(imgui_drawer());
      ModalDialog::AttachEscapeKey(window());
      // Replaces ReXApp's own callback, which would let the controller through while the overlay is open.
      if (auto* input = static_cast<rex::input::InputSystem*>(runtime()->input_system())) {
        input->SetActiveCallback([this] { return GameInputActive(); });
      }
      SetAchievementsOpener([this] { app_context().CallInUIThreadDeferred([this] { OpenAchievements(); }); });
    }
  }

  void OnShutdown() override {
    save_states::DetachUi();
    save_states::Shutdown();
    music::shutdown();
    online::StopDesktopEos();
    online::StopOnlineSession(DetailedLoggingEnabled());
    latency::Write();
    // ReXApp destroys the window before the runtime; the input drivers must detach while it still exists.
    if (auto* input = runtime() ? runtime()->input_system() : nullptr) {
      input->Shutdown();
    }
    ModalDialog::DetachEscapeKey();
    DetachSocialUi();
    DetachInfiniteTimeKey();
    delete achievements_;
    DetachWindowHost();
    REXLOG_INFO("{}", FormatCleanExit(ProcessUptimeText()));
  }

  // Window close ends the process without teardown: the guest main thread may be inside D3D code that never waits.
  void OnClosing(rex::ui::UIEvent&) override {
    REXLOG_INFO("Window closing, hard-exiting process.");
    online::StopDesktopEos();
    online::StopOnlineSession(DetailedLoggingEnabled());
    latency::Write();
    DiscardSessionLogBeforeHardExit();
    PrepareHardExit();
    std::_Exit(0);
  }

  // F7 toggles the overlay. The overlay is owned here, not by ReXApp.
  std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override {
    switch (ToggleOverlay(achievements_ != nullptr, ModalDialog::AnyOpen())) {
      case OverlayToggle::kClose:
        achievements_->RequestClose();
        break;
      case OverlayToggle::kOpen:
        OpenAchievements();
        break;
      case OverlayToggle::kNone:
        break;
    }
    return nullptr;
  }

  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog() override {
    if (!imgui_drawer() || !immediate_drawer() || !runtime()) {
      return nullptr;
    }
    return std::make_unique<AchievementToast>(imgui_drawer(), immediate_drawer(), runtime());
  }

 private:
  std::optional<trg::update::UpdateLock> play_lock_;
  // Before the launcher: its Online page and the online service ask which fighters this install can offer.
  void SetUpCharacterPackages() {
    const auto packages = character::ResolveCharacterPackages(user_data_root(),
        character::CharacterPackageFolder(rex::filesystem::GetExecutableFolder()), game_data_root());
    character::SetEvilRyuPaletteDirectory(packages);
    character::SetEvilSpriteDirectory(packages);
    character::SetEvilAudioDirectory(packages);
    character::SetViolentKenDirectory(packages);
    character::SetUltraEndingDirectory(packages);
    character::SetRosterCellDirectories(packages, game_data_root());
    character::SetViolentKenAudioDirectory(packages);
    const character::CharacterPackageReport report = character::ValidateCharacterPackages(packages);
    for (size_t index = 0; index < report.statuses.size(); ++index) {
      if (report.statuses[index] == character::PackageStatus::kValid) continue;
      REXLOG_WARN("Character package {}: {}", character::kCharacterPackages[index].file,
                  character::PackageStatusName(report.statuses[index]));
    }
    REXLOG_INFO("Character packages: {} of {} valid, Evil Ryu {}, Violent Ken {}", report.valid, report.statuses.size(),
                report.evil_ryu ? "ready" : "disabled", report.violent_ken ? "ready" : "disabled");
  }

  static std::filesystem::path DefaultGameDataRoot() {
    const std::string configured = REXCVAR_GET(game_data_root);
    return configured.empty() ? PortFolder() / "game" : std::filesystem::path(configured);
  }

  GraphicsFallbackInfo DescribeGameFiles() const {
    switch (CheckGameFiles(game_data_root()).state) {
      case GameFiles::kReady:
        return {Utf8(game_data_root()), "Ready", true};
      case GameFiles::kUnsupported:
        return {Utf8(game_data_root()), "Unsupported version", false};

      case GameFiles::kUpdateUnsupported:
        return {Utf8(game_data_root()), "Unsupported Title Update", false};
      default:
        return {Utf8(game_data_root()), "Setup required", false};
    }
  }

  std::string LoadedExecutableVersion() const {
    if (!runtime() || !runtime()->kernel_state()) {
      return {};
    }
    auto module = runtime()->kernel_state()->GetExecutableModule();
    rex::xex2_opt_execution_info* info = nullptr;
    if (!module || XFAILED(module->GetOptHeader(rex::XEX_HEADER_EXECUTION_INFO, &info)) || info == nullptr) {
      return {};
    }
    return FormatXexVersion(info->version_value);
  }

  bool GameInputActive() const {
    if (online::DesktopEosInputCaptured()) return false;
    rex::ui::ImGuiDrawer* drawer = imgui_drawer();
    return ssf2t::GameInputActive(ModalDialog::AnyOpen(), drawer && drawer->HasDialogs(),
                                  drawer && drawer->GetIO().WantCaptureMouse);
  }

  void OpenAchievements() {
    if (achievements_ || ModalDialog::AnyOpen() || !runtime() || !runtime()->kernel_state() || !imgui_drawer() ||
        !immediate_drawer()) {
      return;
    }
    achievements_ = new AchievementsOverlay(imgui_drawer(), immediate_drawer(), runtime(), &achievements(), [this] {
      achievements_ = nullptr;
    });
  }

  // The cache folder ReXGlue derived from the system root follows the user data root unless it was set explicitly.
  void ChooseUserData(rex::PathConfig& paths, const std::filesystem::path& port_folder) {
    user_data_ = SelectUserData({port_folder, paths.user_data_root, !REXCVAR_GET(user_data_root).empty()});
    if (user_data_.root == paths.user_data_root) {
      return;
    }
    paths.user_data_root = user_data_.root;
    if (REXCVAR_GET(cache_root).empty()) {
      paths.cache_root = user_data_.root / "cache";
    }
  }

  const GuestVersion guest_;
  std::filesystem::path shipped_config_;
  GameSettings game_settings_;
  UserDataSelection user_data_;
  AchievementsOverlay* achievements_ = nullptr;
  bool show_launcher_ = false;
};

}  // namespace ssf2t
