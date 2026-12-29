#include "launcher.h"
#include "music/editor.h"
#include "music/preview.h"
#include "build_cleanup.h"
#include <future>

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/ui/image_decode.h>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/version.h>

#include "trg/launcher.h"
#include "trg/platform.h"

#include "active_log.h"
#include "aspect_ratio.h"
#include "character/akuma.h"
#include "character/akuma_bug_fixes.h"
#include "character/character_packages.h"
#include "character/ultra_fighters.h"
#include "dpi.h"
#include "fight_area.h"
#include "file_picker.h"
#include "game_files.h"
#include "graphics_adapters.h"
#include "imgui_gamepad.h"
#include "infinite_time.h"
#include "internal_render_scale.h"
#include "keybinds.h"
#include "language_setting.h"
#include "localization/active_language.h"
#include "localization/ui_text.h"
#include "local_player_name.h"
#include "port_display_version.h"
#include "port_display_version.h"
#include "netplay/packet.h"
#include "netplay_setting.h"
#include "online_page.h"
#include "online_runtime.h"
#include "online_setting.h"
#include "player_name_setting.h"
#include "launcher_achievements.h"
#include "log_filter.h"
#include "session_log.h"
#include "launcher_assets.h"
#include "launcher_pages.h"
#include "launcher_quit.h"
#include "platform.h"
#include "presentation_setting.h"
#include "settings.h"
#include "system_info.h"
#include "ssf2t_release_source.h"
#include "update_config.h"
#include "updater/install_integrity.h"
#include "updater/update_paths.h"
#include "updater/update_ui.h"
#include "updater/update_platform.h"
#include "windows_storage.h"

namespace ssf2t {
namespace {

// Logical pixels.
constexpr std::pair<int, int> kLauncherWindowSize = {1280, 720};
// Share of the primary display's work area the launcher may take.
constexpr double kLauncherMaxShare = 0.9;
// How long the saved message stays on screen before the game starts.
constexpr double kPlayFeedbackSeconds = 0.4;

constexpr ImGuiConfigFlags kNavFlags = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;

constexpr char kAuthorUrl[] = "https://github.com/BTr-RJ";
constexpr char kRepositoryUrl[] = "https://github.com/BTr-RJ/HDRemixEnhanced";

// Street Fighter orange over a dark ember background.
const ImVec4 kAccent = ImVec4(1.00f, 0.52f, 0.08f, 1.0f);
const ImVec4 kEmber = ImVec4(0.42f, 0.18f, 0.04f, 1.0f);

trg::Theme LauncherTheme() {
  trg::Theme theme = trg::Theme::Ember().WithAccent(ImVec4(1.0f, 0.77f, 0.35f, 1.0f));
  theme.bg = ImVec4(0.082f, 0.055f, 0.071f, 1);
  theme.panel = ImVec4(0.13f, 0.082f, 0.067f, 0.96f);
  theme.frame = ImVec4(0.063f, 0.071f, 0.106f, 1);
  theme.frame_hot = ImVec4(0.25f, 0.13f, 0.09f, 1);
  theme.frame_active = ImVec4(0.32f, 0.16f, 0.09f, 1);
  theme.popup = theme.panel;
  theme.text = ImVec4(1.0f, 0.965f, 0.914f, 1);
  theme.dim = ImVec4(0.816f, 0.749f, 0.718f, 1);
  theme.border_panel = ImVec4(0.53f, 0.35f, 0.26f, 0.43f);
  theme.border_row = theme.border_panel;
  theme.good = kEmber;
  theme.good_dot = theme.accent;
  return theme;
}

// Marquee cards size themselves to the translated text and keep navigation in the page.
template <typename Draw>
void MarqueeCard(trg::Ui& ui, const char* id, Draw content, float height = 0.0f) {
  const float s = ui.scale();
  ImGui::PushStyleColor(ImGuiCol_Border, ui.theme().border_panel);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ui.theme().panel);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(17 * s, 15 * s));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, s);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9 * s);
  ImGuiChildFlags flags = ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened;
  if (height <= 0) flags |= ImGuiChildFlags_AutoResizeY;
  if (ImGui::BeginChild(id, ImVec2(0, height), flags, height > 0 ? ImGuiWindowFlags_NoScrollbar : ImGuiWindowFlags_None)) {
    content();
    ui.EndRows();
  }
  ImGui::EndChild();
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(2);
}

void MarqueeLabel(trg::Ui& ui, const char* label) {
  ImGui::PushStyleColor(ImGuiCol_Text, ui.theme().accent);
  ImGui::PushFont(ui.fonts().bold, 14);
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(Tr(label));
  ImGui::PopTextWrapPos();
  ImGui::PopFont();
  ImGui::PopStyleColor();
}

std::unique_ptr<rex::ui::ImmediateTexture> LoadLauncherImage(rex::ui::ImmediateDrawer* drawer, const char* file,
                                                             bool whiten_transparent = false) {
  const std::filesystem::path path = LauncherImagePath(rex::filesystem::GetExecutableFolder(), file);
  if (!drawer) {
    REXLOG_WARN("Launcher image unavailable without an immediate drawer: {}", file);
    return nullptr;
  }
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    REXLOG_WARN("Launcher image not found: {}", file);
    return nullptr;
  }
  const std::vector<uint8_t> encoded((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  int width = 0;
  int height = 0;
  std::vector<uint8_t> pixels = rex::ui::DecodeImageRGBA(encoded.data(), encoded.size(), width, height);
  if (pixels.empty() || width <= 0 || height <= 0) {
    REXLOG_WARN("Launcher image could not be decoded: {}", file);
    return nullptr;
  }
  if (whiten_transparent) {
    // Transparent texels are white too, so linear filtering does not darken the icon edge.
    for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
      if (pixels[i + 3] == 0) pixels[i] = pixels[i + 1] = pixels[i + 2] = 255;
    }
  }
  return drawer->CreateTexture(uint32_t(width), uint32_t(height), rex::ui::ImmediateTextureFilter::kLinear, false,
                               pixels.data());
}

trg::Fonts g_fonts;
float g_font_density = 1.0f;

const char* TranslateLauncherText(const char* english) { return Tr(english); }

GameCheck CheckAndLogGameFiles(const std::filesystem::path& game_dir) {
  const GameCheck check = CheckGameFiles(game_dir);
  if (check.state == GameFiles::kUnsupported || check.state == GameFiles::kUpdateUnsupported) {
    REXLOG_WARN("{}", GameFilesLogText(check));
  }
  return check;
}

// Written by the install job, read once the Task has finished.
struct InstallOutcome {
  InstallResult result;
  GameCheck files;
};

// The theme's only alert colours; destructive actions use them instead of the accent.
void PushDangerButton(const trg::Theme& t) {
  ImGui::PushStyleColor(ImGuiCol_Button, t.warn);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(t.warn.x + 0.12f, t.warn.y + 0.10f, t.warn.z + 0.05f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(t.warn.x - 0.05f, t.warn.y - 0.04f, t.warn.z - 0.02f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, t.text);
}

std::string Size(int width, int height) {
  return std::to_string(width) + " \xC3\x97 " + std::to_string(height);
}

std::vector<trg::Option> RenderResolutionOptions(AspectRatio aspect) {
  std::vector<trg::Option> options;
  for (int scale = 1; scale <= 4; ++scale) {
    std::string label = scale == 1 ? std::string(Tr("Original")) : std::to_string(scale) + "x";
    label += " \xE2\x80\x94 " + std::to_string(GuestWidth(aspect) * scale) + "x" + std::to_string(kGuestHeight * scale);
    if (scale == 2) {
      label += Tr(" \xE2\x80\x94 Recommended for 1440p");
    }
    options.push_back({std::to_string(scale), label});
  }
  return options;
}

std::string DisplayUrl(const char* url) {
  const std::string text = url;
  const size_t scheme = text.find("://");
  return scheme == std::string::npos ? text : text.substr(scheme + 3);
}

std::vector<trg::Option> AspectRatioOptions() {
  std::vector<trg::Option> options;
  for (const AspectRatioInfo& info : kAspectRatios) {
    options.push_back({info.key, info.label});
  }
  return options;
}

class LauncherDialog final : public rex::ui::ImGuiDialog {
 public:
  LauncherDialog(rex::ui::ImGuiDrawer* drawer, LauncherPaths paths, GameSettings& settings,
                 LauncherCallbacks callbacks)
      : ImGuiDialog(drawer),
        paths_(std::move(paths)),
        cb_(std::move(callbacks)),
        settings_(settings),
        monitors_(ListMonitors()),
        graphics_adapters_(ListGraphicsAdapters()) {
    SetGameFiles(CheckAndLogGameFiles(paths_.game_dir));
    header_art_ = LoadLauncherImage(paths_.immediate_drawer, "header-art.png");
    trg::SetTranslator(&TranslateLauncherText);
    // Versions before the launcher language had one language for both: an update keeps showing that one.
    if (settings_.Get(kLauncherLanguageSetting, "").empty()) {
      settings_.Set(kLauncherLanguageSetting, settings_.Get(kLanguageSetting, kDefaultLanguage));
    }
    localization::SetActiveLanguage(LauncherLanguage());
    launcher_ = std::make_unique<trg::Launcher>(MakeConfig());
    std::error_code startup_ec;
    if (cb_.prepare_runtime && (!playable_ || std::filesystem::exists(paths_.user_dir/"direct-start.pending", startup_ec))) {
      launcher_->GoToPage(int(LauncherPage::kInstallation));
      if (playable_) launcher_->SetStatus(Tr("The last launch did not finish. Try Play or repair the installation."),10);
    }
    auto_update_ = settings_.Get("ssf2t_auto_update", "true") != "false";
    if (cb_.startup_check) updater_ = cb_.startup_check();
    if (!updater_) {
      updater_ = std::make_unique<trg::update::UpdateController>(
          cb_.runtime_update_config ? cb_.runtime_update_config() : MakeUpdateConfig(PortFolder()));
      if (auto_update_ && updater_->Configured()) updater_->StartCheck();
    }
    if (WindowFullscreen()) {
      restore_when_windowed_ = true;
      RequestFullscreen(false);
    } else {
      StartInSavedState();
    }
  }

 protected:
  void OnDraw(ImGuiIO& io) override {
    if (done_) {
      return;
    }
    localization::SetActiveLanguage(LauncherLanguage());
#ifdef _WIN32
    PollCopy();
    if (done_) return;
#endif
    PollMaintenance();
    PollInstall();
    PollFilePicker();
    PollUpdate();
    PollOnline();
    TrackPlacement();
    if (!nav_taken_) {
      saved_nav_flags_ = io.ConfigFlags & kNavFlags;
      saved_has_gamepad_ = io.BackendFlags & ImGuiBackendFlags_HasGamepad;
      io.ConfigFlags |= kNavFlags;
      nav_taken_ = true;
    }
    gamepad_.Update(io);
    if (!starting_ && ImGui::IsKeyPressed(ImGuiKey_F11, false) && !fullscreen_gate_.Pending()) {
      ToggleLauncherFullscreen();
    }
    if (starting_ && ImGui::GetTime() - play_started_ >= kPlayFeedbackSeconds && !LeavingFullscreen()) {
      StartGame();
      return;
    }
    if (starting_) {
      // TRG's hotkeys read the same key state, so release it before Frame() runs.
      io.ClearInputKeys();
      io.ClearInputMouse();
    }
    ImGui::BeginDisabled(starting_);
    launcher_->SetPixelRatio(g_font_density);
    editor_frame_=false;
    const trg::Result result = launcher_->Frame();
    if (!editor_frame_ && preview_.active) preview_.stop();
    ImGui::EndDisabled();
    if (starting_) {
      DrawStartingMessage();
    }
    switch (result) {
      case trg::Result::kPlay:
        RequestPlay();
        break;
      case trg::Result::kQuit:
        if (!starting_ && LauncherQuitAllowed(ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
          Finish(cb_.quit);
        }
        break;
      case trg::Result::kNone:
        break;
    }
  }

  // Every PLAY (mouse, Enter, Xbox Start) ends here. The one save happens here; StartGame never saves.
  void RequestPlay() {
    preview_.stop();
    if (starting_ || install_.running() || !playable_ || music_task_.valid()) {
      return;
    }
    if (!launcher_->Save()) {
      return;
    }
    starting_ = true;
    play_started_ = ImGui::GetTime();
    launcher_->SetStatus("", 0.0);
  }

  void StartGame() {
    // The game builds its own runtime next; the one that read the achievements must be gone.
    achievements_.reset();
    if (cb_.launch_runtime) {
      if (cb_.launch_runtime()) {
        Finish(cb_.quit);
      } else {
        starting_ = false;
        launcher_->SetStatus("Could not start the installed game. Open Installation to repair it.", 8);
      }
      return;
    }
    const bool new_window = cb_.window_changed && cb_.window_changed();
    const bool other_image = cb_.guest_changed && cb_.guest_changed();
    if (new_window || other_image) {
      if (cb_.restart && cb_.restart()) {
        Finish(nullptr);
        return;
      }
      starting_ = false;
      launcher_->SetStatus("Could not restart the game. Press Play to try again.", 8);
      return;
    }
    RestoreStartupWindow();
    Finish(cb_.play);
  }

  // Drawn outside the disabled frame so the message keeps full brightness.
  void DrawStartingMessage() {
    const char* kText = Tr("Settings saved. Starting game...");
    ImFont* font = g_fonts.semibold ? g_fonts.semibold : ImGui::GetFont();
    const float size = g_fonts.size * 1.25f;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 text_size = font->CalcTextSizeA(size, FLT_MAX, 0.0f, kText);
    const ImVec2 pos(vp->Pos.x + (vp->Size.x - text_size.x) * 0.5f,
                     vp->Pos.y + (vp->Size.y - text_size.y) * 0.5f);
    ImGui::GetForegroundDrawList()->AddText(font, size, pos, ImGui::GetColorU32(kAccent), kText);
  }

  // Runs inside the last frame; the in-game overlays share this ImGui context.
  void OnClose() override {
    ReleaseUpdater();
    ImGuiIO& io = GetIO();
    gamepad_.Release(io);
    io.ConfigFlags = (io.ConfigFlags & ~kNavFlags) | saved_nav_flags_;
    io.BackendFlags = (io.BackendFlags & ~ImGuiBackendFlags_HasGamepad) | saved_has_gamepad_;
  }

 private:
  void Finish(std::function<void()> action) {
    done_ = true;
    ReleaseUpdater();
    if (!skip_finish_save_) {
      SavePlacement(placement_.Flush());
    }
    REXLOG_INFO("Launcher closed");
    Close();
    if (action) {
      action();
    }
  }

  void ReleaseUpdater() {
    if (!updater_) {
      return;
    }
    updater_->Cancel();
    if (updater_->Busy()) {
      // Do not join a network call on the UI thread when the launcher leaves.
      updater_.release();
    }
  }

  void PollUpdate() {
    if (updater_) {
      updater_->Poll();
      // Automatic updates download what the startup check found once; installing still waits for the player.
      const trg::update::UpdateSnapshot& update = updater_->snapshot();
      if (!InstallBusy() && auto_update_ && !auto_download_started_ && update.state == trg::update::UpdateState::kAvailable &&
          update.install_supported) {
        auto_download_started_ = true;
        updater_->StartDownload();
      }
    }
  }

  void PollOnline() {
    const std::vector<std::string> notices = online_page_.Tick(settings_);
    if (!notices.empty()) {
      launcher_->SetStatus(notices.back(), 5.0);
    }
  }

  bool InstallBusy() const {
    if (cleanup_.valid()) return true;
#ifdef _WIN32
    if (copy_.running()) return true;
#endif
    return install_.running();
  }

  void HandleUpdateAction(trg::update::UpdateUiAction action) {
    switch (action) {
      case trg::update::UpdateUiAction::kDownload:
        updater_->StartDownload();
        break;
      case trg::update::UpdateUiAction::kRetry:
        if (updater_->RetryNeedsInstall()) {
          RestartToUpdate([this] { return updater_->Retry(); });
        } else {
          updater_->Retry();
        }
        break;
      case trg::update::UpdateUiAction::kRestart:
        RestartToUpdate([this] { return updater_->BeginInstall(); });
        break;
      case trg::update::UpdateUiAction::kNone:
        break;
    }
  }

  template <typename Begin>
  void RestartToUpdate(Begin begin) {
    if (InstallBusy()) {
      launcher_->SetStatus("Wait for the current install to finish.", 5.0);
      return;
    }
    if (!launcher_->Save()) {
      return;
    }
    SavePlacement(placement_.Flush());
    if (begin()) {
      skip_finish_save_ = true;
      Finish(cb_.quit);
    }
  }

  void* WindowHandle() const { return cb_.window_handle ? cb_.window_handle() : nullptr; }

  bool WindowFullscreen() const { return cb_.window_fullscreen && cb_.window_fullscreen(); }

  void StartInSavedState() {
    RestorePlacement();
    if (fullscreen_pref_.wanted()) {
      RequestFullscreen(true);
    }
  }

  void ToggleLauncherFullscreen() {
    const bool fullscreen = !WindowFullscreen();
    RequestFullscreen(fullscreen);
    fullscreen_pref_.UserSet(fullscreen);
    if (!settings_.SaveNow(LauncherFullscreenValues(fullscreen))) {
      REXLOG_WARN("Could not save the launcher fullscreen state");
    }
  }

  void RequestFullscreen(bool fullscreen) {
    fullscreen_gate_.Request(fullscreen);
    if (cb_.set_window_fullscreen) {
      cb_.set_window_fullscreen(fullscreen);
    }
  }

  // The game gets the window out of the launcher's temporary fullscreen.
  bool LeavingFullscreen() {
    if (!WindowFullscreen() || leave_gave_up_) {
      return false;
    }
    if (!leave_requested_) {
      leave_requested_ = true;
      leave_started_ = ImGui::GetTime();
      RequestFullscreen(false);
    }
    leave_gave_up_ = ImGui::GetTime() - leave_started_ >= FullscreenGate::kTimeoutSeconds;
    return !leave_gave_up_;
  }

  void RestorePlacement() {
    if (const auto placed = TakePreShowResult()) {
      startup_ = placed->startup;
      placement_ = PlacementTracker(placed->applied);
      return;
    }
    void* window = WindowHandle();
    const auto state = QueryWindowState(window);
    if (!state || WindowFullscreen()) {
      return;
    }
    const WindowPlacement saved = SavedLauncherPlacement();
    const bool restorable = PlacementIsVisible(saved, WorkAreas());
    startup_ = WindowPlacement{state->rect, state->maximized};
    placement_ = PlacementTracker(restorable ? std::optional<WindowPlacement>(saved) : std::nullopt);
    if (restorable) {
      ApplyWindowPlacement(window, saved);
    }
  }

  void TrackPlacement() {
    const double now = ImGui::GetTime();
    const FullscreenGate::Step step = fullscreen_gate_.Update(WindowFullscreen(), now);
    if (restore_when_windowed_) {
      if (!WindowFullscreen() && !fullscreen_gate_.Pending()) {
        restore_when_windowed_ = false;
        StartInSavedState();
      }
      return;
    }
    if (!startup_) {
      return;
    }
    if (step.restore) {
      if (const auto current = placement_.Current()) {
        ApplyWindowPlacement(WindowHandle(), *current);
      }
    }
    if (!step.observe) {
      return;
    }
    if (const auto state = QueryWindowState(WindowHandle())) {
      placement_.Observe(*state, WindowFullscreen(), now);
      SavePlacement(placement_.TakeSettled(now));
    }
  }

  void SavePlacement(const std::optional<WindowPlacement>& placement) {
    if (placement && !settings_.SaveNow(PlacementValues(*placement))) {
      REXLOG_WARN("Could not save the launcher window placement");
    }
  }

  // The game keeps the window it was created with, not the launcher's saved placement.
  void RestoreStartupWindow() {
    if (startup_ && !WindowFullscreen()) {
      ApplyWindowPlacement(WindowHandle(), *startup_);
    }
  }

  trg::LauncherConfig MakeConfig() {
    trg::LauncherConfig c;
    c.settings = &settings_;
    // PLAY saves in RequestPlay, so a failed save keeps the launcher open.
    c.save_on_play = false;
    c.theme = LauncherTheme();
    c.marquee = true;
    c.account_status = [this] { return online_page_.AccountStatus(); };
    c.note.clear();
    c.hints = "LB/RB  Sections     Up/Down  Focus     A  Select     Esc  Back";
    c.fonts = g_fonts;
    c.fonts.size = trg::layout::kTextBody;
    c.branding.title = "HD REMIX ENHANCED";
    c.branding.subtitle = "BTr-RJ";
    c.pages = {
        MakePage(LauncherPage::kPlay, [this](trg::Ui& ui) { PagePlay(ui); }),
        MakePage(LauncherPage::kOnline, [this](trg::Ui& ui) { PageOnline(ui); }),
        MakePage(LauncherPage::kGraphics, [this](trg::Ui& ui) {
          MarqueeCard(ui, "##graphics", [&] { PageDisplay(ui); PageGraphics(ui); });
        }),
        MakePage(LauncherPage::kControls, [](trg::Ui& ui) {
          MarqueeCard(ui, "##controls", [&] { PageControls(ui); });
        }),
        MakePage(LauncherPage::kAudioVoice, [this](trg::Ui& ui) { PageAudioVoice(ui); }),
        MakePage(LauncherPage::kEnhanced, [this](trg::Ui& ui) { PageEnhanced(ui); }),
        MakePage(LauncherPage::kInstallation, [this](trg::Ui& ui) { PageInstallation(ui); }),
        MakePage(LauncherPage::kUpdates, [this](trg::Ui& ui) { PageUpdates(ui); }),
        MakePage(LauncherPage::kAbout, [this](trg::Ui& ui) { PageAbout(ui); }),
    };
    c.pages[size_t(LauncherPage::kUpdates)].needs_attention = [this] {
      using trg::update::UpdateState;
      if (!updater_) return false;
      const auto state = updater_->snapshot().state;
      return state == UpdateState::kAvailable || state == UpdateState::kDownloading ||
             state == UpdateState::kVerifying || state == UpdateState::kReadyToRestart ||
             state == UpdateState::kFailed;
    };
    c.can_play = [this] {
      if (InstallBusy()) {
        return trg::PlayCheck{false, "Wait for the install to finish.", int(LauncherPage::kInstallation)};
      }
      if (!playable_) {
        return trg::PlayCheck{false, "The game files are not ready: see Installation.", int(LauncherPage::kInstallation)};
      }
      return trg::PlayCheck{};
    };
    return c;
  }

  static trg::Page MakePage(LauncherPage page, std::function<void(trg::Ui&)> draw) {
    const LauncherPageInfo& info = PageInfo(page);
    trg::Page result{info.name, "", std::move(draw), nullptr};
    result.tab = info.tab;
    return result;
  }

  void PageLink(LauncherPage page) {
    launcher_->GoToPage(int(page));
  }

  void PageOnline(trg::Ui& ui) {
    const auto settings = [&] {
      MarqueeCard(ui, "##online_settings", [&] { online_page_.Draw(ui); });
    };
    const auto social = [&] {
      MarqueeCard(ui, "##online_social", [&] {
        MarqueeLabel(ui, "Friends and invites");
        online_page_.DrawSocial(ui);
      });
    };
    if (ImGui::GetContentRegionAvail().x >= 860 * ui.scale() &&
        ImGui::BeginTable("##online", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX)) {
      ImGui::TableSetupColumn("##connection", ImGuiTableColumnFlags_WidthStretch, 1.7f);
      ImGui::TableSetupColumn("##social", ImGuiTableColumnFlags_WidthStretch, 1.0f);
      ImGui::TableNextColumn();
      settings();
      ImGui::TableNextColumn();
      social();
      ImGui::EndTable();
    } else {
      settings();
      social();
    }
  }

  void PagePlay(trg::Ui& ui) {
    const ImVec2 viewport = ImGui::GetMainViewport()->Size;
    const bool wide = viewport.x > viewport.y * 1.5f;
    const float s = ui.scale();
    const float hero_height = std::clamp(viewport.y * (wide ? 0.55f : 0.37f), 210 * s, 455 * s);
    if (wide) {
      const float top = std::max(0.0f, (ImGui::GetContentRegionAvail().y - hero_height) * 0.34f);
      ImGui::Dummy(ImVec2(0, top));
    }
    const auto hero = [&] {
      MarqueeCard(ui, "##hero", [&] {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 min = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const ImVec2 max(min.x + size.x, min.y + size.y);
        draw->PushClipRect(min, max, false);
        const int background = draw->VtxBuffer.Size;
        draw->AddRectFilled(min, max, IM_COL32_WHITE, 9 * s);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, background, draw->VtxBuffer.Size, min, max,
                                                       IM_COL32(83, 36, 23, 255), IM_COL32(34, 15, 17, 255));
        if (header_art_) {
          const float visible = std::min(1.0f, (size.x / size.y) * (float(header_art_->height) / float(header_art_->width)));
          draw->AddImageRounded(ImTextureRef(reinterpret_cast<ImTextureID>(header_art_.get())), min, max,
                                ImVec2((1 - visible) * 0.5f, 0), ImVec2((1 + visible) * 0.5f, 1),
                                IM_COL32(255, 230, 220, 105), 8 * s);
        }
        draw->AddRect(min, max, trg::Col(ui.theme().border_panel), 9 * s);
        draw->PopClipRect();
        ImGui::SetCursorPos(ImVec2(27 * s, std::max(15 * s, hero_height - 177 * s)));
        ImGui::PushFont(ui.fonts().bold, 15);
        ImGui::TextUnformatted("SUPER STREET FIGHTER II TURBO");
        ImGui::PopFont();
        ImGui::SetCursorPosX(27 * s);
        ImGui::PushFont(ui.fonts().display ? ui.fonts().display : ui.fonts().bold, 59);
        ImGui::TextColored(ui.theme().accent, "%s", "HD REMIX");
        ImGui::PopFont();
        ImGui::SetCursorPosX(27 * s);
        ImGui::PushFont(ui.fonts().bold, 21);
        ImGui::BeginDisabled(!playable_ || install_.running());
        if (ui.AccentButton("PLAY", ImVec2(125 * s, 48 * s))) launcher_->RequestPlay();
        ImGui::EndDisabled();
        ImGui::PopFont();
        ImGui::SetCursorPosX(27 * s);
        ui.Paragraph(play_card_.title.c_str());
      }, hero_height);
    };
    const auto card = [&](const char* title, const char* detail, const char* button, LauncherPage target) {
      MarqueeCard(ui, title, [&] {
        MarqueeLabel(ui, title);
        ImGui::PushFont(ui.fonts().regular, 18);
        ui.Paragraph(detail);
        if (ImGui::Button(Tr(button))) PageLink(target);
        ImGui::PopFont();
      }, wide ? (hero_height - 2 * ImGui::GetStyle().ItemSpacing.y) / 3 : 0.0f);
    };
    const auto account = [&] {
      card("Epic account", online_page_.AccountStatus(), "Online", LauncherPage::kOnline);
    };
    const auto installation = [&] {
      const auto* detail = install_.running() ? Tr("Installing game files") :
                          (play_card_.detail.empty() ? play_card_.title.c_str() : play_card_.detail.c_str());
      card("Installation", detail, playable_ ? "Open installation" : "Set up game", LauncherPage::kInstallation);
    };
    const auto updates = [&] {
      const auto& update = updater_->snapshot();
      const std::string text = (update.channel.empty() ? UpdateChannelLabel() : update.channel) +
                               std::string(" \xC2\xB7 ") + UpdateStatusText(update);
      card("Updates", text.c_str(), "Update settings", LauncherPage::kUpdates);
    };
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(8 * s, 0));
    if (wide && ImGui::BeginTable("##home", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX)) {
      ImGui::TableSetupColumn("##hero", ImGuiTableColumnFlags_WidthStretch, 1.5f);
      ImGui::TableSetupColumn("##status", ImGuiTableColumnFlags_WidthStretch, 1.0f);
      ImGui::TableNextColumn();
      hero();
      ImGui::TableNextColumn();
      account();
      installation();
      updates();
      ImGui::EndTable();
    } else {
      hero();
      if (ImGui::GetContentRegionAvail().x >= 720 * s &&
          ImGui::BeginTable("##status", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
        ImGui::TableNextColumn();
        account();
        ImGui::TableNextColumn();
        installation();
        ImGui::TableNextColumn();
        updates();
        ImGui::EndTable();
      } else {
        account();
        installation();
        updates();
      }
    }
    ImGui::PopStyleVar();
  }

#ifdef _WIN32
  bool show_storage_ = false, migrate_ = false, to_portable_ = true, permission_ = false;
  std::filesystem::path target_;
  std::string storage_error_;
  storage::Usage usage_, measured_;
  trg::Task copy_, scan_;

  void RefreshStorage() {
    if (scan_.state() != trg::Task::State::kIdle) return;
    scan_.Start("Storage", [this,root=paths_.game_dir.parent_path()](trg::Task&) {
      measured_ = storage::Measure(root);
      return std::string{};
    });
  }

  void PollCopy() {
    if (scan_.Finish() == trg::Task::State::kDone) usage_ = measured_;
    if (copy_.state() == trg::Task::State::kIdle || copy_.running()) return;
    if (copy_.Finish(&storage_error_) != trg::Task::State::kDone) return;
    const auto folder = to_portable_ ? target_ : target_/"Launcher";
    if (trg::update::LaunchApplication(folder/"HDRemixEnhanced.exe",{},folder,storage_error_)) {
      skip_finish_save_ = true;
      Finish(cb_.quit);
    }
  }

  void StoragePage(trg::Ui& ui) {
    using namespace std::filesystem;
    const path root = paths_.game_dir.parent_path();
    const auto kit = rex::filesystem::GetExecutableFolder();
    const bool portable = root.filename()==L"Data" && trg::update::IsRegularFile(root.parent_path()/"portable.flag");
    const bool managed = ManagedByRecompLauncher();
    auto amount=[](uintmax_t bytes) { char b[48]; std::snprintf(b,sizeof b,"%.1f MiB",double(bytes)/1048576.);return std::string(b); };
    auto modes=[&] {
      MarqueeCard(ui,"##locations",[&] {
        MarqueeLabel(ui, managed ? "RecompLauncher SDK" : portable ? "Portable installation" : "Standard installation");
        ImGui::TextWrapped("%s",Utf8(root).c_str());
        if (ImGui::Button(Tr("Open installation folder"))) trg::OpenInFileManager(Utf8(root));
        ImGui::SameLine();
        if (ImGui::Button(Tr("Open logs folder"))) OpenLogsFolder();
        ui.Help("Requires MSVC x64, Windows SDK 26100, LLVM 20, CMake and Ninja.");
        if (managed) { ui.Paragraph("RecompLauncher installs the updates of this copy."); return; }
        if (!cb_.prepare_runtime) { ui.Help("Open HDRemixEnhanced.exe from the ZIP to change installation mode."); return; }
        if (ui.TaskProgress(copy_)) return;
        ImGui::BeginDisabled(updater_->Busy() || InstallBusy() ||
                             updater_->snapshot().state==trg::update::UpdateState::kReadyToRestart);
        if (ImGui::Button(Tr("Choose portable folder"))) {
          auto parent = storage::Pick(static_cast<HWND>(WindowHandle()));
          if (!parent.empty()) {
            to_portable_=true;
            target_=parent/"HDRemixEnhanced";
            permission_=storage::Writable(parent);
            storage_error_.clear();
          }
        }
        if (portable) {
          ImGui::SameLine();
          if (ImGui::Button(Tr("Standard installation"))) {
            to_portable_=false;
            target_=storage::Standard();
            permission_=!target_.empty();
            storage_error_.clear();
          }
        }
        if (!target_.empty()) {
          ImGui::TextWrapped("%s",Utf8(target_).c_str());
          std::error_code ec;
          const auto room=space(target_.parent_path(),ec);
          if (!ec) ui.Info("Available space",amount(room.available).c_str());
          const bool occupied=exists(target_,ec);
          if (occupied) ui.Help("Destination already exists. No files were replaced.");
          else if (!permission_) ui.Help("This folder is not writable.");
          if (!occupied && permission_) {
            const bool can_copy=cb_.runtime_ready && cb_.runtime_ready();
            if (can_copy) ImGui::Checkbox(Tr("Copy installed game, saves and settings"),&migrate_);
            ui.Help("The original installation stays in place.");
            if (ui.AccentButton(migrate_ && can_copy ? "Copy and restart" : "Create and restart") && launcher_->Save()) {
              SavePlacement(placement_.Flush());
              storage_error_.clear();
              copy_.Start("Verifying files", [kit,root,to=target_,mode=to_portable_,copy=migrate_&&can_copy](trg::Task& task) {
                return storage::Create(kit,root,to,mode,copy,[&task](uintmax_t done,uintmax_t total) {
                  task.Progress(done,total);
                  return !task.cancelled();
                });
              });
            }
          }
        }
        ImGui::EndDisabled();
        if (!storage_error_.empty()) ui.Help(storage_error_.c_str());
      });
    };
    auto usage=[&] {
      MarqueeCard(ui,"##space",[&] {
        MarqueeLabel(ui,"Storage");
        if (scan_.running()) { ui.Help("Measuring files..."); return; }
        if (!usage_.writable) ui.Help("This folder is not writable.");
        ui.Info("Available space",amount(usage_.available).c_str());
        ui.Info("Game and runtime",amount(usage_.game).c_str());
        ui.Info("Build tools",amount(usage_.tools).c_str());
        ui.Info("Reusable caches",amount(usage_.cache).c_str());
        ui.Info("Temporary update files",amount(usage_.temporary).c_str());
        ui.Info("Installation and session logs",amount(usage_.logs).c_str());
        ui.Info("Recoverable",amount(usage_.recoverable).c_str());
        ui.Help("Only installation logs over 30 days old are removed. Reusable caches stay.");
        ImGui::BeginDisabled(!usage_.recoverable || managed || InstallBusy() || updater_->Busy());
        if (ImGui::Button(Tr("Clean old logs"))) { storage::Logs(root,true); RefreshStorage(); }
        ImGui::EndDisabled();
      });
    };
    if (ImGui::GetContentRegionAvail().x>=730*ui.scale() && ImGui::BeginTable("##storage",2,ImGuiTableFlags_SizingStretchSame)) {
      ImGui::TableNextColumn(); modes(); ImGui::TableNextColumn(); usage(); ImGui::EndTable();
    } else { modes(); usage(); }
  }
#endif


  std::future<maintenance::Usage> cleanup_;
  maintenance::Usage space_{};
  maintenance::Action action_{};
  bool full_clean_=false, confirm_clean_=false, view_cleanup_=false;
  const char* clean_message_=nullptr;

  void MeasureBuild(maintenance::Action action) {
    if (cleanup_.valid()) return;
    action_=action;
    cleanup_=std::async(std::launch::async,[root=paths_.game_dir.parent_path(),action] {
      try { return maintenance::Inspect(root,action); }
      catch (...) { maintenance::Usage failed; failed.incomplete=true; return failed; }
    });
  }
  void PollMaintenance() {
    if (!cleanup_.valid() || cleanup_.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
    auto report=cleanup_.get();
    if (action_==maintenance::Action::Scan) space_=report;
    else {
      clean_message_=report.incomplete ? "Some files are in use. Close the game and try again." : "Cleanup complete.";
      MeasureBuild(maintenance::Action::Scan);
    }
  }
  void BuildFiles(trg::Ui& ui) {
    using maintenance::Action;
    MarqueeCard(ui,"##build_files",[&] {
      MarqueeLabel(ui,"Build files");
      if (cleanup_.valid()) { ui.Help("Working..."); return; }
      auto amount=[](uintmax_t n) { char b[48]; std::snprintf(b,sizeof b,"%.1f MiB",double(n)/1048576.);return std::string(b); };
      ui.Info("Installation data",amount(space_.total).c_str());
      ui.Info("Generated code",amount(space_.generated).c_str());
      ui.Info("Intermediate files",amount(space_.objects).c_str());
      ui.Info("Build tools",amount(space_.tools).c_str());
      if (clean_message_) ui.Help(clean_message_);
      if (space_.incomplete) ui.Help("Some files are in use. Close the game and try again.");
      if (ImGui::Button(Tr("Refresh storage"))) { clean_message_=nullptr; MeasureBuild(Action::Scan); }
      if (ManagedByRecompLauncher()) { ui.Help("RecompLauncher installs the updates of this copy."); return; }
      ImGui::BeginDisabled(!playable_ || InstallBusy() || updater_->Busy() ||
          updater_->snapshot().state==trg::update::UpdateState::kReadyToRestart);
      if (!confirm_clean_) ImGui::Checkbox(Tr("Include build tools"), &full_clean_);
      ui.Help(full_clean_ ? "Repair or updates may download the tools again." :
                            "The next build will regenerate these files. Your game and saves stay installed.");
      ui.Info("Recoverable",amount(space_.Reclaimable(full_clean_)).c_str());
      if (space_.shared_objects || space_.shared_tools) ui.Help("Shared files are excluded from the estimate.");
      if (confirm_clean_) {
        if (ImGui::Button(Tr("Confirm cleanup"))) {
          confirm_clean_=false;
          MeasureBuild(full_clean_ ? Action::All : Action::Objects);
        }
        ImGui::SameLine();
        if (ImGui::Button(Tr("Cancel"))) confirm_clean_=false;
      } else if ((space_.generated || space_.objects || (full_clean_ && space_.tools)) &&
                 ImGui::Button(Tr("Clean build files"))) confirm_clean_=true;
      ImGui::EndDisabled();
    });
  }

  void PageInstallation(trg::Ui& ui) {
#ifdef _WIN32
    ImGui::BeginDisabled(copy_.running() || install_.running());
    if (ImGui::Button(Tr(show_storage_ ? "Back to installation" : "Installation mode and storage"))) {
      show_storage_=!show_storage_;
      if (show_storage_) RefreshStorage();
    }
    ImGui::EndDisabled();
    if (show_storage_) { StoragePage(ui); return; }
#endif
    if (cb_.prepare_runtime) {
      if (ImGui::Button(Tr(view_cleanup_ ? "Back to installation" : "Build files"))) {
        view_cleanup_=!view_cleanup_;
        confirm_clean_=false;
        if (view_cleanup_) { MeasureBuild(maintenance::Action::Scan); clean_message_=nullptr; }
      }
      if (view_cleanup_) { BuildFiles(ui); return; }
    }
    const auto status = [&] {
      MarqueeCard(ui, "##install_status", [&] { DrawInstallationStatus(ui); });
      MarqueeCard(ui, "##repair_description", [&] {
        MarqueeLabel(ui, "Repair");
        ui.Paragraph("Checks the installed game files and reuses verified files.");
        if (cb_.prepare_runtime && ImGui::Button(Tr("Open logs folder"))) OpenLogsFolder();
      });
    };
    if (ImGui::GetContentRegionAvail().x >= 730 * ui.scale() &&
        ImGui::BeginTable("##installation", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX)) {
      ImGui::TableSetupColumn("##files", ImGuiTableColumnFlags_WidthStretch, 1.5f);
      ImGui::TableSetupColumn("##status", ImGuiTableColumnFlags_WidthStretch, 1.0f);
      ImGui::TableNextColumn();
      DrawInstallationControls(ui);
      ImGui::TableNextColumn();
      status();
      ImGui::EndTable();
    } else {
      status();
      DrawInstallationControls(ui);
    }
  }

  void DrawInstallationStatus(trg::Ui& ui) {
    MarqueeLabel(ui, "Installation status");
    if (install_.running()) {
      const auto detail = install_.detail();
      ui.StatusCard(trg::Status::kBusy, "Installing game files", detail.empty() ? nullptr : detail.c_str());
      const auto elapsed = static_cast<unsigned>(std::max(0.0, ImGui::GetTime() - install_started_));
      char formatted[32];
      std::snprintf(formatted, sizeof formatted, "%u:%02u", elapsed / 60, elapsed % 60);
      ui.Info("Elapsed time", formatted);
    } else {
      const trg::Status status = playable_ ? trg::Status::kReady : trg::Status::kAttention;
      ui.StatusCard(status, play_card_.title.c_str(), play_card_.detail.empty() ? nullptr : play_card_.detail.c_str());
    }
    if (!install_failure_.empty()) {
      DrawFailure(ui, install_failure_, install_failure_text_);
    } else if (!install_.running() && !playable_) {
      ui.Help(game_files_problem_.c_str());
    }
    if constexpr (kTitleUpdateRequired) {
      ui.Paragraph("Title Update #1 is required to play offline and online.");
    }
  }

  void DrawInstallationControls(trg::Ui& ui) {
    if (paths_.game_dir.empty()) {
      ui.Help("No game folder was given: start the game with --game_data_root.");
    } else if (!ui.TaskProgress(install_)) {
      if constexpr (kTitleUpdateRequired) {
        ImGui::BeginDisabled(file_picker_.pending());
        DrawInstallSource(ui, InstallKind::kGame, "Original Game Package", "Required for a new installation.",
                          install_sources_.game);
        DrawInstallSource(ui, InstallKind::kTitleUpdate, "Title Update",
                          "Supply your own copy of Title Update #1 (0.0.2.3) if it is missing or damaged.",
                          install_sources_.title_update);
        MarqueeCard(ui, "##install_actions", [&] {
          const bool has_source = !install_sources_.game.empty() || !install_sources_.title_update.empty();
          ImGui::BeginDisabled(!has_source && !(cb_.prepare_runtime && SelectGuest(game_check_)));
          const char* install_label = cb_.prepare_runtime && !SelectGuest(game_check_) ? "Install" : "Install or repair";
          if (ui.AccentButton(install_label, ImVec2(0, 0))) StartInstall(install_sources_);
          ImGui::EndDisabled();
          const float validation_width = ImGui::CalcTextSize(Tr("Validate installation")).x +
                                         ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetStyle().ItemSpacing.x;
          if (ImGui::GetContentRegionAvail().x - ImGui::GetItemRectSize().x >= validation_width) ImGui::SameLine();
          if (!cb_.prepare_runtime && ImGui::Button(Tr("Validate installation"))) StartInstall({});
        });
        ImGui::EndDisabled();
      } else {
        ui.Row("Game package");
        const GameButtons buttons = DescribeGameButtons(game_check_);
        ImGui::BeginDisabled(file_picker_.pending());
        const bool game_clicked = buttons.game_installed ? ImGui::Button(Tr(buttons.game_label).c_str(), ImVec2(-FLT_MIN, 0))
                                                         : ui.AccentButton(buttons.game_label.c_str());
        bool update_clicked = false;
        if (buttons.update_available) {
          update_clicked = buttons.update_installed ? ImGui::Button(Tr(buttons.update_label).c_str(), ImVec2(-FLT_MIN, 0))
                                                    : ui.AccentButton(buttons.update_label.c_str());
        }
        ImGui::EndDisabled();
        if (game_clicked) {
          BrowsePackage(InstallKind::kGame);
        } else if (update_clicked) {
          if (buttons.update_installed) {
            RemoveTitleUpdateClicked();
          } else {
            BrowsePackage(InstallKind::kTitleUpdate);
          }
        }
      }
    }
    ui.EndRows();
  }

  void DrawInstallSource(trg::Ui& ui, InstallKind kind, const char* label, const char* help,
                         std::filesystem::path& selected) {
    MarqueeCard(ui, label, [&] {
      MarqueeLabel(ui, label);
      ui.Paragraph(help);
      if (ImGui::Button(Tr(selected.empty() ? "Choose file" : "Change file"))) BrowsePackage(kind);
      if (!selected.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(Tr("Clear selection"))) selected.clear();
      }
      const std::string file = selected.empty() ? std::string(Tr("No file selected")) :
                                                  trg::update::Utf8Path(selected.filename());
      ui.Paragraph(file.c_str());
    });
  }

  static void DrawFailure(trg::Ui& ui, const std::string& title, const std::string& text) {
    ui.Spacer(4);
    ImGui::PushStyleColor(ImGuiCol_Text, ui.theme().warn_dot);
    ImGui::TextUnformatted(Tr(title).c_str());
    ImGui::PopStyleColor();
    ui.Help(text.c_str());
    ui.Spacer(4);
  }

  void BrowsePackage(InstallKind kind) {
    PollInstall();
    if (install_.running() || file_picker_.pending()) {
      return;
    }
    const char* title = kind == InstallKind::kGame
                             ? "Select the Super Street Fighter II Turbo HD Remix Xbox Live Arcade package"
                             : "Select the Super Street Fighter II Turbo HD Remix Title Update #1 package";
    picking_ = kind;
    file_picker_.Open(Tr(title));
    PollFilePicker();
  }

  // Runs every frame: on Linux the dialog answers on a later one.
  void PollFilePicker() {
    const std::optional<FilePick> pick = file_picker_.Take();
    if (pick && fighter_picker_) {
      fighter_picker_ = false;
      if (pick->status == FilePick::Status::kSelected && !starting_) {
        const bool ok = character::ImportCharacterArchive(paths_.user_dir, PathFromUtf8(pick->path));
        fighter_report_.reset();
        launcher_->SetStatus(Tr(ok ? "Ready" : "Invalid file"), 5);
      }
      return;
    }
    if (pick && track_picker_) {
      track_picker_=false;
      if (pick->status==FilePick::Status::kSelected && !starting_) ReplaceTrack(PathFromUtf8(pick->path));
      return;
    }
    if (pick && music_picker_) {
      music_picker_=false;
      if (pick->status==FilePick::Status::kSelected && !starting_) {
        pending_zip_=PathFromUtf8(pick->path);
        ImportMusic();
      }
      return;
    }
    if (!pick || starting_ || install_.running()) {
      return;
    }
    if (pick->status == FilePick::Status::kUnavailable) {
      launcher_->SetStatus("Could not open the file picker. Install xdg-desktop-portal, zenity, or kdialog.", 8.0);
    } else if (pick->status == FilePick::Status::kSelected) {
      GameInstallSources sources;
      auto& field = picking_ == InstallKind::kGame ? sources.game : sources.title_update;
      field = PathFromUtf8(pick->path);
      if constexpr (kTitleUpdateRequired) {
        auto& selected = picking_ == InstallKind::kGame ? install_sources_.game : install_sources_.title_update;
        selected = std::move(field);
        install_failure_.clear();
        install_failure_text_.clear();
      } else {
        StartInstall(sources, picking_);
      }
    }
  }

  void StartInstall(GameInstallSources sources, std::optional<InstallKind> legacy = std::nullopt) {
    if (cb_.prepare_runtime && updater_->Busy()) {
      launcher_->SetStatus("Wait for the current install to finish.", 5.0);
      return;
    }
    install_failure_.clear();
    install_failure_text_.clear();
    achievements_.reset();
    install_started_ = ImGui::GetTime();
    if (cb_.prepare_runtime) {
      install_.Start("Reading package...", [prepare = cb_.prepare_runtime, sources = std::move(sources)](trg::Task& task) {
        return prepare(sources, task);
      });
      return;
    }
    outcome_ = std::make_shared<InstallOutcome>();
    install_.Start(
        "Reading package...",
        [outcome = outcome_, sources = std::move(sources), game_dir = paths_.game_dir, legacy](trg::Task& task) {
          InstallHooks hooks;
          hooks.phase = [&task](const char* text) {
            task.SetLabel(text);
            task.Progress(0, 0);
          };
          hooks.progress = [&task](uint64_t done, uint64_t total) {
            task.Progress(static_cast<long long>(done), static_cast<long long>(total));
            return !task.cancelled();
          };
          if (legacy) {
            const auto& source = *legacy == InstallKind::kGame ? sources.game : sources.title_update;
            outcome->result = InstallFromPackage(source, game_dir, *legacy, hooks);
          } else {
            outcome->result = InstallGameFiles(game_dir, sources, hooks);
          }
          outcome->files = CheckGameFiles(game_dir);
          return outcome->result.ok() ? std::string() : std::string(DescribeInstall(outcome->result.status).title);
        });
  }

  void RemoveTitleUpdateClicked() {
    const RemoveResult result = RemoveTitleUpdate(paths_.game_dir);
    install_failure_.clear();
    install_failure_text_.clear();
    achievements_.reset();
    SetGameFiles(result.files);
    const InstallMessage message = DescribeRemoved(result);
    REXLOG_INFO("{}", message.title);
    launcher_->SetStatus(message.title + ". " + message.text, 6.0);
  }

  void SetGameFiles(const GameCheck& check) {
    game_check_ = check;
    ConfigureOnline(paths_.user_dir, check.guest);
    online_page_.SetUserData(paths_.user_dir);
    game_files_ = check.state;
    playable_ = SelectGuest(check).has_value() && (!cb_.runtime_ready || cb_.runtime_ready());
    game_files_problem_ = DescribeGameFilesProblem(check);
    play_card_ = DescribePlayCard(check);
    if (cb_.runtime_ready && SelectGuest(check) && !playable_) {
      play_card_ = {Tr("Install or repair"), Tr("Checks the installed game files and reuses verified files.")};
    }
  }

  // Runs every frame so a finished install is picked up whichever page is open.
  void PollInstall() {
    std::string error;
    const auto state = install_.Finish(&error);
    if (state == trg::Task::State::kIdle) {
      return;
    }
    if (state == trg::Task::State::kDone) {
      fighter_report_.reset();
      FighterReport();
    }
    if (cb_.prepare_runtime) {
      SetGameFiles(CheckAndLogGameFiles(paths_.game_dir));
      if (state == trg::Task::State::kDone && playable_) {
        install_sources_ = {};
        if (cb_.runtime_update_config) {
          updater_ = std::make_unique<trg::update::UpdateController>(cb_.runtime_update_config());
          auto_download_started_ = false;
          if (auto_update_) updater_->StartCheck();
        }
        launcher_->SetStatus("Press Play to start the game.", 6.0);
      } else if (state != trg::Task::State::kCancelled && !error.empty()) {
        install_failure_ = "Installation failed";
        install_failure_text_ = std::move(error);
      }
      return;
    }
    const std::shared_ptr<InstallOutcome> outcome = std::move(outcome_);
    if (!outcome) {
      return;
    }
    const InstallResult& result = outcome->result;
    InstallMessage message = DescribeInstall(result);
    if (result.ok()) {
      message = result.files == 0 ? InstallMessage{Tr("Game files verified"), Tr("Press Play to start the game.")}
                                  : DescribeInstalled(result, outcome->files.state);
    }
    if (result.ok() || result.status == InstallStatus::kCancelled) {
      if (result.ok()) {
        SetGameFiles(outcome->files);
        install_sources_ = {};
        REXLOG_INFO("{} installed: {} files, {} bytes", result.title_update ? "Title Update" : "Game files",
                    result.files, result.bytes);
        REXLOG_INFO("{}", GameFilesLogText(outcome->files));
      } else {
        REXLOG_INFO("Game install cancelled");
      }
      launcher_->SetStatus(message.title + ". " + message.text, 6.0);
      return;
    }
    if (result.status == InstallStatus::kGamePackageRequired || result.status == InstallStatus::kTitleUpdateRequired) {
      GameCheck invalid = outcome->files;
      invalid.state = result.title_update ? GameFiles::kUpdateUnsupported : GameFiles::kUnsupported;
      SetGameFiles(invalid);
    }
    REXLOG_WARN("Game install failed: {} ({})", message.title, result.detail);
    install_failure_ = message.title;
    install_failure_text_ = message.text;
    launcher_->SetStatus(Tr("Install failed: ") + install_failure_, 8.0);
  }

  void PageDisplay(trg::Ui& ui) {
    ui.Toggle("Display mode",
              "How the game starts. Borderless Fullscreen fills the monitor. F11 switches while playing.", "fullscreen",
              false, "Windowed", "Borderless Fullscreen");
    ui.Row("Window size", "The game window's size in Windowed mode.");
    WindowSizeCombo();
    ui.Row("Monitor", "The display the game opens on.");
    MonitorCombo();
    if (ui.Combo("Aspect Ratio",
                 "Sets the game's target rendering format and the Window size choices.",
                 "ssf2t_aspect_ratio", "16:9", AspectRatioOptions())) {
      SelectWindowSizeForAspect();
    }
    ui.Row("VSync", "On prevents tearing. Off allows it, for the lowest latency and G-Sync/FreeSync.");
    {
      const bool tearing = settings_.GetBool(kTearingSetting, true);
      if (int i = ui.Segmented("vsync", {"Off", "On"}, tearing ? 0 : 1); i >= 0) {
        settings_.SetBool(kTearingSetting, i == 0);
      }
    }
    ui.Row(kPresentationLabel, kPresentationHelp);
    {
      const bool letterbox = settings_.GetBool(kLetterboxSetting, true);
      if (int i = ui.Segmented("presentation", {"Letterbox", "Stretch"}, LetterboxSegment(letterbox)); i >= 0) {
        settings_.SetBool(kLetterboxSetting, LetterboxFromSegment(i));
      }
    }
    ui.Row(kFightAreaLabel, kFightAreaHelp);
    {
      const bool fill = FightAreaFills(settings_.Get(kFightAreaSetting, kDefaultFightArea));
      if (int i = ui.Segmented("fight_area", {"Original", "Fill 16:9"}, FightAreaSegment(fill)); i >= 0) {
        settings_.Set(kFightAreaSetting, FightAreaValue(i));
      }
    }
  }

  const MonitorInfo* SelectedMonitor() const {
    const int index = settings_.GetInt("monitor", 0);
    if (index >= 1 && index <= int(monitors_.size())) {
      return &monitors_[size_t(index - 1)];
    }
    for (const MonitorInfo& m : monitors_) {
      if (m.primary) {
        return &m;
      }
    }
    return monitors_.empty() ? nullptr : &monitors_.front();
  }

  AspectRatio SelectedAspectRatio() const {
    return ParseAspectRatio(settings_.Get("ssf2t_aspect_ratio", "16:9"));
  }

  static bool WindowSizeFits(int width, int height, const MonitorInfo* monitor) {
    return !monitor || (width * monitor->scale < monitor->width && height * monitor->scale < monitor->height);
  }

  // Moves Window size to the new aspect ratio's default, unless the current size already belongs to it.
  void SelectWindowSizeForAspect() {
    const AspectRatio aspect = SelectedAspectRatio();
    const int width = settings_.GetInt("window_width", 0);
    const int height = settings_.GetInt("window_height", 0);
    for (const WindowSize& size : kWindowSizes) {
      if (size.aspect == aspect && size.width == width && size.height == height) {
        return;
      }
    }
    const AspectRatioInfo& info = InfoFor(aspect);
    const MonitorInfo* monitor = SelectedMonitor();
    const WindowSize* chosen = nullptr;
    for (const WindowSize& size : kWindowSizes) {
      if (size.aspect != aspect || !WindowSizeFits(size.width, size.height, monitor)) {
        continue;
      }
      if (size.width == info.default_width && size.height == info.default_height) {
        chosen = &size;
        break;
      }
      if (!chosen || size.width > chosen->width) {
        chosen = &size;
      }
    }
    if (chosen) {
      settings_.SetInt("window_width", chosen->width);
      settings_.SetInt("window_height", chosen->height);
    }
  }

  // window_width/height are logical pixels; display scaling enlarges them.
  void WindowSizeCombo() {
    const int width = settings_.GetInt("window_width", 0);
    const int height = settings_.GetInt("window_height", 0);
    const AspectRatio aspect = SelectedAspectRatio();
    const MonitorInfo* monitor = SelectedMonitor();
    const float scale = monitor ? monitor->scale : 1.0f;
    auto label = [scale](int w, int h) {
      if (w <= 0 || h <= 0) {
        return std::string(Tr("Default"));
      }
      std::string text = Size(w, h);
      if (scale != 1.0f) {
        text += Tr("   (") + Size(int(std::lround(w * scale)), int(std::lround(h * scale))) + Tr(" on screen)");
      }
      return text;
    };
    if (ImGui::BeginCombo("##window_size", label(width, height).c_str())) {
      for (const WindowSize& size : kWindowSizes) {
        if (size.aspect != aspect) {
          continue;
        }
        const bool current = size.width == width && size.height == height;
        if (!current && !WindowSizeFits(size.width, size.height, monitor)) {
          continue;
        }
        if (ImGui::Selectable(label(size.width, size.height).c_str(), current) && !current) {
          settings_.SetInt("window_width", size.width);
          settings_.SetInt("window_height", size.height);
        }
      }
      ImGui::EndCombo();
    }
  }

  void MonitorCombo() {
    const int current = settings_.GetInt("monitor", 0);
    auto label = [this](int index) {
      if (index <= 0) {
        return std::string(Tr("Default"));
      }
      if (index > int(monitors_.size())) {
        return Tr("Display ") + std::to_string(index) + Tr(" (not connected)");
      }
      const MonitorInfo& m = monitors_[size_t(index - 1)];
      return Tr("Display ") + std::to_string(index) + (m.primary ? Tr(" (primary)") : "") + "   " + Size(m.width, m.height);
    };
    if (ImGui::BeginCombo("##monitor", label(current).c_str())) {
      for (int i = 1; i <= int(monitors_.size()); ++i) {
        if (ImGui::Selectable(label(i).c_str(), i == current) && i != current) {
          settings_.SetInt("monitor", i);
        }
      }
      ImGui::EndCombo();
    }
  }

  void PageGraphics(trg::Ui& ui) {
    if (const std::optional<int> adapter =
            ResolveGraphicsAdapter(settings_.Get("ssf2t_graphics_adapter"), graphics_adapters_)) {
      const std::string value = std::to_string(*adapter);
      settings_.Set("ssf2t_graphics_adapter", value);
      std::vector<trg::Option> adapters;
      for (const auto& [option_value, label] : GraphicsAdapterOptions(graphics_adapters_)) {
        adapters.push_back({option_value, label});
      }
      ui.Combo("Graphics card", "Selects which GPU renders the game and restarts the game window.",
               "ssf2t_graphics_adapter", value.c_str(), adapters);
    }
    ui.Combo("Render resolution",
             "Draws the game at a multiple of its own picture, then scales it to the window. Higher is sharper and "
             "costs more GPU time. Window size is separate.",
             "resolution_scale", "1", RenderResolutionOptions(SelectedAspectRatio()));
    ui.Combo("Internal render resolution",
             "Renders the game internally at a lower resolution, then scales it to the selected render resolution. "
             "Lower values improve GPU performance but reduce image sharpness.",
             "ssf2t_internal_render_scale", "100",
             {{"100", "100% Native"}, {"75", "75% Performance"}, {"50", "50% Low-end"}});
    ui.Choice("Anti-aliasing", "Smooths jagged edges after the frame is drawn. Extreme is softer but cleaner.",
              "swap_post_effect", "none", {{"none", "Off"}, {"fxaa", "FXAA"}, {"fxaa_extreme", "FXAA Extreme"}});
    ui.Toggle("Multisampling",
              "Any parts of the scene the game draws with multisampling cannot be turned off. 2\xC3\x97 MSAA is "
              "fastest; try 4\xC3\x97 only if the 2\xC3\x97 parts show graphics problems.",
              "ssf2t_msaa_compatibility", false, "2\xC3\x97 MSAA", "4\xC3\x97 MSAA (Compatibility)");
    ui.Choice("Texture filtering", "Anisotropic filtering keeps textures sharp at oblique angles. Game leaves it to the game.",
              "anisotropic_override", "3",
              {{"-1", "Game"},
               {"0", "Off"},
               {"2", "2\xC3\x97"},
               {"3", "4\xC3\x97"},
               {"4", "8\xC3\x97"},
               {"5", "16\xC3\x97"}},
              6);
  }

  // The launcher's language: its own choice, else the game language (what earlier versions showed), else English.
  std::string LauncherLanguage() const {
    const std::string chosen = settings_.Get(kLauncherLanguageSetting, "");
    return chosen.empty() ? settings_.Get(kLanguageSetting, kDefaultLanguage) : chosen;
  }

  static void PageLanguage(trg::Ui& ui) {
    // Language: Launcher Language applies at once (the next frame draws in it); Game Language when the game starts.
    std::vector<trg::Option> languages;
    for (const GameLanguage& language : kGameLanguages) {
      languages.push_back({language.key, language.label});
    }
    ui.Heading("Language");
    const std::string game = ui.settings().Get(kLanguageSetting, kDefaultLanguage);
    ui.Combo(kLauncherLanguageLabel, kLauncherLanguageHelp, kLauncherLanguageSetting, game.c_str(), languages);
    std::erase_if(languages, [](const trg::Option& language) { return language.value == "pt-BR"; });
    ui.Combo(kLanguageLabel, kLanguageHelp, kLanguageSetting, kDefaultLanguage, languages);
  }

  void PageGameplay(trg::Ui& ui) {
    ui.Heading("Game");
    ui.Toggle("Skip intro", "Start directly at the title screen", "ssf2t_skip_intro", false, "Off", "On");
    ui.Toggle("Frame rate in title", "Shows the game's frame rate in the window title: Super Street Fighter II Turbo HD Remix | FPS: 60.00",
              "ssf2t_show_fps", true, "Off", "On");
    ui.Toggle("Render resolution in title", "Shows the game's render resolution in the window title",
              "ssf2t_show_render_resolution", false, "Off", "On");
    ui.Toggle("Frame counter", "Shows the game's frame rate in the corner. F2 switches it while playing.",
              "ssf2t_show_frame_counter", false, "Hidden", "Shown");
    ui.Toggle(character::kEnableAkumaLabel, character::kEnableAkumaHelp, character::kEnableAkumaSetting,
              character::kDefaultEnableAkuma, "Off", "On");
    const auto& fighters = FighterReport();
    ui.Toggle("Enable Evil Ryu", fighters.evil_ryu ? "Ready" : "Unavailable",
              character::kEnableEvilRyuSetting, false, "Off", fighters.evil_ryu ? "On" : "When available");
    ui.Toggle("Enable Violent Ken", fighters.violent_ken ? "Ready" : "Unavailable",
              character::kEnableViolentKenSetting, false, "Off", fighters.violent_ken ? "On" : "When available");
    if (!fighters.evil_ryu || !fighters.violent_ken)
      ui.Help("Character repair failed. Reinstall the official package. See About > Diagnostics.");
    ui.Toggle("Classic Arcade player color", "Use the classic color for your fighter in Classic Arcade.",
              "ssf2t_classic_arcade_colour", false, "Off", "On");
    ui.Choice("CPU opponent colors", "Changes the CPU's colors in offline matches.",
              "ssf2t_cpu_palette", "remix", {{"remix", "HD Remix Default"},
              {"classic", "Classic SFII Colors"}, {"random", "Random Colors"}});
    if (ui.settings().GetBool(kOnlineEnabledSetting, kDefaultOnlineEnabled)) {
      ui.Info(kInfiniteTimeLabel, kInfiniteTimeOnlineNotice);
    } else {
      ui.Toggle(kInfiniteTimeLabel, kInfiniteTimeHelp, kInfiniteTimeSetting, kDefaultInfiniteTime, "Off", "On");
    }
    if (DeveloperControlsEnabled()) {
      ui.Toggle(kNetplayDeterminismLabel, kNetplayDeterminismHelp, kNetplayDeterminismSetting,
                kDefaultNetplayDeterminism, "Off", "On");
      ui.Choice(kNetplayRoleLabel, kNetplayRoleHelp, kNetplayRoleSetting, kDefaultNetplayRole,
                {{kNetplayRoleOff, "Off"}, {kNetplayRoleHost, "Host"}, {kNetplayRoleJoin, "Join"}});
      if (ui.settings().Get(kNetplayRoleSetting, kDefaultNetplayRole) == kNetplayRoleJoin) {
        ui.InputText(kNetplayPeerAddressLabel, kNetplayPeerAddressHelp, kNetplayPeerAddressSetting,
                     kDefaultNetplayPeerAddress);
      }
    }
    if (ui.Section(kPlayerNamesTitle, true)) {
      ui.Help(kPlayerNamesHelp);
      for (const PlayerNameSetting& player : kPlayerNames) {
        PlayerNameRow(ui, player);
      }
    }
  }

  std::optional<character::CharacterPackageReport> fighter_report_;
  std::filesystem::path fighter_folder_;
  bool fighter_picker_ = false;
  const character::CharacterPackageReport& FighterReport() {
    if (!fighter_report_) {
      fighter_folder_ = character::ResolveCharacterPackages(paths_.user_dir,
          character::CharacterPackageFolder(rex::filesystem::GetExecutableFolder()), paths_.game_dir);
      fighter_report_ = character::InspectCharacterPackages(fighter_folder_);
    }
    return *fighter_report_;
  }

  void ShowFighterFiles(trg::Ui& ui) {
    using namespace character;
    const auto& report = FighterReport();
    ui.Info("Evil Ryu",Tr(report.evil_ryu ? "Ready" : "Unavailable"));
    ui.Info("Violent Ken",Tr(report.violent_ken ? "Ready" : "Unavailable"));
    ui.EndRows();
    if (!report.evil_ryu || !report.violent_ken) {
      for (size_t i=0;i<kCharacterPackages.size();++i) {
        auto& package=kCharacterPackages[i];
        if (package.need==PackageNeed::kRequired && report.statuses[i]!=PackageStatus::kValid)
          ImGui::TextWrapped("%s - %s",package.file.data(),
                             Tr(report.statuses[i]==PackageStatus::kMissing ? "Missing" : "Invalid file"));
      }
    }
    ImGui::TextWrapped("%s",Utf8(fighter_folder_).c_str());
    if (ImGui::Button(Tr("Open character folder"))) {
      std::error_code ec;
      std::filesystem::create_directories(fighter_folder_,ec);
      if (!ec) trg::OpenInFileManager(Utf8(fighter_folder_));
    }
    if (ImGui::Button(Tr("Check character files"))) fighter_report_.reset();
    if (ImGui::Button(Tr("Use a local v0.4.0 ZIP")) && !file_picker_.pending() && !install_.running()) {
      fighter_picker_ = true;
      file_picker_.Open(Tr("Use a local v0.4.0 ZIP"));
    }
    ui.Help("Online play requires compatible files on both sides.");
  }

  void PageEnhanced(trg::Ui& ui) {
    MarqueeCard(ui, "##language", [&] { PageLanguage(ui); });
    MarqueeCard(ui, "##enhanced_game", [&] {
      PageGameplay(ui);
      ui.LauncherVisibilityRow("ssf2t_launcher");
      if (!settings_.GetBool("ssf2t_launcher", true)) ui.Help("Open Marquee once with --ssf2t_show_launcher=true.");
    });
    MarqueeCard(ui, "##achievements", [&] {
      if (ui.Section("Achievements")) PageAchievements(ui);
    });
  }

  music::Preview preview_;
  bool track_picker_=false, confirm_pack_=false, editor_open_=false, new_pack_=false;
  int track_slot_=67, edit_index_=-1, loop_begin_=0, loop_end_=0;
  float track_gain_=1;
  char edit_name_[257]{};
  std::string editing_;
  std::future<std::string> music_task_;
  bool editor_frame_=false;

  template<class F> void EditMusic(F op) {
    preview_.stop();
    if (music_task_.valid()) return;
    music_task_=std::async(std::launch::async,[op=std::move(op)]() mutable -> std::string {
      try { return op(); } catch (...) { return {}; }
    });
  }
  void ReplaceTrack(const std::filesystem::path& file) {
    auto root=paths_.user_dir/"custom_music";
    EditMusic([root,id=editing_,slot=track_slot_,file]{
      music::Track t{file};
      music::require(music::playable(t));
      music::editor::change(music::editor::load(root,id),slot,t);
      return "Track saved.";
    });
  }
  void MusicEditor(const std::filesystem::path& root,const music::Pack* active) {
    using namespace music;
    editor_frame_=true;
    if (preview_.failed.exchange(false)) launcher_->SetStatus(Tr("Invalid file"),5);
    if (music_task_.valid()) {
      if (music_task_.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
        ImGui::TextUnformatted(Tr("Working..."));
      } else {
        auto result=music_task_.get();
        launcher_->SetStatus(Tr(result.empty()?"Invalid soundtrack pack":result.c_str()),6);
        music_loaded_=false;
        editing_.clear(); edit_index_=-1;
      }
      return;
    }
    if (ImGui::Button(Tr("Create pack"))) {
      new_pack_=true; edit_name_[0]=0; editor_open_=true;
      preview_.stop();
    }
    if (active) {
      ImGui::SameLine();
      if (ImGui::Button(Tr(editor_open_ && !new_pack_ ? "Close editor" : "Edit pack"))) {
        editor_open_=new_pack_ || !editor_open_;
        new_pack_=false; editing_.clear(); preview_.stop();
      }
    }
    if (!editor_open_) return;
    ImGui::Separator();
    if (new_pack_) {
      ImGui::InputText(Tr("Pack name"),edit_name_,sizeof edit_name_);
      if (ImGui::Button(Tr("Create and select"))) {
        EditMusic([root,name=std::string(edit_name_),gain=selected_.gain]{
          auto id=editor::create(root,name);
          require(save(root,{true,id,gain}));
          return "Pack saved.";
        });
        new_pack_=false;
      }
      ImGui::SameLine();
      if (ImGui::Button(Tr("Cancel"))) { new_pack_=false; editor_open_=false; editing_.clear(); }
      return;
    }
    if (!active) return;
    if (editing_!=active->id) {
      editing_=active->id; confirm_pack_=false; edit_index_=-1;
      std::snprintf(edit_name_,sizeof edit_name_,"%s",active->name.c_str());
    }
    const bool columns=ImGui::GetContentRegionAvail().x>=ImGui::GetFontSize()*70 &&
        ImGui::BeginTable("##track_layout",2,ImGuiTableFlags_SizingStretchProp|ImGuiTableFlags_BordersInnerV);
    if (columns) {
      ImGui::TableSetupColumn("##library",ImGuiTableColumnFlags_WidthStretch,0.42f);
      ImGui::TableSetupColumn("##track",ImGuiTableColumnFlags_WidthStretch,0.58f);
      ImGui::TableNextColumn();
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##name",Tr("Pack name"),edit_name_,sizeof edit_name_);
    if (ImGui::Button(Tr("Rename pack"))) {
      EditMusic([p=*active,name=std::string(edit_name_)]{editor::renamePack(p,name);return "Pack saved.";});
    }
    if (!active->tracks.empty() && ImGui::Button(Tr("Export ZIP"))) {
      EditMusic([root,p=*active]{
        const auto dir=root/"exports";
        fs::create_directories(dir);require(safe(dir));
        editor::exportZip(p,dir/(p.id+"-"+editor::stamp()+".zip"));
        return "ZIP saved in custom_music/exports.";
      });
    }
    if (ImGui::Button(Tr("Open exports folder"))) {
      std::error_code ec;
      std::filesystem::create_directories(root/"exports",ec);
      if (!ec) trg::OpenInFileManager(Utf8(root/"exports"));
    }
    if (columns) ImGui::TableNextColumn(); else ImGui::Separator();
    auto label=[&](int n) {
      auto name=editor::key(n);
      if (auto hint=editor::hint(n)) name+="  "+std::string(Tr(hint));
      return name+"  -  "+Tr(active->tracks.contains(n)?"Custom":"Original");
    };
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##events",label(track_slot_).c_str())) {
      for (int i=0;i<int(slots);++i) {
        if (ImGui::Selectable(label(i).c_str(),i==track_slot_)) {track_slot_=i;preview_.stop();}
        if (i==track_slot_) ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
    if (ImGui::Button(Tr("Replace track"))) {
      preview_.stop();track_picker_=true;file_picker_.Open(Tr("Replace track"));
    }
    if (columns) ImGui::SameLine();
    ImGui::TextDisabled("OGG Vorbis / MP3 / WAV");
    const auto it=active->tracks.find(track_slot_);
    if (it!=active->tracks.end()) {
      auto t=it->second;
      ImGui::TextWrapped("%s",t.file.filename().string().c_str());
      if (edit_index_!=track_slot_) {
        track_gain_=t.volume;loop_begin_=int(t.begin);loop_end_=int(t.end); edit_index_=track_slot_;
      }
      if (columns) ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*0.52f);
      ImGui::SliderFloat(Tr("Track volume"),&track_gain_,0,1,"%.2f");
      ImGui::InputInt(Tr("Loop start (ms)"),&loop_begin_,100,1000);
      ImGui::InputInt(Tr("Loop end (ms)"),&loop_end_,100,1000);
      if (columns) ImGui::PopItemWidth();
      ImGui::TextWrapped("%s",Tr("Set both to zero to loop the whole file."));
      t.volume=track_gain_;t.begin=loop_begin_;t.end=loop_end_;
      preview_.gain=track_gain_*selected_.gain;
      bool ok=(!loop_begin_ && !loop_end_) || (loop_begin_>=0 && loop_begin_<loop_end_ && loop_end_<=3600000);
      if (!ok) ImGui::TextUnformatted(Tr("Invalid loop"));
      if (preview_.active) {
        if (ImGui::Button(Tr("Stop preview"))) preview_.stop();
      } else if (ok && ImGui::Button(Tr("Preview"))) preview_.play(t);
      if (columns && ok) ImGui::SameLine();
      if (ok && ImGui::Button(Tr("Save track"))) {
        EditMusic([p=*active,slot=track_slot_,t]{ require(playable(t)); editor::change(p,slot,t);return "Track saved."; });
      }
      if (ImGui::Button(Tr("Restore original track"))) {
        EditMusic([p=*active,slot=track_slot_]{ editor::change(p,slot,{},true);return "Track saved."; });
      }
    }
    if (columns) ImGui::EndTable();
    ImGui::Separator();
    if (ImGui::Button(Tr("Original Soundtrack"))) {
      preview_.stop();
      if (save(root,{false,"",selected_.gain})) { editor_open_=false;music_loaded_=false; }
    }
    if (columns) ImGui::SameLine();
    if (!confirm_pack_) {
      if (ImGui::Button(Tr("Delete pack"))) confirm_pack_=true;
    } else {
      ImGui::TextWrapped("%s  %s",Tr("Delete this pack and its audio?"),active->name.c_str());
      if (ImGui::Button(Tr("Delete pack"))) {
        EditMusic([root,p=*active]{editor::erasePack(root,p);return "Pack removed.";});
        confirm_pack_=false; editor_open_=false;
      }
      ImGui::SameLine();
      if (ImGui::Button(Tr("Cancel"))) confirm_pack_=false;
    }
  }

  bool music_loaded_ = false, music_picker_ = false;
  music::Selection selected_;
  std::vector<music::Pack> packs_;
  std::filesystem::path pending_zip_;
  std::string conflict_;
  std::future<std::pair<music::Result,std::string>> importing_;

  void ImportMusic(std::string replace = {}) {
    auto root=paths_.user_dir/"custom_music";
    conflict_.clear();
    importing_=std::async(std::launch::async,[root,path=pending_zip_,replace] {
      std::string id;
      auto status=music::install(root,path,replace,id);
      return std::make_pair(status,id);
    });
  }

  void PageAudioVoice(trg::Ui& ui) {
    MarqueeCard(ui, "##music", [&] {
      MarqueeLabel(ui,"Custom Soundtrack");
      ImGui::TextWrapped("%s",Tr("Soundtrack changes apply the next time you start the game."));
      const auto root=paths_.user_dir/"custom_music";
      if (importing_.valid() && importing_.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
        auto [result,id]=importing_.get();
        if (result==music::Result::Conflict) conflict_=id;
        if (result==music::Result::Invalid) launcher_->SetStatus(Tr("Invalid soundtrack pack"),6);
        music_loaded_=false;
      }
      if (!music_loaded_) {
        selected_=music::selection(root);
        packs_=music::scan(root,true);
        music_loaded_=true;
      }
      ImGui::BeginDisabled(music_task_.valid() || file_picker_.pending() || importing_.valid());
      bool changed=ImGui::Checkbox(Tr("Custom Music"),&selected_.enabled);
      const music::Pack* active=nullptr;
      for (const auto& p:packs_) if (p.id==selected_.id) active=&p;
      if (ImGui::BeginCombo(Tr("Soundtrack Pack"),active?active->name.c_str():Tr("Original Soundtrack"))) {
        if (ImGui::Selectable(Tr("Original Soundtrack"),!active)) {
          selected_.id.clear(); selected_.enabled=false; changed=true;
        }
        for (const auto& p:packs_) {
          ImGui::PushID(p.id.c_str());
          if (ImGui::Selectable(p.name.c_str(),&p==active)) {
            selected_.id=p.id; selected_.enabled=true; changed=true;
          }
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      if (active) {
        ImGui::TextWrapped("%s  %s    %s    %zu %s   %.1f MiB",active->name.c_str(),active->version.c_str(),
          active->author.c_str(),active->tracks.size(),Tr(active->tracks.size()==1?"track":"tracks"),double(active->bytes)/music::MiB);
        if (!active->description.empty()) ImGui::TextWrapped("%s",active->description.c_str());
      }
      ImGui::SliderFloat(Tr("Music volume"),&selected_.gain,0,1,"%.2f");
      if (changed) { preview_.stop(); editing_.clear(); new_pack_=false; }
      if ((changed || ImGui::IsItemDeactivatedAfterEdit()) && !music::save(root,selected_)) {
        launcher_->SetStatus(Tr("Invalid soundtrack pack"),6);
        music_loaded_=false;
      }
      if (!changed) MusicEditor(root,active);
      ImGui::EndDisabled();
      ImGui::BeginDisabled(music_task_.valid() || importing_.valid() || file_picker_.pending() || install_.running());
      if (!conflict_.empty()) {
        ImGui::TextUnformatted(conflict_.c_str());
        if (ImGui::Button(Tr("Replace soundtrack pack?"))) ImportMusic(conflict_);
        ImGui::SameLine();
        if (ImGui::Button(Tr("Cancel"))) conflict_.clear();
      } else if (ImGui::Button(Tr("Import Soundtrack Pack"))) {
        music_picker_=true;
        file_picker_.Open(Tr("Import Soundtrack Pack"));
      }
      if (ImGui::Button(Tr("Open Soundtrack Packs Folder"))) {
        std::error_code ec;
        std::filesystem::create_directories(root/"packs",ec);
        if (!ec) trg::OpenInFileManager(Utf8(root/"packs"));
      }
      if (ImGui::Button(Tr("Refresh Soundtrack Packs"))) music_loaded_=false;
      ImGui::EndDisabled();
    });
    MarqueeCard(ui, "##voice", [&] {
      MarqueeLabel(ui, "Voice chat");
      ui.Toggle(kVoiceChatLabel, kVoiceChatHelp, kVoiceChatSetting, kDefaultVoiceChat, "Off", "On");
      ui.Heading("Voice settings - F9");
      ui.Paragraph("Choose the microphone and speakers in the voice panel during an online session.");
      ui.Help("Hold F8 to talk.");
    });
    MarqueeCard(ui, "##game_audio", [&] {
      MarqueeLabel(ui, "Game audio");
      ui.Toggle("Mute game audio", "Silence the game without changing voice chat.", "audio_mute", false, "Off", "On");
      ui.EndRows();
      ui.Paragraph("Adjust music and sound effects in the game's options.");
    });
  }

  void PageAchievements(trg::Ui& ui) {
    if (game_files_ != GameFiles::kReady) {
      ui.Paragraph("Install the game to see its achievements.");
      return;
    }
    const uint32_t language = LanguageFor(LauncherLanguage()).xconfig_language;
    if (!achievements_ || achievements_->language() != language) {
      achievements_.reset();
      achievements_ =
          std::make_unique<LauncherAchievements>(paths_.game_dir, paths_.user_dir, language, paths_.immediate_drawer);
    }
    if (!achievements_->ok()) {
      ui.Paragraph("The achievements could not be read from the game files.");
      return;
    }
    DrawAchievementSummary(ui, Summarize(achievements_->entries()));
    std::vector<trg::AchievementCard> cards;
    for (const AchievementEntry& entry : achievements_->entries()) {
      trg::AchievementCard card;
      card.icon = achievements_->Icon(entry.info);
      card.title = entry.info.label;
      card.description = entry.info.description;
      card.locked_description = entry.info.unachieved_description;
      card.points = static_cast<int>(entry.info.gamerscore);
      card.unlocked = entry.unlocked;
      cards.push_back(std::move(card));
    }
    ui.AchievementGrid(cards, 1);
  }

  static void DrawAchievementSummary(trg::Ui& ui, const AchievementSummary& summary) {
    ImGui::PushFont(ui.fonts().semibold, trg::layout::kTextLabel);
    ImGui::Text(Tr("%d / %d unlocked"), summary.unlocked, summary.total);
    ImGui::SameLine();
    ImGui::TextColored(kAccent, "%dG / %dG", summary.earned_gamerscore, summary.total_gamerscore);
    ImGui::PopFont();
    const float fraction = summary.total > 0 ? float(summary.unlocked) / float(summary.total) : 0.0f;
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kAccent);
    ImGui::ProgressBar(fraction, ImVec2(-FLT_MIN, 6.0f * ui.scale()), "");
    ImGui::PopStyleColor();
    ui.Spacer(8);
  }

  static void PageControls(trg::Ui& ui) {
    ui.Info("Save States", "Offline Arcade: F4 opens slots. Back + Start opens slots with a controller.");
    ui.Choice("Save States", "Open the save-state slots.", "ssf2t_save_states_key", "F4",
              {{"F1", "F1"}, {"F2", "F2"}, {"F4", "F4"}, {"F5", "F5"}, {"F12", "F12"}});
    ui.Choice("Quick Save", "Saves to the Quick Save slot.", "ssf2t_quick_save_key", "F5",
              {{"F1", "F1"}, {"F2", "F2"}, {"F4", "F4"}, {"F5", "F5"}, {"F12", "F12"}});
    ui.Choice("Quick Load", "Loads the Quick Save slot. Disabled online.", "ssf2t_quick_load_key", "F12",
              {{"F1", "F1"}, {"F2", "F2"}, {"F4", "F4"}, {"F5", "F5"}, {"F12", "F12"}});
    const auto slots_key = ui.settings().Get("ssf2t_save_states_key", "F4");
    const auto save_key = ui.settings().Get("ssf2t_quick_save_key", "F5");
    const auto load_key = ui.settings().Get("ssf2t_quick_load_key", "F12");
    if (slots_key == save_key || slots_key == load_key || save_key == load_key)
      ui.Help("Choose different keys for Save States, Quick Save and Quick Load.");
    ui.Info("Controller", "Automatic: Xbox controllers work without setup.");
    ui.Toggle("Keyboard", "Use the keyboard for gameplay controls together with the controller.", "mnk_mode", true,
              "Off", "On");
    if (ui.ConfirmRow("Keyboard defaults", "Puts the keyboard controls back to their standard layout.",
                      "Reset to defaults", "Put every key back to its default?", "Reset")) {
      ResetKeyboardDefaults(ui.settings());
      ui.SetStatus("Keyboard controls reset to defaults.");
    }
    if (ui.Section("Keyboard controls", true)) {
      ui.Help("Click a key, then press the new one. Esc cancels.");
      const bool enabled = ui.settings().GetBool("mnk_mode", true);
      if (!enabled) {
        ImGui::BeginDisabled();
      }
      for (const KeyboardAction& action : kKeyboardActions) {
        KeyboardRow(ui, action);
      }
      if (!enabled) {
        ImGui::EndDisabled();
      }
    }
  }

  static void PlayerNameRow(trg::Ui& ui, const PlayerNameSetting& player) {
    static std::map<std::string, local_player_name::Result> blocked;
    struct Edit {
      std::string previous;
      local_player_name::Result blocked = local_player_name::Result::Ok;
    } edit{ui.settings().Get(player.key)};
    const auto reject_invalid = [](ImGuiInputTextCallbackData* data) {
      auto* state = static_cast<Edit*>(data->UserData);
      const std::string kept = local_player_name::AcceptEdit(state->previous, {data->Buf, size_t(data->BufTextLen)},
                                                             &state->blocked);
      if (state->blocked != local_player_name::Result::Ok) {
        data->DeleteChars(0, data->BufTextLen);
        data->InsertChars(0, kept.c_str());
      }
      return 0;
    };
    ui.Row(player.label, kPlayerNameHint);
    char text[64];
    std::snprintf(text, sizeof text, "%s", edit.previous.c_str());
    ImGui::PushID(player.key);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##text", player.default_name, text, sizeof text, ImGuiInputTextFlags_CallbackEdit,
                                 reject_invalid, &edit)) {
      ui.settings().Set(player.key, text);
      blocked[player.key] = edit.blocked;
    }
    ImGui::PopID();
    local_player_name::Result shown = blocked[player.key];
    if (shown == local_player_name::Result::Ok) {
      shown = local_player_name::Check(ui.settings().Get(player.key)).result;
    }
    if (shown != local_player_name::Result::Ok) {
      ui.Help(local_player_name::Message(shown));
    }
  }

  static void KeyboardRow(trg::Ui& ui, const KeyboardAction& action) {
    const std::string shown = KeyboardBindingLabel(SavedKeyboardBinding(ui.settings(), action));
    const std::optional<ImGuiKey> key = ui.KeyBindRow(action.label, nullptr, shown);
    if (!key) {
      return;
    }
    if (*key == ImGuiKey_Enter || *key == ImGuiKey_KeypadEnter) {
      // The launcher's Play hotkey reads Enter later in this frame.
      ImGui::SetKeyOwner(*key, ImGuiKeyOwner_Any, ImGuiInputFlags_LockThisFrame);
    }
    const ImGuiIO& io = ImGui::GetIO();
    const std::string binding = KeyboardBindingFor(*key, io.KeyShift, io.KeyCtrl, io.KeyAlt);
    if (binding.empty()) {
      ui.SetStatus("That key cannot be used.");
      return;
    }
    ui.settings().Set(action.key, binding);
  }

  void PageAbout(trg::Ui& ui) {
    MarqueeCard(ui, "##about_credits", [&] {
      MarqueeLabel(ui, "HD Remix Enhanced");
      ui.Link("BTr-RJ", kAuthorUrl);
      ui.Paragraph("HD Remix Enhanced runs Super Street Fighter II Turbo HD Remix for Xbox Live Arcade natively on PC, with "
                   "rollback online play. No game code or assets are included: the game runs from your own game files.");
    });
    MarqueeCard(ui, "##about_special_thanks", [&] {
      MarqueeLabel(ui, "Special Thanks");
      SpecialThanks(ui, "SauloB", "SSF2T-HDREMIX-RECOMPILED 0.4.0",
                    "Thank you for the original native recompilation that laid the foundation for this project.",
                    "https://github.com/saulob/ssf2t-hd-remix-recompiled/");
      ImGui::Spacing();
      SpecialThanks(ui, "irregularthanis", "GGPO-NEXT 1.1.0",
                    "Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.",
                    "https://github.com/irregularthanis/ggpo-next/");
    });
    MarqueeCard(ui, "##about_component_credits", [&] {
      PageCredits(ui);
    });
    MarqueeCard(ui, "##about_diagnostics", [&] { DrawDiagnostics(ui); });
  }

  static void SpecialThanks(trg::Ui& ui, const char* name, const char* project, const char* message, const char* url) {
    MarqueeLabel(ui, name);
    ui.Paragraph(message);
    if (ImGui::Button(project)) {
      trg::OpenUrl(url);
    }
  }

  void DrawDiagnostics(trg::Ui& ui) {
    if (!paths_.game_dir.empty()) {
      ui.FolderRow("Game files", "Where the game data is read from.", "Open game folder", Utf8(paths_.game_dir));
    }
    ui.FolderRow("Saves and settings", UserDataFolderHelp(paths_.user_data_outcome), "Open data folder",
                 Utf8(paths_.user_dir));
    if (ui.ButtonRow("Settings file", "Your launcher choices, as plain text. Loaded after ssf2t_hd_remix.toml.",
                     "Show settings file") &&
        launcher_->Save()) {
      std::error_code ec;
      const bool exists = std::filesystem::exists(paths_.settings_file, ec);
      trg::OpenInFileManager(Utf8(exists ? paths_.settings_file : paths_.user_dir));
    }
    ui.ResetAllRow();
    ui.Heading("Diagnostics");
    ui.Choice("File logging", "Applies on next launch.", "ssf2t_logging", "detailed",
              {{"off", "Off"}, {"essential", "Essential"}, {"detailed", "Detailed"}});
    if (ui.ButtonRow("Logs folder", "Open the folder containing session and crash logs", "Open logs folder")) {
      OpenLogsFolder();
    }
    ui.Help("Off writes no project logs. The system may keep its own reports.");
    ui.Help("Essential keeps failures and setup reports. Detailed also keeps session logs.");
    if (ImGui::Button(Tr("Clean old logs"))) {
      TrimSessionLogs(paths_.logs_dir,true);
      launcher_->SetStatus(Tr("Cleanup complete."),4);
    }
    ui.Info("Port version", kPortDisplayVersion.data());
    ui.Info("Libraries", "ReXGlue SDK " REXGLUE_VERSION_STRING "   \xC2\xB7   TRG Launcher " SSF2T_TRG_VERSION);
    const std::string game_info = std::string(Tr("Xbox Live Arcade, title 584108A4, game version ")) +
                                  GuestExecutableVersion(game_check_.guest) +
                                  (game_check_.guest == GuestVersion::kTitleUpdate023 ? Tr(" (Title Update #1)") : "");
    ui.Info("Game", game_info.c_str());
    if (ui.Section("Characters", false)) ShowFighterFiles(ui);
  }

  void PageUpdates(trg::Ui& ui) {
    const trg::update::UpdateSnapshot& update = updater_->snapshot();
    const auto status = [&] {
      MarqueeCard(ui, "##update_status", [&] {
        MarqueeLabel(ui, "Version status");
        ui.Info("Installed version", (update.current_version == SSF2T_PORT_VERSION ? kPortDisplayVersion.data() : update.current_version.c_str()));
        if (!update.latest_version.empty()) ui.Info("Available version", update.latest_version.c_str());
        ui.Info("Update channel", update.channel.empty() ? UpdateChannelLabel() : update.channel.c_str());
        ui.Info("Update status", UpdateStatusText(update).c_str());
        DrawUpdateControls(ui, update);
      });
      MarqueeCard(ui, "##update_preferences", [&] {
        const bool owned_by_manager = ManagedByRecompLauncher();
        if (owned_by_manager) {
          ui.Paragraph("RecompLauncher installs the updates of this copy.");
        } else {
          ui.Toggle("Automatic updates",
                    "Checks for a new version when the launcher opens and downloads it. It is installed only when you "
                    "restart to update, never during a match.",
                    "ssf2t_auto_update", true, "Off", "On");
        }
      });
    };
    const auto details = [&] {
      if (!update.release_notes.empty()) {
        MarqueeCard(ui, "##release_notes", [&] {
          MarqueeLabel(ui, "Release notes");
          // The release body is external text. Present it as-is and link to the full entry.
          const std::string summary = update.release_notes.substr(0, 1800);
          ui.Paragraph(summary.c_str());
          if (!update.release_url.empty()) ui.Link(Tr("View release"), update.release_url);
        });
      }
      MarqueeCard(ui, "##update_repair", [&] { DrawPortRepair(ui); });
    };
    if (ImGui::GetContentRegionAvail().x >= 730 * ui.scale() &&
        ImGui::BeginTable("##updates", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX)) {
      ImGui::TableSetupColumn("##version", ImGuiTableColumnFlags_WidthStretch, 1.5f);
      ImGui::TableSetupColumn("##repair", ImGuiTableColumnFlags_WidthStretch, 1.0f);
      ImGui::TableNextColumn();
      status();
      ImGui::TableNextColumn();
      details();
      ImGui::EndTable();
    } else {
      status();
      details();
    }
  }

  void DrawUpdateControls(trg::Ui& ui, const trg::update::UpdateSnapshot& update) {
    using trg::update::UpdateState;
    using trg::update::UpdateUiAction;
    ui.EndRows();
    if (update.progress >= 0) ImGui::ProgressBar(std::clamp(update.progress, 0.0f, 1.0f), ImVec2(-FLT_MIN, 0));
    if (!update.error.empty()) ui.Paragraph(update.error.c_str());
    if (update.changes_online) {
      ui.Help("This version changes online play: you meet online only players on the same version.");
    }
    if (!updater_->Configured()) return;
    if (InstallBusy()) return;
    if (update.state == UpdateState::kReadyToRestart) {
      if (ui.AccentButton("RESTART TO UPDATE", ImVec2(0, 0))) HandleUpdateAction(UpdateUiAction::kRestart);
    } else if (update.state == UpdateState::kAvailable && update.install_supported) {
      if (ui.AccentButton(update.repair ? "Repair" : "Download update", ImVec2(0, 0))) {
        HandleUpdateAction(UpdateUiAction::kDownload);
      }
    } else if (updater_->Busy()) {
      if (ImGui::Button(Tr("Cancel"))) updater_->Cancel();
    } else if (update.retry_available || update.retry_check) {
      if (ui.AccentButton("Retry", ImVec2(0, 0))) HandleUpdateAction(UpdateUiAction::kRetry);
    } else if (ui.AccentButton("Check for updates", ImVec2(0, 0))) {
      updater_->StartCheck(true);
    }
    if (update.state == UpdateState::kAvailable && !update.install_supported && !update.release_url.empty()) {
      if (!update.install_unsupported_reason.empty()) ui.Help(update.install_unsupported_reason.c_str());
      ui.Link(Tr("View release"), update.release_url);
    }
  }

  void DrawPortRepair(trg::Ui& ui) {
    MarqueeLabel(ui, "Repair and recovery");
    if (ui.ButtonRow("Check installation", "Compares the port's files with the list its package installed.",
                     "Check files")) {
      integrity_ = trg::update::CheckInstallIntegrity(PortFolder());
      integrity_checked_ = true;
    }
    if (integrity_checked_) {
      ui.Info("Installation", IntegrityText(integrity_).c_str());
    }
    if (updater_ && updater_->Configured() && updater_->snapshot().install_supported) {
      ImGui::BeginDisabled(InstallBusy() || updater_->Busy() ||
                           updater_->snapshot().state == trg::update::UpdateState::kReadyToRestart);
      if (ui.ButtonRow("Repair installation", "Downloads this version again and replaces the port's files. Saves, "
                       "settings, the Epic sign-in and the game files are kept.", "Repair")) {
        updater_->StartRepair();
      }
      ImGui::EndDisabled();
    }
  }

  // The credits every release carries (CREDITS.md has the same list, with the licenses).
  static void PageCredits(trg::Ui& ui) {
    MarqueeLabel(ui, "Credits");
    ui.Info("Rollback netcode", "GGPO-Next 1.1.0 by irregularthanis");
    ui.EndRows();
    ui.Link("github.com/irregularthanis/ggpo-next", "https://github.com/irregularthanis/ggpo-next");
    ui.Info("Original GGPO", "Tony Cannon, GroundStorm Studios");
    ui.Info("Recompiler and runtime", "ReXGlue SDK");
    ui.Info("Launcher interface", "TRG Launcher by TekRantGaming");
    ui.Info("Online services", "Epic Online Services");
    ui.Info("Install manifest", "RecompLauncher SDK");
    ui.Info("Release and online patterns", "RedBaron_Recomp by BTr-RJ");
    ui.Info("Game", "Super Street Fighter II Turbo HD Remix \xC2\xA9 Capcom");
    ui.Info("Original code (GPL-2.0)", "Saulob");
    ui.Paragraph(
        "An unofficial fan project, not affiliated with or endorsed by Capcom or Epic Games. Street Fighter is a "
        "trademark of Capcom; Epic Online Services is a trademark of Epic Games, Inc. The licenses of the included "
        "libraries are in the licenses folder.");
    ui.Link("github.com/BTr-RJ/HDRemixEnhanced", kRepositoryUrl);
  }

  static const char* UpdateChannelLabel() { return SSF2T_UPDATE_CHANNEL; }

  std::string UpdateStatusText(const trg::update::UpdateSnapshot& update) const {
    using trg::update::UpdateState;
    if (ManagedByRecompLauncher()) return Tr("RecompLauncher installs the updates of this copy.");
    if (!updater_->Configured()) return Tr("Updates are not set up in this build.");
    switch (update.state) {
      case UpdateState::kChecking: return Tr("Checking for updates");
      case UpdateState::kNoUpdate: return Tr("You have the latest version.");
      case UpdateState::kAvailable: return Tr(update.repair ? "Repair available" : "Update available");
      case UpdateState::kDownloading: return Tr("Downloading update");
      case UpdateState::kVerifying: return update.building_locally ? Tr("Compiling update locally") : Tr("Verifying update");
      case UpdateState::kReadyToRestart: return Tr("Update ready");
      case UpdateState::kFailed: return Tr("Update failed");
      default: return auto_update_ ? Tr("Not checked yet.") : Tr("Automatic updates are off.");
    }
  }

  static std::string IntegrityText(const trg::update::IntegrityReport& report) {
    if (!report.has_manifest) return Tr("This copy has no file list to check (a development build or an AppImage).");
    if (!report.error.empty()) return Tr("The file list could not be read.");
    if (report.intact()) return std::to_string(report.checked) + Tr(" files checked: all intact.");
    std::string text = std::to_string(report.missing.size() + report.damaged.size()) + Tr(" of ") +
                       std::to_string(report.checked) + Tr(" files missing or damaged: ");
    std::vector<std::string> names = report.missing;
    names.insert(names.end(), report.damaged.begin(), report.damaged.end());
    for (size_t i = 0; i < names.size() && i < 4; ++i) text += (i ? ", " : "") + names[i];
    if (names.size() > 4) text += ", ...";
    return text;
  }

  void OpenLogsFolder() {
    std::error_code ec;
    std::filesystem::path folder = paths_.logs_dir;
    std::filesystem::create_directories(folder, ec);
    if (!std::filesystem::is_directory(folder, ec)) {
      REXLOG_WARN("Could not create the logs folder: {}", ec.message());
      folder = folder.parent_path();
    }
    trg::OpenInFileManager(Utf8(folder));
  }

  bool auto_update_ = true;
  bool integrity_checked_ = false;
  trg::update::IntegrityReport integrity_;
  bool auto_download_started_ = false;
  LauncherPaths paths_;
  LauncherCallbacks cb_;
  GameSettings& settings_;
  GameFiles game_files_ = GameFiles::kMissing;
  bool playable_ = false;
  GameCheck game_check_;
  std::string game_files_problem_;
  PlayCardText play_card_;
  std::vector<MonitorInfo> monitors_;
  std::vector<GraphicsAdapter> graphics_adapters_;
  std::unique_ptr<rex::ui::ImmediateTexture> header_art_;
  std::unique_ptr<trg::Launcher> launcher_;
  OnlinePage online_page_;
  ImGuiGamepad gamepad_;
  bool nav_taken_ = false;
  bool starting_ = false;
  double play_started_ = 0.0;
  ImGuiConfigFlags saved_nav_flags_ = 0;
  ImGuiBackendFlags saved_has_gamepad_ = 0;
  bool done_ = false;
  std::optional<WindowPlacement> startup_;
  PlacementTracker placement_;
  FullscreenGate fullscreen_gate_;
  LauncherFullscreenPreference fullscreen_pref_{SavedLauncherFullscreen()};
  bool restore_when_windowed_ = false;
  bool leave_requested_ = false;
  bool leave_gave_up_ = false;
  double leave_started_ = 0.0;
  std::string install_failure_;
  std::string install_failure_text_;
  FilePicker file_picker_;
  InstallKind picking_{};  // what the pending file dialog was opened for
  GameInstallSources install_sources_;
  std::shared_ptr<InstallOutcome> outcome_;
  double install_started_ = 0;
  trg::Task install_;
  std::unique_ptr<LauncherAchievements> achievements_;
  std::unique_ptr<trg::update::UpdateController> updater_;
  bool skip_finish_save_ = false;
};

}  // namespace

void LoadLauncherFonts(ImFontAtlas* atlas, float density) {
  // Latin-1 plus General Punctuation.
  static const ImWchar kRanges[] = {0x0020, 0x00FF, 0x2010, 0x205E, 0};
  density = ValidDpiScale(density);
  g_font_density = density;
  ImFontConfig config;
  config.RasterizerDensity = density;
  auto load = [&](const std::filesystem::path& path) -> ImFont* {
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) {
      return nullptr;
    }
    return atlas->AddFontFromFileTTF(Utf8(path).c_str(), g_fonts.size, &config, kRanges);
  };
  const UiFontFiles fonts = FindUiFonts();
  g_fonts.regular = load(fonts.regular);
  g_fonts.semibold = load(fonts.semibold);
  g_fonts.bold = load(fonts.bold);
  g_fonts.display = load(fonts.display);
}

void UpdateLauncherFonts(rex::ui::ImGuiDrawer* drawer, rex::ui::ImmediateDrawer* immediate_drawer, float density) {
  if (!drawer || !immediate_drawer || !g_fonts.regular) {
    return;
  }
  density = ValidDpiScale(density);
  if (std::abs(density - g_font_density) < 0.001f) {
    return;
  }

  ImGuiIO& io = drawer->GetIO();
  for (ImFont* font : {g_fonts.regular, g_fonts.semibold, g_fonts.bold, g_fonts.display}) {
    if (!font) {
      continue;
    }
    const ImWchar fallback = font->FallbackChar;
    const ImWchar ellipsis = font->EllipsisChar;
    font->ClearOutputData();
    font->FallbackChar = fallback;
    font->EllipsisChar = ellipsis;
    font->CurrentRasterizerDensity = density;
    for (ImFontConfig* source : font->Sources) {
      source->RasterizerDensity = density;
    }
  }
  io.Fonts->TexIsBuilt = false;
  // The drawer holds the uploaded atlas until the immediate drawer is replaced.
  drawer->SetImmediateDrawer(nullptr);
  drawer->SetImmediateDrawer(immediate_drawer);
  g_font_density = density;
}

ImFont* LauncherRegularFont() {
  return g_fonts.regular;
}

ImFont* LauncherSemiboldFont() {
  return g_fonts.semibold;
}

ImVec4 LauncherAccent() {
  return kAccent;
}

namespace {
bool g_skipped_once = false;
}  // namespace

bool ShouldShowLauncher(const std::filesystem::path& game_dir) {
  g_skipped_once = REXCVAR_GET(ssf2t_skip_launcher);
  rex::cvar::ResetToDefault("ssf2t_skip_launcher");
  return LauncherWanted(SelectGuest(CheckAndLogGameFiles(game_dir)).has_value(), g_skipped_once, ShiftHeld(),
                        REXCVAR_GET(ssf2t_launcher));
}

bool ShiftHeldAfterWindowOpened() {
#if defined(_WIN32)
  return false;
#else
  return !g_skipped_once && ShiftHeld();
#endif
}

namespace {

std::pair<int, int> LauncherWindowSize() {
  const MonitorInfo primary = MonitorForSetting(1);
  if (primary.width == 0) {
    return kLauncherWindowSize;
  }
  const DpiWindowSize size = FitWindowToWorkArea(kLauncherWindowSize.first, kLauncherWindowSize.second,
                                                 primary.work_width, primary.work_height, primary.scale,
                                                 kLauncherMaxShare);
  return {size.width, size.height};
}

}  // namespace

void PrepareLauncherWindow() {
  const auto [width, height] = LauncherWindowSize();
  rex::cvar::SetFlagByName("fullscreen", "false");
  rex::cvar::SetFlagByName("window_width", std::to_string(width));
  rex::cvar::SetFlagByName("window_height", std::to_string(height));
  // Monitor 0 lets SDL centre the window on the primary display, whatever the display order.
  rex::cvar::SetFlagByName("monitor", "0");
  const WindowPlacement saved = SavedLauncherPlacement();
  InstallPreShowPlacement(PlanPreShow(saved, WorkAreas()), saved);
}

void ShowLauncher(rex::ui::ImGuiDrawer* drawer, LauncherPaths paths, GameSettings& settings,
                  LauncherCallbacks callbacks) {
  new LauncherDialog(drawer, std::move(paths), settings, std::move(callbacks));
}

}  // namespace ssf2t
