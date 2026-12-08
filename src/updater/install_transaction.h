#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "updater/update_job.h"

namespace trg::update {

enum class InstallStatus {
  kSuccess,
  kInvalidJob,
  kBackupFailed,
  kInstallFailedRolledBack,
  kInstallFailedRollbackFailed,
  kRestartFailedRolledBack,
  kRestartFailedRollbackFailed,
};

struct InstallOutcome {
  InstallStatus status = InstallStatus::kInvalidJob;
  std::string error;
};

struct InstallOptions {
  std::function<bool(const std::filesystem::path& from, const std::filesystem::path& to)> replace;
  std::function<void(std::string_view)> log;
};

bool ValidateInstallJob(const UpdateJob& job, std::string& error);
InstallOutcome InstallFiles(const UpdateJob& job, const InstallOptions& options, bool restart);

// The persistent journal of a replacement in progress: written in the installation after the backup and before the
// first file is replaced, removed once every file is verified. If it is still there when the program starts again,
// the update was interrupted (power loss, a killed helper) and the previous files must be restored.
inline constexpr char kInstallJournalName[] = ".trg-update-journal";
std::filesystem::path InstallJournalPath(const std::filesystem::path& install_dir);

enum class RecoveryStatus {
  kNothing,     // no interrupted update
  kInProgress,  // the helper that wrote the journal is still running
  kRestored,    // the previous files are back
  kFailed,      // the journal stays for another attempt
};

struct RecoveryOutcome {
  RecoveryStatus status = RecoveryStatus::kNothing;
  std::string error;
  size_t restored = 0;
};

bool InterruptedInstallPending(const std::filesystem::path& install_dir);
RecoveryOutcome RecoverInterruptedInstall(const std::filesystem::path& install_dir, const InstallOptions& options);

}  // namespace trg::update
