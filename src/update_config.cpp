#include "update_config.h"

#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <rex/logging.h>

#include "netplay/packet.h"
#include "platform.h"
#include "ssf2t_release_source.h"
#include "update_restart_arguments.h"
#include "updater/update_platform.h"

namespace ssf2t {
namespace {

// The release source is a build setting (CMake SSF2T_RELEASE_REPOSITORY, "owner/name" on GitHub, and
// SSF2T_UPDATE_PUBLIC_KEY, the Ed25519 key of tools/release/sign_release.py). A build without both checks nowhere:
// this fork must never install another project's releases.
constexpr std::string_view kReleaseRepository = SSF2T_RELEASE_REPOSITORY;
constexpr std::string_view kUpdatePublicKey = SSF2T_UPDATE_PUBLIC_KEY;
constexpr std::string_view kUpdateChannel = SSF2T_UPDATE_CHANNEL;

bool ReleaseSourceConfigured() { return !kReleaseRepository.empty() && kUpdatePublicKey.size() == 64; }

std::optional<std::string> Environment(const char* name) {
#if defined(_WIN32)
  char* value = nullptr;
  size_t size = 0;
  if (_dupenv_s(&value, &size, name) != 0 || !value) {
    return std::nullopt;
  }
  std::string result(value);
  std::free(value);
  if (result.empty()) {
    return std::nullopt;
  }
  return result;
#else
  const char* value = std::getenv(name);
  if (!value || !*value) {
    return std::nullopt;
  }
  return std::string(value);
#endif
}

bool TestMode() {
  const std::optional<std::string> value = Environment("SSF2T_UPDATE_TEST");
  return value && *value == "1";
}

std::optional<std::string> TestVariable(const char* name) {
  if (!TestMode()) {
    return std::nullopt;
  }
  return Environment(name);
}

void ReadLocalKitVersion(const std::filesystem::path& marker_path, std::string& current_version,
                         bool match_running_version = true) {
  std::ifstream marker(marker_path);
  std::string kit_version;
  if (std::getline(marker, kit_version)) {
    const auto version = trg::update::ParseVersion(kit_version);
    if (version && (!match_running_version || version->CoreString() == SSF2T_PORT_VERSION)) {
      current_version = version->ToString();
    }
  }
}

}  // namespace

// RecompLauncher sets RECOMPLAUNCHER=1 on every game it starts and brings its releases itself; its SDK asks games
// never to update themselves then (recomplauncher.com/sdk).
bool ManagedByRecompLauncher() {
  const std::optional<std::string> value = Environment("RECOMPLAUNCHER");
  const auto data = Environment("RECOMPLAUNCHER_DATA");
  return (value && *value == "1") || (data && !data->empty());
}

trg::update::UpdateConfig MakeUpdateConfig(const std::filesystem::path& install_dir,
                                           const std::filesystem::path& installed_program) {
  using trg::update::SemanticVersion;
  using trg::update::UpdatePackageKind;

  trg::update::UpdateConfig config;
  config.current_version = SSF2T_PORT_VERSION;
  if (ReleaseSourceConfigured() && !ManagedByRecompLauncher()) {
    const std::string repository(kReleaseRepository);
    config.releases_url = "https://api.github.com/repos/" + repository + "/releases/latest";
    config.releases_list_url = "https://api.github.com/repos/" + repository + "/releases?per_page=30";
    config.releases_tag_url = "https://api.github.com/repos/" + repository + "/releases/tags/";
    config.download_url_prefix = "https://github.com/" + repository + "/releases/download/";
    config.signing_public_key = std::string(kUpdatePublicKey);
  }
  config.channel =
      trg::update::ReleaseChannelByName(kUpdateChannel).value_or(trg::update::ReleaseChannel::kStable);
  config.netplay_protocol = ssf2t::netplay::kProtocolVersion;
  config.user_agent = std::string("HDRemixEnhanced-Updater/") + SSF2T_PORT_VERSION;
  config.install_dir = install_dir;
  config.restart_arguments = UpdateRestartArguments(trg::update::CurrentProcessArguments());

#if defined(_WIN32)
  std::error_code ec;
  const auto runtime_dir = install_dir.parent_path();
  const auto local_build_marker = install_dir / "hdremix-local-build";
  if (!ManagedByRecompLauncher() && runtime_dir.filename() == "runtime" &&
      std::filesystem::is_regular_file(local_build_marker, ec)) {
    config.local_build_data = runtime_dir.parent_path();
    ReadLocalKitVersion(local_build_marker, config.current_version, installed_program.empty());
  }
  const bool local_build = !config.local_build_data.empty();
  config.package_kind = UpdatePackageKind::kZip;
  config.asset_name = [local_build](const SemanticVersion& version) -> std::string {
    if (local_build && trg::update::ReleaseTag(version) == "v0.50") return "HDRemixEnhanced-v0.50-windows-x64.zip";
    return "HDRemixEnhanced-v" + (local_build ? version.ToString() + "-windows-x64-bootstrap.zip"
                                             : version.CoreString() + "-windows-x64.zip");
  };
  config.checksum_asset_name = [local_build](const SemanticVersion& version) {
    return "HDRemixEnhanced-v" + (local_build ? version.ToString() + "-windows-x64-bootstrap.sha256"
                                             : version.CoreString() + "-windows-x64.sha256");
  };
  config.restart_executable = install_dir / "ssf2t_hd_remix.exe";
  config.required_staged_files = {"ssf2t_hd_remix.exe"};
  config.install_supported = std::filesystem::exists(install_dir / "trg-updater.exe");
  if (!config.install_supported) {
    config.install_unsupported_reason =
        "The update helper is missing from this installation. Reinstall this release to enable automatic updates.";
  }
#else
  config.package_kind = UpdatePackageKind::kAppImage;
  std::filesystem::path appimage;
  if (!installed_program.empty() && installed_program.filename() == "HDRemixEnhanced.AppImage" &&
      installed_program.parent_path().filename() == "runtime" && !ManagedByRecompLauncher()) {
    config.appimage_path = installed_program;
    config.restart_executable = installed_program;
    config.local_build_data = installed_program.parent_path().parent_path();
    config.runtime_version_file = installed_program.parent_path() / "active-version";
    std::error_code ec;
    if (std::filesystem::is_regular_file(installed_program.parent_path() / "0.50.0.ready", ec)) {
      config.current_version = "0.50.0";
    }
    ReadLocalKitVersion(config.runtime_version_file, config.current_version, false);
    config.install_supported = true;
  } else if (trg::update::HasOriginalAppImage(appimage)) {
    config.appimage_path = appimage;
    config.restart_executable = appimage;
    config.install_supported = true;
    const auto mount = Environment("APPDIR");
    const auto runtime = appimage.parent_path();
    std::error_code ec;
    if (mount && !ManagedByRecompLauncher() && runtime.filename() == "runtime" &&
        appimage.filename() == "HDRemixEnhanced.AppImage") {
      const auto marker = PathFromUtf8(*mount) / "hdremix-local-build";
      if (std::filesystem::is_regular_file(marker, ec)) {
        config.local_build_data = runtime.parent_path();
        config.runtime_version_file = runtime / "active-version";
        ReadLocalKitVersion(marker, config.current_version);
      }
    }
  } else {
    config.install_unsupported_reason = "Automatic installation is available in the AppImage build.";
  }
  const bool local_build = !config.local_build_data.empty();
  config.asset_name = [local_build](const SemanticVersion& version) -> std::string {
    if (local_build && trg::update::ReleaseTag(version) == "v0.50") return "HDRemixEnhanced-v0.50-linux-x64.AppImage";
    return "HDRemixEnhanced-v" + (local_build ? version.ToString() + "-linux-x64-bootstrap.AppImage"
                                             : version.CoreString() + "-linux-x64.AppImage");
  };
  config.checksum_asset_name = [local_build](const SemanticVersion& version) {
    return "HDRemixEnhanced-v" + (local_build ? version.ToString() + "-linux-x64-bootstrap.sha256"
                                             : version.CoreString() + "-linux-x64.sha256");
  };
#endif

  config.log = [](std::string_view text) { REXLOG_INFO("Updater: {}", text); };

  if (const std::optional<std::string> version = TestVariable("SSF2T_UPDATE_TEST_CURRENT_VERSION"); version) {
    config.current_version = *version;
    REXLOG_WARN("Updater test mode: reporting version {}", config.current_version);
  }
  if (const std::optional<std::string> json = TestVariable("SSF2T_UPDATE_TEST_RELEASE_JSON"); json) {
    config.release_json_override = PathFromUtf8(*json);
  }
  if (const std::optional<std::string> hash = TestVariable("SSF2T_UPDATE_TEST_ASSET_SHA256"); hash) {
    config.sha256_override = *hash;
  }
  if (ManagedByRecompLauncher()) config.install_supported = false;
  return config;
}

}  // namespace ssf2t
