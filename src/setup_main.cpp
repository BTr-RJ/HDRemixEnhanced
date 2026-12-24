// ssf2t-setup: installs the player's own game package and Title Update #1 without the launcher window, for
// RecompLauncher's setup step (recomplauncher.json "prepare") and for scripts. Game files use <install>/game. Verified character data uses <install>/user.
//
//   ssf2t-setup [--game <package>] [--title-update <package>] [--install <folder>]
//
// Output follows the RecompLauncher setup protocol: "progress <0-1> <text>" lines, "wrong-input <id> <reason>" when a
// picked file is not the right package, the reason last on any other failure, exit 0 only when the game is ready.
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

#include "game_files.h"
#include "character/character_packages.h"

#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

using namespace ssf2t;

std::filesystem::path ProgramFolder() {
#if defined(_WIN32)
  wchar_t buffer[32768];
  const DWORD length = GetModuleFileNameW(nullptr, buffer, DWORD(std::size(buffer)));
  return std::filesystem::path(std::wstring(buffer, length)).parent_path();
#else
  std::error_code ec;
  return std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
#endif
}

void Progress(double fraction, const std::string& text) {
  std::printf("progress %.3f %s\n", fraction, text.c_str());
  std::fflush(stdout);
}

bool WrongInputStatus(InstallStatus status) {
  switch (status) {
    case InstallStatus::kNotPackage:
    case InstallStatus::kWrongTitle:
    case InstallStatus::kUnsupportedPackage:
    case InstallStatus::kDamagedPackage:
    case InstallStatus::kWrongVersion:
    case InstallStatus::kIncomplete:
    case InstallStatus::kNotGamePackage:
    case InstallStatus::kWrongTitleUpdate:
    case InstallStatus::kSelectedTitleUpdate:
    case InstallStatus::kSelectedGamePackage:
    case InstallStatus::kGamePackageRequired:
    case InstallStatus::kTitleUpdateRequired:
      return true;
    default:
      return false;
  }
}

int Install(const std::filesystem::path& game_dir, const GameInstallSources& sources) {
  InstallHooks hooks;
  const char* label = "Verifying installation...";
  double from = 0.0;
  double to = 0.0;
  int last = -1;
  hooks.phase = [&](const char* phase) {
    label = phase;
    if (std::string_view(phase) == "Extracting the Title Update...") {
      from = 0.02;
      to = 0.10;
    } else if (std::string_view(phase) == "Extracting game files...") {
      from = 0.10;
      to = 0.90;
    } else if (std::string_view(phase) == "Finishing...") {
      from = to = 0.99;
    } else {
      from = to;
    }
    last = -1;
    Progress(from, label);
  };
  hooks.progress = [&](uint64_t done, uint64_t total) {
    const int percent = total ? int(done * 100 / total) : 0;
    if (percent != last) {
      last = percent;
      Progress(from + (to - from) * percent / 100.0, label);
    }
    return true;
  };
  const InstallResult result = InstallGameFiles(game_dir, sources, hooks);
  if (result.ok()) {
    // Also run for an unchanged TU023. A repair or update can bypass Marquee.
    const auto root = std::filesystem::absolute(game_dir).lexically_normal().parent_path();
    character::ResolveCharacterPackages(root / "user", character::CharacterPackageFolder(ProgramFolder()), game_dir);
    Progress(1.0, result.files == 0 ? "Already built" : "Game files ready");
    return 0;
  }
  const InstallMessage message = DescribeInstall(result);
  std::fprintf(stderr, "%s\n", result.detail.c_str());
  if (WrongInputStatus(result.status)) {
    // The launcher's own texts name its Install Game / Install Title Update buttons, which this program has not.
    std::string reason = message.text;
    if (result.status == InstallStatus::kSelectedGamePackage) {
      reason = "This is the game package, not Title Update #1.";
    } else if (result.status == InstallStatus::kSelectedTitleUpdate) {
      reason = "This is Title Update #1, not the game package.";
    }
    std::printf("wrong-input %s %s\n", result.title_update ? "update" : "game", reason.c_str());
    return 2;
  }
  std::printf("%s: %s\n", message.title.c_str(), message.text.c_str());
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  // The arguments as paths, in the system's own encoding (UTF-16 on Windows, so any folder name works).
  std::vector<std::filesystem::path> arguments;
#if defined(_WIN32)
  (void)argc;
  (void)argv;
  int count = 0;
  if (wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count)) {
    for (int i = 0; i < count; ++i) arguments.emplace_back(wide[i]);
    LocalFree(wide);
  }
#else
  for (int i = 0; i < argc; ++i) arguments.emplace_back(argv[i]);
#endif
  GameInstallSources sources;
  std::filesystem::path install = ProgramFolder();
  for (size_t i = 1; i < arguments.size(); ++i) {
    const auto& argument = arguments[i].native();
    const auto equal = argument.find('=');
    const std::filesystem::path name = argument.substr(0, equal);
    std::filesystem::path* value = nullptr;
    if (name == "--game") value = &sources.game;
    if (name == "--title-update") value = &sources.title_update;
    if (name == "--install") value = &install;
    if (!value || (equal == argument.npos && i + 1 == arguments.size())) {
      std::puts("Usage: ssf2t-setup [--game <package>] [--title-update <package>] [--install <folder>]");
      return 1;
    }
    *value = equal == argument.npos ? arguments[++i] : std::filesystem::path(argument.substr(equal + 1));
  }
  if (install.empty()) {
    std::puts("Choose an installation folder.");
    return 1;
  }
  return Install(install / "game", sources);
}
