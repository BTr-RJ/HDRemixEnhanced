#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <format>
#include <sstream>
#include <thread>
#include <string_view>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/ui/windowed_app_context.h>
#include <trg/platform.h>

#include "launcher.h"
#include "character/character_packages.h"
#include "windows_storage.h"
#include "log_path.h"
#include "session_log.h"
#include "log_filter.h"
#include "platform.h"
#include "settings.h"
#include "update_config.h"
#include "updater/update_platform.h"
#include "updater/install_transaction.h"

REXCVAR_DEFINE_BOOL(ssf2t_show_launcher, false, "SSF2T", "Open Marquee once without changing the saved startup choice");

namespace ssf2t {
namespace {

std::filesystem::path InstallDirectory() {
#ifdef _WIN32
  wchar_t* value = nullptr;
  size_t length = 0;
  if (ManagedByRecompLauncher()) {
    if (_wdupenv_s(&value, &length, L"RECOMPLAUNCHER_DATA") != 0 || !value) return {};
    std::unique_ptr<wchar_t, decltype(&std::free)> managed(value, &std::free);
    const std::filesystem::path data(managed.get());
    return data.is_absolute() && data.has_relative_path() ? data : std::filesystem::path{};
  }
  return storage::Resolve(rex::filesystem::GetExecutableFolder());
#else
  if (ManagedByRecompLauncher()) {
    const char* managed = std::getenv("RECOMPLAUNCHER_DATA");
    if (!managed) return {};
    const std::filesystem::path data(managed);
    return data.is_absolute() && data.has_relative_path() ? data : std::filesystem::path{};
  }
  if (const char* root = std::getenv("HDREMIX_DATA")) {
    const std::filesystem::path path(root);
    return path.is_absolute() && path.has_relative_path() ? path : std::filesystem::path{};
  }
  const char* data = std::getenv("XDG_DATA_HOME");
  if (data && std::filesystem::path(data).is_absolute()) return std::filesystem::path(data) / "btr-rj/hdremixenhanced";
  const char* home = std::getenv("HOME");
  return home && *home ? std::filesystem::path(home) / ".local/share/btr-rj/hdremixenhanced" : std::filesystem::path{};
#endif
}

std::filesystem::path InstalledProgram(const std::filesystem::path& data) {
  const auto runtime = data / "runtime";
  std::error_code ec;
#ifdef _WIN32
  std::ifstream pointer(runtime / "active");
  std::string slot;
  if (!std::getline(pointer, slot) || slot.size() != 32 || slot.find_first_not_of("0123456789abcdef") != std::string::npos) {
    return {};
  }
  const auto program = runtime / slot / "ssf2t_hd_remix.exe";
#else
  const auto program = runtime / "HDRemixEnhanced.AppImage";
#endif
  return std::filesystem::is_regular_file(program, ec) ? program : std::filesystem::path{};
}

void DisplayBuildOutput(trg::Task& task, std::string_view line) {
  if (line.starts_with("download ")) {
    long long done = 0, total = 0, rate = 0;
    std::istringstream fields(std::string(line.substr(9)));
    if (!(fields >> done >> total >> rate) || done < 0 || (total > 0 && done > total) || rate < 0) return;
    const auto mib = [](long long value) { return double(value) / (1024 * 1024); };
    std::string detail = std::format("{:.1f}", mib(done));
    if (total > 0) detail += std::format(" / {:.1f}", mib(total));
    detail += std::format(" MiB · {:.1f} MiB/s", mib(rate));
    if (total > done && rate > 0) {
      const auto eta = (total - done) / rate;
      detail += std::format(" · ~{}:{:02}", eta / 60, eta % 60);
    }
    task.SetLabel("Downloading installation files");
    task.SetDetail(std::move(detail));
    task.Progress(done, total);
  } else if (line.starts_with("progress ")) {
    const auto separator = line.find(' ', 9);
    if (separator != std::string_view::npos) {
      // Phase announcements have no measurable total. Ninja supplies counts
      // separately, so displaying a phase does not invent a percentage.
      task.SetLabel(std::string(line.substr(separator + 1)));
      task.SetDetail({});
      if (!line.substr(separator + 1).starts_with("Compiling")) task.Progress(0, 0);
    }
  } else if (line.starts_with("[")) {
    const auto slash = line.find('/');
    const auto close = line.find(']');
    if (slash == std::string_view::npos || close == std::string_view::npos || slash >= close) return;
    long long done = 0;
    long long total = 0;
    const auto a = std::from_chars(line.data() + 1, line.data() + slash, done);
    const auto b = std::from_chars(line.data() + slash + 1, line.data() + close, total);
    if (a.ec == std::errc{} && b.ec == std::errc{} && a.ptr == line.data() + slash &&
        b.ptr == line.data() + close && done >= 0 && total > 0 && done <= total) task.Progress(done, total);
  }
}

class MarqueeApp final : public rex::ReXApp {
 public:
  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& context) {
    SetApplicationId();
    return std::make_unique<MarqueeApp>(context);
  }

  explicit MarqueeApp(rex::ui::WindowedAppContext& context)
      : ReXApp(context, "ssf2t_hd_remix", {}), data_(InstallDirectory()), kit_(rex::filesystem::GetExecutableFolder()) {
#ifndef _WIN32
    // The source AppImage places the launcher under usr/bin.
    kit_ = kit_.parent_path().parent_path();
#endif
  }

 private:
  void OnConfigurePaths(rex::PathConfig& paths) override {
    if (data_.empty()) return;
    paths.game_data_root = data_ / "game";
    paths.user_data_root = data_ / "user";
    if (ConfigureLogDestination(PlayerSettingsPath(paths.user_data_root))) return;
    // Keep Marquee logs under the selected persistent directory.
    if (!data_.empty() && rex::cvar::GetFlagByName("log_file").empty()) {
      if (const auto log = NextLogFile(paths.user_data_root / "logs", "marquee"); !log.empty()) {
        rex::cvar::SetFlagByName("log_file", Utf8(log));
      }
    }
  }

  void OnPostInitLogging() override {
    LoadPlayerSettings(PlayerSettingsPath(user_data_root()));
    if (!data_.empty()) {
      auto base = rex::filesystem::GetExecutableFolder();
#ifndef _WIN32
      // For an independent AppImage, the source next to the user's file
      // is outside the read-only mount. Extracted and managed launches use
      // the AppDir. Never derive a destination from APPIMAGE or the cwd.
      auto root = kit_;
      if (!ManagedByRecompLauncher()) {
        if (const char* image = std::getenv("APPIMAGE"); image && std::filesystem::path(image).is_absolute()) {
          std::error_code ec;
          const auto actual = std::filesystem::canonical(image, ec);
          if (!ec && std::filesystem::is_regular_file(actual, ec)) root = actual.parent_path();
        }
      }
      if (root.is_absolute() && root != base) {
        std::error_code ec;
        if (std::filesystem::is_directory(character::CharacterPackageFolder(base), ec))
          character::ResolveCharacterPackages(user_data_root(), character::CharacterPackageFolder(base));
        base = root;
      }
#endif
      character::ResolveCharacterPackages(user_data_root(), character::CharacterPackageFolder(base), data_ / "game");
    }
    ApplyDetailedLogging();
    InstallSessionLogCleanup();
    RemoveDiscardedSessionLogs();
    TrimSessionLogs(user_data_root()/"logs",false);
  }

  trg::update::UpdateConfig RuntimeUpdate() const {
    const auto runtime = InstalledProgram(data_);
    if (runtime.empty()) return {};
    auto config = MakeUpdateConfig(runtime.parent_path(), runtime);
    config.restart_arguments = {"--game_data_root=" + Utf8(data_ / "game"),
                                "--user_data_root=" + Utf8(data_ / "user")};
    return config;
  }

  bool CanStartDirectly() {
    if (data_.empty() || REXCVAR_GET(ssf2t_show_launcher) || settings_.GetBool("ssf2t_launcher", true) ||
        ShiftHeld() || InstalledProgram(data_).empty() || !SelectGuest(CheckGameFiles(data_ / "game"))) return false;
    std::error_code ec;
    if (std::filesystem::exists(data_ / "user/direct-start.pending", ec) || ec ||
        trg::update::InterruptedInstallPending(InstalledProgram(data_).parent_path())) return false;
    if (!settings_.GetBool("ssf2t_auto_update", true) || ManagedByRecompLauncher()) return true;
    using namespace trg::update;
    check_ = std::make_unique<UpdateController>(RuntimeUpdate());
    if (!check_->Configured()) return true;
    check_->StartCheck();
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    while (check_->snapshot().state == UpdateState::kChecking && std::chrono::steady_clock::now() < end) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      check_->Poll();
    }
    // Do not hide an available update. If the network is slow let the UI finish the same check.
    const auto state = check_->snapshot().state;
    return state == UpdateState::kNoUpdate || state == UpdateState::kFailed;
  }

  bool SetupPresentation() override {
    settings_.Capture(PlayerSettingsPath(user_data_root()), rex::filesystem::GetExecutableFolder() / "ssf2t_hd_remix.toml");
    if (CanStartDirectly()) {
      // The child acknowledges startup after it has initialized its runtime. A crash before
      // that point brings the player back to Installation on the next launch.
      std::error_code ec;
      if (std::filesystem::create_directory(data_ / "user/direct-start.pending", ec) && Play()) {
        direct_ = true;
        return true;
      }
    }
    return rex::ReXApp::SetupPresentation();
  }

  void OnPreSetup(rex::RuntimeConfig& config) override {
    config.gpu_plugin = "xenos";
    settings_.Capture(PlayerSettingsPath(user_data_root()), rex::filesystem::GetExecutableFolder() / "ssf2t_hd_remix.toml");
    PrepareLauncherWindow();
  }

  void OnClosing(rex::ui::UIEvent&) override {
    // ReXApp terminates via _Exit here, bypassing atexit even for a normal close.
    DiscardSessionLogBeforeHardExit();
    PrepareHardExit();
    std::_Exit(0);
  }

  void OnShutdown() override { DiscardSessionLogBeforeHardExit(); }

  void OnConfigureFonts(ImFontAtlas* atlas) override {
    LoadLauncherFonts(atlas, window() ? float(window()->GetDpi()) / float(window()->GetMediumDpi()) : 1.0f);
  }

  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& paths,
                                                 std::function<void(rex::PathConfig)>) override {
    if (direct_) {
      app_context().CallInUIThreadDeferred([this] { app_context().QuitFromUIThread(); });
      return std::nullopt;
    }
    window()->SetTitle("HD Remix Enhanced");
    ApplyWindowIcon();
    settings_.CaptureLateRegistered();
    auto quit = [this] { app_context().CallInUIThreadDeferred([this] { app_context().QuitFromUIThread(); }); };
    if (!imgui_drawer() || data_.empty()) {
      quit();
      return std::nullopt;
    }
#ifdef _WIN32
    if (!ManagedByRecompLauncher()) storage::Logs(data_, true);
#endif
    LauncherCallbacks callbacks;
    callbacks.quit = quit;
    callbacks.runtime_ready = [data = data_] { return !InstalledProgram(data).empty(); };
    callbacks.prepare_runtime = [data = data_, kit = kit_](const GameInstallSources& sources, trg::Task& task) {
      std::error_code ec;
      const auto logs = data / "user/logs";
      std::filesystem::create_directories(logs, ec);
      if (ec) return std::string("Could not create the local installation folder.");
      const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
      const auto log = logs / ("installation-" + std::to_string(stamp) + ".log");
      std::string error;
      if (!trg::update::PrepareLocalRuntime(kit, data, sources.game, sources.title_update, log, SSF2T_PORT_VERSION,
                                            [&task] { return task.cancelled(); },
                                            [&task](std::string_view line) { DisplayBuildOutput(task, line); }, error)) {
        return error;
      }
      // A previous local distribution can sit next to either user-selected
      // input. Never walk Downloads or another profile, or write to the source.
      if (!ManagedByRecompLauncher()) {
        const auto first = sources.game.parent_path();
        const auto second = sources.title_update.parent_path();
        if (first.is_absolute())
          character::ResolveCharacterPackages(data / "user", character::CharacterPackageFolder(first));
        if (second.is_absolute() && second != first)
          character::ResolveCharacterPackages(data / "user", character::CharacterPackageFolder(second));
      }
      return std::string{};
    };
    callbacks.launch_runtime = [this] { return Play(); };
    callbacks.runtime_update_config = [this] { return RuntimeUpdate(); };
    callbacks.startup_check = [this] { return std::move(check_); };
    callbacks.window_handle = [this] { return window()->GetNativeWindowHandle(); };
    callbacks.window_fullscreen = [this] { return window()->IsFullscreen(); };
    callbacks.set_window_fullscreen = [this](bool fullscreen) { window()->SetFullscreen(fullscreen); };
    ShowLauncher(imgui_drawer(), {paths.game_data_root, paths.user_data_root, PlayerSettingsPath(paths.user_data_root),
                                   paths.user_data_root / "logs", UserDataOutcome::kPortable, immediate_drawer()},
                 settings_, std::move(callbacks));
    // The launcher owns the window but never constructs or resumes the guest.
    return std::nullopt;
  }

  bool Play() {
    auto program = InstalledProgram(data_);
    if (program.empty()) return false;
    std::vector<std::string> arguments = {"--ssf2t_skip_launcher=true",
                                          "--game_data_root=" + Utf8(data_ / "game"),
                                          "--user_data_root=" + Utf8(data_ / "user")};
#ifdef _WIN32
    std::error_code ec;
    if (settings_.GetBool("ssf2t_online_enabled", false) &&
        std::filesystem::is_regular_file(program.parent_path() / "EOSBootstrapper.exe", ec)) {
      program = program.parent_path() / "EOSBootstrapper.exe";
    }
#else
    arguments.insert(arguments.begin(), {"--play", "--install=" + Utf8(data_)});
    program = kit_ / "AppRun";
#endif
    std::string error;
    const bool started = trg::update::LaunchApplication(program, arguments, program.parent_path(), error);
    if (!started) REXLOG_WARN("{}", error);
    return started;
  }

  const std::filesystem::path data_;
  std::filesystem::path kit_;
  bool direct_ = false;
  std::unique_ptr<trg::update::UpdateController> check_;
  GameSettings settings_;
};

}  // namespace
}  // namespace ssf2t

REX_DEFINE_APP(HDRemixEnhanced, ssf2t::MarqueeApp::Create)
