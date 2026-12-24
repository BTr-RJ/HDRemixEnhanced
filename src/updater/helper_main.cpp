#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include "updater/install_transaction.h"
#include "updater/update_job.h"
#include "updater/update_lock.h"
#include "updater/update_paths.h"
#include "updater/update_platform.h"

namespace {

enum ExitCode {
  kSuccess = 0,
  kBadJob = 2,
  kParentWaitFailed = 3,
  kInvalidJob = 4,
  kBackupFailed = 5,
  kInstallFailedRolledBack = 6,
  kRestartFailedRolledBack = 7,
  kInstallFailedRollbackFailed = 8,
  kRestartFailedRollbackFailed = 9,
};

ExitCode CodeFor(trg::update::InstallStatus status) {
  using trg::update::InstallStatus;
  switch (status) {
    case InstallStatus::kSuccess:
      return kSuccess;
    case InstallStatus::kInvalidJob:
      return kInvalidJob;
    case InstallStatus::kBackupFailed:
      return kBackupFailed;
    case InstallStatus::kInstallFailedRolledBack:
      return kInstallFailedRolledBack;
    case InstallStatus::kInstallFailedRollbackFailed:
      return kInstallFailedRollbackFailed;
    case InstallStatus::kRestartFailedRolledBack:
      return kRestartFailedRolledBack;
    case InstallStatus::kRestartFailedRollbackFailed:
      return kRestartFailedRollbackFailed;
  }
  return kInvalidJob;
}

std::string ArgumentsText(const std::vector<std::string>& arguments) {
  std::string text;
  for (const std::string& argument : arguments) {
    if (!text.empty()) {
      text += ' ';
    }
    text += argument;
  }
  return text;
}

}  // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
  int argument_count = 0;
  wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
  if (!arguments) {
    return kBadJob;
  }
  std::filesystem::path job_path, recover_dir, restart_path;
  unsigned long parent = 0;
  for (int i = 1; i + 1 < argument_count; ++i) {
    const std::wstring_view name(arguments[i]);
    if (name == L"--job") job_path = std::filesystem::path(arguments[i + 1]);
    if (name == L"--recover") recover_dir = std::filesystem::path(arguments[i + 1]);
    if (name == L"--restart") restart_path = std::filesystem::path(arguments[i + 1]);
    if (name == L"--parent") parent = std::wcstoul(arguments[i + 1], nullptr, 10);
    if (name == L"--job" || name == L"--recover" || name == L"--restart" || name == L"--parent") ++i;
  }
  LocalFree(arguments);
  if (!recover_dir.empty()) {
    // An update was interrupted: the game found the installation's journal and handed over to restore the previous
    // files, which it cannot replace while it runs.
    std::ofstream log(trg::update::CurrentExecutablePath().parent_path() / "trg-updater.log",
                      std::ios::binary | std::ios::app);
    auto write = [&log](std::string_view text) {
      log << text << '\n';
      log.flush();
    };
    write("trg-updater recovery starting: " + trg::update::Utf8Path(recover_dir));
    std::string error;
    if (parent && !trg::update::WaitForProcess(parent, 120000, error)) {
      write("parent wait failed: " + error);
      return kParentWaitFailed;
    }
    trg::update::InstallOptions options;
    options.log = write;
    const trg::update::RecoveryOutcome outcome = trg::update::RecoverInterruptedInstall(recover_dir, options);
    if (outcome.status == trg::update::RecoveryStatus::kFailed) {
      // Kept for a repair, under another name so the game does not hand over again at every start.
      std::error_code ec;
      const std::filesystem::path journal = trg::update::InstallJournalPath(recover_dir);
      std::filesystem::rename(journal, journal.string() + ".failed", ec);
    }
    if (!restart_path.empty() && outcome.status != trg::update::RecoveryStatus::kInProgress) {
      std::string restart_error;
      if (!trg::update::LaunchApplication(restart_path, {}, recover_dir, restart_error, true)) {
        write("restart failed: " + restart_error);
      }
    }
    return outcome.status == trg::update::RecoveryStatus::kFailed ? kInstallFailedRollbackFailed : kSuccess;
  }
  if (job_path.empty()) {
    return kBadJob;
  }

  std::ofstream log(job_path.parent_path() / "trg-updater.log", std::ios::binary | std::ios::app);
  auto write = [&log](std::string_view text) {
    log << text << '\n';
    log.flush();
  };

  write("trg-updater starting");
  write("job: " + trg::update::Utf8Path(job_path));

  std::string error;
  const std::optional<trg::update::UpdateJob> job = trg::update::ReadUpdateJob(job_path, error);
  if (!job) {
    write("job read failed: " + error);
    write("exit code: " + std::to_string(kBadJob));
    return kBadJob;
  }
  if (!job->log_file.empty() && !std::getenv("HDREMIX_NO_LOG_FILES")) {
    log.close();
    log.open(job->log_file, std::ios::binary | std::ios::app);
  }
  write("install root: " + trg::update::Utf8Path(job->install_dir));
  write("staging root: " + trg::update::Utf8Path(job->staging_dir));
  write("manifest: " + trg::update::Utf8Path(job->manifest_file));
  write("restart executable: " + trg::update::Utf8Path(job->restart_executable));
  write("restart arguments: " + ArgumentsText(job->restart_arguments));
  write("waiting for parent pid " + std::to_string(job->parent_pid));
  if (!trg::update::WaitForProcess(job->parent_pid, 120000, error)) {
    write("parent wait failed: " + error);
    write("exit code: " + std::to_string(kParentWaitFailed));
    return kParentWaitFailed;
  }
  write("parent exited");
  // The launcher's update lock passes to this process until the installation is done.
  std::optional<trg::update::UpdateLock> lock = trg::update::UpdateLock::Acquire(job->install_dir, error);
  if (!lock) {
    write("update lock: " + error);
    write("exit code: " + std::to_string(kBadJob));
    return kBadJob;
  }

  trg::update::InstallOptions options;
  options.log = write;
  const trg::update::InstallOutcome outcome = trg::update::InstallFiles(*job, options, true);
  const ExitCode code = CodeFor(outcome.status);
  if (outcome.status == trg::update::InstallStatus::kSuccess) {
    write("install result: success");
    write("update installed and restarted");
    std::error_code ec;
    std::filesystem::remove(job_path, ec);
  } else {
    write("install result: " + outcome.error);
    std::string recovery;
    if (trg::update::LaunchApplication(job->restart_executable, job->restart_arguments, job->install_dir,
                                       recovery, true)) {
      write("previous launcher restarted");
    } else {
      write("could not restart the previous launcher: " + recovery);
    }
  }
  write("exit code: " + std::to_string(code));
  return code;
}
