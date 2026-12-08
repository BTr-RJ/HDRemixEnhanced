#pragma once

#include <array>
#include <string_view>

namespace ssf2t {

enum class LauncherPage { kPlay, kOnline, kGraphics, kControls, kAudioVoice, kEnhanced, kInstallation, kUpdates, kAbout };

struct LauncherPageInfo {
  LauncherPage page;
  const char* name;
  const char* tab;
  const char* icon_file;
  float icon_scale;  // share of the icon box the artwork's longer side takes
};

inline constexpr std::array<LauncherPageInfo, 9> kLauncherPages = {{
    {LauncherPage::kPlay, "Play", "PLAY", "play.svg", 0.84f},
    {LauncherPage::kOnline, "Online", "ONLINE", "online.svg", 0.90f},
    {LauncherPage::kGraphics, "Graphics", "GRAPHICS", "graphics.svg", 0.84f},
    {LauncherPage::kControls, "Controls", "CONTROLS", "controls.svg", 0.94f},
    {LauncherPage::kAudioVoice, "Audio & Voice", "AUDIO & VOICE", "display.svg", 0.90f},
    {LauncherPage::kEnhanced, "Enhanced", "ENHANCED", "gameplay.svg", 0.92f},
    {LauncherPage::kInstallation, "Installation", "INSTALLATION", "installation.svg", 0.90f},
    {LauncherPage::kUpdates, "Updates", "UPDATES", "trophies.svg", 0.86f},
    {LauncherPage::kAbout, "About", "ABOUT", "about.svg", 0.88f},
}};

constexpr const LauncherPageInfo& PageInfo(LauncherPage page) {
  for (const LauncherPageInfo& info : kLauncherPages) {
    if (info.page == page) return info;
  }
  return kLauncherPages.front();
}

}  // namespace ssf2t
