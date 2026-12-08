// Integrity of the port's own files: the release package lists every file it installs with its SHA-256
// (install-manifest.sha256, written by tools/package-release.ps1). The launcher compares the installation with it and
// offers to repair it by installing the same version again. The game files and the player's data are never listed.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace trg::update {

inline constexpr char kInstallManifestName[] = "install-manifest.sha256";

struct IntegrityReport {
  bool has_manifest = false;  // a development build or an AppImage has none
  std::string error;          // the manifest could not be read
  size_t checked = 0;
  std::vector<std::string> missing;
  std::vector<std::string> damaged;

  bool intact() const { return has_manifest && error.empty() && missing.empty() && damaged.empty(); }
};

// "<sha256>  <relative path>" lines; the paths use '/', stay inside the installation and are never protected paths.
bool ParseInstallManifest(std::string_view text, std::vector<std::pair<std::string, std::string>>& files,
                          std::string& error);
IntegrityReport CheckInstallIntegrity(const std::filesystem::path& install_dir);

}  // namespace trg::update
