#include "updater/update_lock.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#include "updater/install_transaction.h"
#include "updater/update_paths.h"
#include "updater/update_platform.h"

namespace trg::update {
namespace {

// FNV-1a of the installation path: one lock name per installation.
std::string InstallKey(const std::filesystem::path& install_dir) {
  std::filesystem::path normal = install_dir.lexically_normal();
  if (normal.has_relative_path() && normal.filename().empty()) normal = normal.parent_path();  // "dir/" -> "dir"
  std::string text_path = Utf8Path(normal);
#if defined(_WIN32)
  for (char& c : text_path) {
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');  // one installation, however its path is spelled
  }
#endif
  std::uint64_t hash = 1469598103934665603ULL;
  for (unsigned char c : text_path) {
    hash ^= c;
    hash *= 1099511628211ULL;
  }
  char text[17];
  for (int i = 15; i >= 0; --i) {
    text[i] = "0123456789abcdef"[hash & 15];
    hash >>= 4;
  }
  text[16] = '\0';
  return text;
}

// Creates the file only if it does not exist yet, atomically.
bool CreateExclusive(const std::filesystem::path& path, const std::string& content) {
#if defined(_WIN32)
  HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  const bool ok = WriteFile(file, content.data(), DWORD(content.size()), &written, nullptr) && written == content.size();
  CloseHandle(file);
  return ok;
#else
  const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
  if (fd < 0) return false;
  const bool ok = write(fd, content.data(), content.size()) == ssize_t(content.size());
  close(fd);
  return ok;
#endif
}

unsigned long OwnerOf(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::string text;
  std::getline(in, text);
  return std::strtoul(text.c_str(), nullptr, 10);
}

}  // namespace

std::filesystem::path UpdateLock::LockPath(const std::filesystem::path& install_dir) {
  std::error_code ec;
  return std::filesystem::temp_directory_path(ec) / ("trg-update-" + InstallKey(install_dir) + ".lock");
}

std::optional<UpdateLock> UpdateLock::Acquire(const std::filesystem::path& install_dir, std::string& error) {
  if (InterruptedInstallPending(install_dir)) {
    error = "An update of this installation is being installed or was interrupted. Start the game again.";
    return std::nullopt;
  }
  const std::filesystem::path path = LockPath(install_dir);
  const std::string content = std::to_string(CurrentProcessId()) + "\n";
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (CreateExclusive(path, content)) return UpdateLock(path);
    const unsigned long owner = OwnerOf(path);
    if (owner == CurrentProcessId()) return UpdateLock(path);
    if (owner != 0 && ProcessRunning(owner)) {
      error = "The game is running or being updated from this installation. Close it and try again.";
      return std::nullopt;
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);  // left by a process that is gone
  }
  error = "The update lock could not be taken.";
  return std::nullopt;
}

UpdateLock::UpdateLock(UpdateLock&& other) noexcept : path_(std::move(other.path_)) { other.path_.clear(); }

UpdateLock& UpdateLock::operator=(UpdateLock&& other) noexcept {
  if (this != &other) {
    this->~UpdateLock();
    path_ = std::move(other.path_);
    other.path_.clear();
  }
  return *this;
}

UpdateLock::~UpdateLock() {
  if (path_.empty()) return;
  if (OwnerOf(path_) == CurrentProcessId()) {
    std::error_code ec;
    std::filesystem::remove(path_, ec);
  }
  path_.clear();
}

}  // namespace trg::update
