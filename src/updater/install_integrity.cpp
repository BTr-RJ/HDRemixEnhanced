#include "updater/install_integrity.h"

#include <cctype>
#include <fstream>
#include <iterator>
#include <set>

#include "updater/sha256.h"
#include "updater/update_paths.h"

namespace trg::update {

bool ParseInstallManifest(std::string_view text, std::vector<std::pair<std::string, std::string>>& files,
                          std::string& error) {
  files.clear();
  std::set<std::string> seen;
  while (!text.empty()) {
    const size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    if (line.size() < 67 || line[64] != ' ' || line[65] != ' ') {
      error = "The installation file list has an invalid line.";
      return false;
    }
    std::string hash(line.substr(0, 64));
    for (char& c : hash) {
      if (!std::isxdigit(static_cast<unsigned char>(c))) {
        error = "The installation file list has an invalid SHA-256.";
        return false;
      }
      c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    std::string relative;
    if (!NormalizeRelativePath(line.substr(66), relative) || IsProtectedRelativePath(relative) ||
        relative == kInstallManifestName) {
      error = "The installation file list names a file outside the port's own files.";
      return false;
    }
    if (!seen.insert(relative).second) {
      error = "The installation file list names a file twice.";
      return false;
    }
    files.emplace_back(std::move(relative), std::move(hash));
    if (files.size() > 10000) {
      error = "The installation file list is too long.";
      return false;
    }
  }
  if (files.empty()) {
    error = "The installation file list is empty.";
    return false;
  }
  return true;
}

IntegrityReport CheckInstallIntegrity(const std::filesystem::path& install_dir) {
  IntegrityReport report;
  std::ifstream in(install_dir / kInstallManifestName, std::ios::binary);
  if (!in) return report;
  report.has_manifest = true;
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::pair<std::string, std::string>> files;
  if (!ParseInstallManifest(text, files, report.error)) return report;
  for (const auto& [relative, expected] : files) {
    const std::filesystem::path path = install_dir / PathFromUtf8(relative);
    ++report.checked;
    if (!IsRegularFile(path)) {
      report.missing.push_back(relative);
      continue;
    }
    std::string hash_error;
    if (Sha256FileHex(path, hash_error) != expected) report.damaged.push_back(relative);
  }
  return report;
}

}  // namespace trg::update
