// One update at a time per installation: a second launcher, or a launcher started while the helper is still
// replacing files, waits instead of downloading and installing over it.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace trg::update {

class UpdateLock {
 public:
  // Takes the installation's lock (in the temporary folder, so read-only installations work too). Fails while
  // another running process holds it or the helper's journal (install_transaction.h) shows a replacement in progress;
  // a lock left by a process that is gone is taken over.
  static std::optional<UpdateLock> Acquire(const std::filesystem::path& install_dir, std::string& error);
  static std::filesystem::path LockPath(const std::filesystem::path& install_dir);

  UpdateLock(UpdateLock&& other) noexcept;
  UpdateLock& operator=(UpdateLock&& other) noexcept;
  UpdateLock(const UpdateLock&) = delete;
  UpdateLock& operator=(const UpdateLock&) = delete;
  ~UpdateLock();

  // Leaves the lock in place when this process hands the installation to the update helper: it names this process,
  // so it stays held until this process exits, and the helper (which waits for that) takes it over.
  void Detach() { path_.clear(); }

 private:
  explicit UpdateLock(std::filesystem::path path) : path_(std::move(path)) {}
  std::filesystem::path path_;
};

}  // namespace trg::update
