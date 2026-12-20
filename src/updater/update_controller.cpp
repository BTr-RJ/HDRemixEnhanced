#include "updater/update_controller.h"

#include <cctype>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

#include <trg/download.h>

#include "updater/sha256.h"
#include "updater/release_signature.h"
#include "updater/update_job.h"
#include "updater/update_paths.h"
#include "updater/update_platform.h"
#include "updater/update_zip.h"

namespace trg::update {

struct UpdateController::CheckOutcome {
  std::optional<Release> release;
  std::optional<ReleaseAsset> asset;
  std::optional<ReleaseAsset> checksum_asset;
  std::optional<ReleaseAsset> signature_asset;
  bool ignored = false;
  bool up_to_date = false;
  bool available = false;
  bool repair = false;
};

namespace {

constexpr long long kMaxDownloadBytes = 1ll << 30;
constexpr int kCheckTimeoutMs = 30000;
constexpr int kDownloadTimeoutMs = 30 * 60 * 1000;
constexpr long long kMaxReleaseJsonBytes = 4ll << 20;

trg::HttpOptions HttpOptionsFor(const UpdateConfig& config, int total_timeout_ms, long long max_bytes) {
  trg::HttpOptions options;
  options.user_agent = config.user_agent;
  options.connect_timeout_ms = 15000;
  options.receive_timeout_ms = 30000;
  options.total_timeout_ms = total_timeout_ms;
  options.max_bytes = max_bytes;
  options.allow_url = [hosts = config.allowed_hosts](const std::string& url) { return UrlHostAllowed(url, hosts); };
  options.headers = {
      {"Accept", "application/vnd.github+json"},
      {"X-GitHub-Api-Version", "2022-11-28"},
  };
  return options;
}

bool ReadTextFile(const std::filesystem::path& path, std::string& text, std::string& error) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    error = "Cannot read the release fixture.";
    return false;
  }
  std::ostringstream stream;
  stream << file.rdbuf();
  text = stream.str();
  if (text.size() > size_t(kMaxReleaseJsonBytes)) {
    error = "The release response is too large.";
    return false;
  }
  return true;
}

bool IsAllowedDownload(const UpdateConfig& config, std::string_view url) {
  return UrlAllowed(url, config.allowed_hosts, config.download_url_prefix);
}

void Log(const UpdateConfig& config, std::string_view text) {
  if (config.log) {
    config.log(text);
  }
}

std::filesystem::path WorkspaceRoot(const UpdateConfig& config, std::error_code& ec) {
#ifdef _WIN32
  if (!config.local_build_data.empty()) {
    auto root = config.local_build_data / "updates";
    std::filesystem::create_directories(root, ec);
    if (ec || HasReparseAncestor(root / "probe", config.local_build_data)) return {};
    return root;
  }
#endif
  return std::filesystem::temp_directory_path(ec);
}

void CleanupStaleWorkspaces(const UpdateConfig& config) {
  std::error_code ec;
  const auto root = WorkspaceRoot(config,ec);
  if (ec || root.empty()) {
    return;
  }
  const auto cutoff = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24);
  for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = Utf8Path(it->path().filename());
    if (name.rfind("trg-update-", 0) != 0) {
      continue;
    }
    const std::filesystem::file_status status = it->symlink_status(ec);
    if (ec || !std::filesystem::is_directory(status)) {
      ec.clear();
      continue;
    }
    const std::filesystem::file_time_type modified = it->last_write_time(ec);
    if (ec) {
      ec.clear();
      continue;
    }
#ifdef _WIN32
    // Do not collect arbitrary temporary directories or another active update.
    if (config.local_build_data.empty() || !IsRegularFile(it->path()/".hdre-workspace")) continue;
    std::ifstream owner(it->path()/".hdre-workspace");
    unsigned long pid=0;
    if (!(owner >> pid) || ProcessRunning(pid) || std::filesystem::exists(it->path()/"job.txt",ec)) continue;
#endif
    if (modified < cutoff) {
      std::filesystem::remove_all(it->path(), ec);
      ec.clear();
    }
  }
}

std::string DownloadExtension(const std::string& asset_name) {
  const size_t dot = asset_name.rfind('.');
  if (dot == std::string::npos || asset_name.size() - dot > 12) {
    return ".bin";
  }
  const std::string extension = asset_name.substr(dot);
  for (const char c : extension) {
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.') {
      return ".bin";
    }
  }
  return extension;
}

}  // namespace

UpdateController::WorkspaceCleanup::~WorkspaceCleanup() {
  if (enabled && !path.empty()) {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
}

UpdateController::UpdateController(UpdateConfig config) : config_(std::move(config)) {
  CleanupStaleWorkspaces(config_);
  snapshot_.current_version = config_.current_version;
  snapshot_.install_supported = config_.install_supported;
  snapshot_.install_unsupported_reason = config_.install_unsupported_reason;
  current_version_ = ParseVersion(config_.current_version);
  if (!current_version_) {
    snapshot_.state = UpdateState::kFailed;
    snapshot_.error = "This build's version could not be read.";
    Log(config_, "Update check disabled: invalid local version");
  }
}

UpdateController::~UpdateController() {
  task_.Cancel();
}

void UpdateController::StartRepair() {
  if (task_kind_ != TaskKind::kNone || snapshot_.state == UpdateState::kDownloading ||
      snapshot_.state == UpdateState::kVerifying || snapshot_.state == UpdateState::kReadyToRestart) {
    return;
  }
  if (snapshot_.state == UpdateState::kAvailable) snapshot_.state = UpdateState::kIdle;
  StartCheckForVersion(true, true);
}

void UpdateController::StartCheck(bool manual) {
  StartCheckForVersion(manual, false);
}

void UpdateController::StartCheckForVersion(bool manual, bool repair) {
  if (!current_version_ || task_kind_ != TaskKind::kNone) {
    return;
  }
  if (snapshot_.state == UpdateState::kAvailable || snapshot_.state == UpdateState::kDownloading ||
      snapshot_.state == UpdateState::kVerifying || snapshot_.state == UpdateState::kReadyToRestart ||
      (snapshot_.state == UpdateState::kNoUpdate && !manual)) {
    return;
  }
  if (snapshot_.state == UpdateState::kChecking) {
    return;
  }

  snapshot_.state = UpdateState::kChecking;
  snapshot_.repair = repair;
  snapshot_.manual_check = manual;
  snapshot_.error.clear();
  snapshot_.progress = -1.0f;
  snapshot_.retry_available = false;
  snapshot_.retry_check = false;
  retry_kind_ = RetryKind::kCheck;
  check_outcome_ = std::make_shared<CheckOutcome>();
  task_kind_ = TaskKind::kCheck;

  const UpdateConfig config = config_;
  const SemanticVersion current = *current_version_;
  const std::shared_ptr<CheckOutcome> outcome = check_outcome_;
  outcome->repair = repair;
  const bool started = task_.Start("Checking for updates...", [config, current, outcome, repair](trg::Task& task) {
    std::string json;
    std::string error;
    if (config.release_json_override) {
      if (!ReadTextFile(*config.release_json_override, json, error)) {
        return error;
      }
    } else {
      const bool list = !repair && config.channel != ReleaseChannel::kStable && !config.releases_list_url.empty();
      const std::string url = repair ? (config.releases_tag_url.empty() ? std::string()
                                                                         : config.releases_tag_url + ReleaseTag(current))
                                     : list ? config.releases_list_url : config.releases_url;
      if (url.empty()) {
        return std::string("This build has no update source.");
      }
      if (!UrlHostAllowed(url, config.allowed_hosts)) {
        return std::string("The update address is not secure.");
      }
      error = trg::HttpGet(url, json, &task, HttpOptionsFor(config, kCheckTimeoutMs, kMaxReleaseJsonBytes));
      if (!error.empty()) {
        return error;
      }
    }

    std::optional<Release> release;
    if (!json.empty() && json.front() == '[') {
      const auto releases = ParseReleaseList(json, &error);
      if (!releases) return error.empty() ? std::string("The update response could not be read.") : error;
      release = SelectChannelRelease(*releases, config.channel);
      if (!release) {
        outcome->release = Release{};
        outcome->ignored = true;
        return std::string();
      }
    } else {
      release = ParseRelease(json, &error);
    }
    if (!release) {
      return error.empty() ? std::string("The update response could not be read.") : error;
    }
    outcome->release = *release;
    if (repair) {
      // The same version again: only its own release will do.
      if (release->draft || SemanticVersion::Compare(release->version, current) != 0) {
        return "The release of version " + current.ToString() + " was not found.";
      }
    } else if (!IsInstallableRelease(*release, config.channel)) {
      outcome->ignored = true;
      return std::string();
    } else if (SemanticVersion::Compare(release->version, current) <= 0) {
      outcome->up_to_date = true;
      return std::string();
    }
    if (!config.asset_name) {
      return std::string("The updater has no package name for this build.");
    }
    const std::string name = config.asset_name(release->version);
    if (name.empty()) {
      return std::string("The updater has no package name for this build.");
    }
    const ReleaseAsset* asset = FindAsset(*release, name);
    if (!asset) {
      return "The latest release does not include " + name + ".";
    }
    if (!IsAllowedDownload(config, asset->download_url)) {
      return std::string("The update package address is not secure.");
    }
    if (asset->size == 0 || asset->size > std::uint64_t(kMaxDownloadBytes)) {
      return std::string("The update package has an invalid size.");
    }
    outcome->asset = *asset;
    if (!config.signing_public_key.empty()) {
      // Signed releases: the manifest and its signature, both required.
      const ReleaseAsset* sums = FindAsset(*release, kReleaseSumsName);
      const ReleaseAsset* signature = FindAsset(*release, kReleaseSignatureName);
      if (!sums || !signature) {
        return std::string("The release is not signed: SHA256SUMS.txt or its signature is missing.");
      }
      if (!IsAllowedDownload(config, sums->download_url) || !IsAllowedDownload(config, signature->download_url)) {
        return std::string("The checksum address is not secure.");
      }
      outcome->checksum_asset = *sums;
      outcome->signature_asset = *signature;
    } else if (config.checksum_asset_name) {
      const std::string checksum_name = config.checksum_asset_name(release->version);
      if (!checksum_name.empty()) {
        if (const ReleaseAsset* found = FindAsset(*release, checksum_name); found) {
          if (!IsAllowedDownload(config, found->download_url)) {
            return std::string("The checksum address is not secure.");
          }
          outcome->checksum_asset = *found;
        }
      }
    }
    outcome->available = true;
    return std::string();
  });
  if (!started) {
    task_kind_ = TaskKind::kNone;
    snapshot_.manual_check = false;
    FailCheck("The update check could not start.", manual);
  }
}

// The startup check fails quietly (offline, rate limited, assets not uploaded yet); only a requested one shows it.
void UpdateController::FailCheck(std::string error, bool manual) {
  if (manual) {
    Fail(std::move(error), RetryKind::kCheck, true);
    return;
  }
  snapshot_.state = UpdateState::kIdle;
  Log(config_, "Update check failed: " + error);
}

void UpdateController::FinishCheck(trg::Task::State state, const std::string& error) {
  const bool manual = snapshot_.manual_check;
  snapshot_.manual_check = false;
  const std::shared_ptr<CheckOutcome> outcome = std::move(check_outcome_);
  if (state == trg::Task::State::kFailed || state == trg::Task::State::kCancelled || !outcome) {
    FailCheck(error.empty() ? "The update check failed." : error, manual);
    return;
  }
  if (!outcome->release) {
    FailCheck("The update check failed.", manual);
    return;
  }

  release_ = std::move(outcome->release);
  if (outcome->ignored || outcome->up_to_date || !outcome->available) {
    asset_.reset();
    checksum_asset_.reset();
    snapshot_.state = UpdateState::kNoUpdate;
    snapshot_.progress = -1.0f;
    snapshot_.error.clear();
    snapshot_.retry_available = false;
    Log(config_, "No update available");
    return;
  }

  asset_ = std::move(outcome->asset);
  checksum_asset_ = std::move(outcome->checksum_asset);
  signature_asset_ = std::move(outcome->signature_asset);
  snapshot_.state = UpdateState::kAvailable;
  snapshot_.release_notes = release_->notes;
  snapshot_.channel = ReleaseChannelName(config_.channel);
  snapshot_.download_size = asset_->size;
  snapshot_.repair = outcome->repair;
  snapshot_.changes_online = config_.netplay_protocol >= 0 && release_->netplay_protocol >= 0 &&
                             release_->netplay_protocol != config_.netplay_protocol;
  snapshot_.latest_version = release_->version.ToString();
  snapshot_.release_url =
      UrlHostAllowed(release_->html_url, config_.allowed_hosts) ? release_->html_url : std::string();
  snapshot_.asset_name = asset_->name;
  snapshot_.progress = -1.0f;
  snapshot_.error.clear();
  snapshot_.retry_available = false;
  Log(config_, "Update available: " + snapshot_.latest_version + " (current " + snapshot_.current_version + ")");
}

void UpdateController::StartDownload() {
  if (task_kind_ != TaskKind::kNone || !release_ || !asset_) {
    return;
  }
  if (!config_.install_supported) {
    Fail(config_.install_unsupported_reason.empty() ? "Automatic installation is not available in this build."
                                                    : config_.install_unsupported_reason,
         RetryKind::kCheck, false);
    return;
  }

  std::string workspace_error;
  if (!lock_) {
    lock_ = UpdateLock::Acquire(config_.install_dir, workspace_error);
    if (!lock_) {
      Fail(workspace_error, RetryKind::kDownload, false);
      return;
    }
  }
  if (!MakeWorkspace(workspace_error)) {
    Fail(workspace_error, RetryKind::kDownload, false);
    return;
  }
  download_path_ = workspace_ / ("update" + DownloadExtension(asset_->name));
  staging_path_ = workspace_ / "staging";
  backup_path_ = workspace_ / "backup";
  manifest_path_ = workspace_ / "manifest.txt";
  staging_root_ = std::make_shared<std::filesystem::path>();
  worker_phase_ = 0;
  snapshot_.building_locally = false;
  snapshot_.state = UpdateState::kDownloading;
  snapshot_.progress = 0.0f;
  snapshot_.download_speed = 0.0;
  download_started_ = std::chrono::steady_clock::now();
  snapshot_.error.clear();
  snapshot_.retry_available = false;
  task_kind_ = TaskKind::kDownload;

  const UpdateConfig config = config_;
  const ReleaseAsset asset = *asset_;
  const std::optional<ReleaseAsset> checksum_asset = checksum_asset_;
  const std::optional<ReleaseAsset> signature_asset = signature_asset_;
  const std::filesystem::path download_path = download_path_;
  const std::filesystem::path staging_path = staging_path_;
  const std::filesystem::path manifest_path = manifest_path_;
  const std::shared_ptr<std::filesystem::path> staging_root = staging_root_;
  const std::string version = config.local_build_data.empty() ? release_->version.CoreString() : release_->version.ToString();

  const bool started = task_.Start("Downloading update...", [this, config, asset, checksum_asset, signature_asset,
                                                               download_path, staging_path, manifest_path,
                                                               staging_root, version](trg::Task& task) {
    if (!config.local_build_data.empty() && (config.signing_public_key.empty() || config.sha256_override)) {
      return std::string("A source kit requires a signed release manifest.");
    }
    std::string expected;
    if (!config.signing_public_key.empty() && !config.sha256_override) {
      // Nothing is trusted before the manifest's signature checks out against the key this build carries.
      if (!checksum_asset || !signature_asset) {
        return std::string("The release is not signed.");
      }
      std::string sums, signature;
      std::string error = trg::HttpGet(checksum_asset->download_url, sums, &task, HttpOptionsFor(config, 20000, 1ll << 20));
      if (error.empty()) {
        error = trg::HttpGet(signature_asset->download_url, signature, &task, HttpOptionsFor(config, 20000, 4ll << 10));
      }
      if (!error.empty()) {
        return error;
      }
      if (!VerifyReleaseManifest(sums, signature, config.signing_public_key, &error)) {
        return error;
      }
      const auto listed = ParseSha256Sums(sums, &error);
      if (!listed) {
        return error;
      }
      const auto found = listed->find(asset.name);
      if (found == listed->end()) {
        return "The signed release manifest does not list " + asset.name + ".";
      }
      expected = found->second;
    } else if (config.sha256_override && !config.sha256_override->empty()) {
      if (!IsValidSha256(*config.sha256_override)) {
        return std::string("The update test checksum is not valid.");
      }
      expected = NormalizeSha256(*config.sha256_override);
    } else if (const std::optional<std::string> digest = asset.sha256(); digest) {
      expected = *digest;
    } else if (checksum_asset) {
      std::string checksum;
      std::string error = trg::HttpGet(checksum_asset->download_url, checksum, &task,
                                       HttpOptionsFor(config, 20000, 64ll << 10));
      if (!error.empty()) {
        return error;
      }
      if (const std::optional<std::string> checksum_digest = checksum_asset->sha256(); checksum_digest) {
        if (Sha256Hex(checksum) != *checksum_digest) {
          return std::string("The published checksum file does not match its own digest.");
        }
      }
      const std::optional<std::string> parsed = ParseSha256File(checksum);
      if (!parsed) {
        return std::string("The published checksum file is not valid.");
      }
      expected = *parsed;
    } else {
      return std::string("The release does not provide a trusted SHA-256 checksum.");
    }

    trg::HttpOptions download_options = HttpOptionsFor(config, kDownloadTimeoutMs, kMaxDownloadBytes);
    download_options.progress_total = static_cast<long long>(asset.size);
    download_options.max_bytes = static_cast<long long>(asset.size) + (1ll << 20);
    std::string error;
#ifdef _WIN32
    // Reuse at most one retry package. Always revalidate the signed list and the complete file.
    const auto retry = download_path.parent_path().parent_path() / "verified-retry.zip";
    std::error_code retry_ec;
    if (!config.local_build_data.empty() && IsRegularFile(retry) &&
        std::filesystem::file_size(retry,retry_ec)==asset.size && !retry_ec &&
        Sha256FileHex(retry,error)==expected && error.empty()) {
      std::filesystem::rename(retry,download_path,retry_ec);
    }
    error.clear();
    if (!IsRegularFile(download_path))
#endif
    error = trg::DownloadFile(task, asset.download_url, Utf8Path(download_path), download_options);
    if (!error.empty()) {
      return error;
    }

    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(download_path, ec);
    if (ec || size != asset.size) {
      return std::string("The update download is incomplete.");
    }
    std::string hash_error;
    const std::string actual = Sha256FileHex(download_path, hash_error);
    if (actual.empty()) {
      return hash_error;
    }
    if (actual != expected) {
      return std::string("The downloaded update does not match its SHA-256 checksum.");
    }

    worker_phase_ = 1;
    if (config.package_kind == UpdatePackageKind::kZip) {
      ZipLimits limits;
      if (!ExtractZip(download_path, staging_path, limits, error)) {
        return error;
      }
      std::filesystem::path content_root;
#ifdef _WIN32
      if (!config.local_build_data.empty()) {
        const std::vector<std::string> kit_files = {"build-local.ps1", "bootstrap-tools.ps1", "build-kit.json",
                                                   "ssf2t-setup.exe"};
        std::filesystem::path kit;
        if (!ResolveStagingRoot(staging_path, kit_files, kit, error) || !ValidateStaging(kit, kit_files, error)) {
          return error;
        }
        content_root = staging_path.parent_path() / "compiled-runtime";
        worker_phase_ = 2;
        task.Progress(0, 1000);
        if (!BuildVerifiedSourceKit(kit, config.local_build_data, content_root, version,
                                    [&] { return task.cancelled(); },
                                    [&](float progress) { task.Progress(static_cast<long long>(progress * 1000), 1000); },
                                    error)) {
          if (IsRegularFile(retry)) std::filesystem::remove(retry,retry_ec);
          std::filesystem::rename(download_path,retry,retry_ec);
          return error;
        }
        std::filesystem::remove(download_path,ec);
        std::filesystem::remove_all(staging_path,ec);
        if (IsRegularFile(retry)) std::filesystem::remove(retry,retry_ec);
      } else
#endif
      if (!ResolveStagingRoot(staging_path, config.required_staged_files, content_root, error)) {
        return error;
      }
      if (!ValidateStaging(content_root, config.required_staged_files, error)) {
        return error;
      }
      const std::vector<std::string> files = ListStagingFiles(content_root, error);
      if (!error.empty()) {
        return error;
      }
      *staging_root = content_root;
      std::ofstream manifest(manifest_path, std::ios::binary | std::ios::trunc);
      if (!manifest) {
        return std::string("Cannot write the update manifest.");
      }
      for (const std::string& file : files) {
        manifest << file << '\n';
      }
      manifest.close();
      if (!manifest) {
        return std::string("Cannot write the update manifest.");
      }
    }
#ifndef _WIN32
    if (config.package_kind == UpdatePackageKind::kAppImage && !config.local_build_data.empty()) {
      const auto compiled = staging_path.parent_path() / "compiled.AppImage";
      worker_phase_ = 2;
      task.Progress(0, 1000);
      if (!BuildVerifiedSourceAppImage(download_path, config.local_build_data, compiled, version,
                                       [&] { return task.cancelled(); },
                                       [&](float progress) { task.Progress(static_cast<long long>(progress * 1000), 1000); },
                                       error)) {
        return error;
      }
      *staging_root = compiled;
    }
#endif
    return std::string();
  });
  if (!started) {
    task_kind_ = TaskKind::kNone;
    CleanupWorkspace();
    Fail("The update download could not start.", RetryKind::kDownload, false);
  }
}

void UpdateController::FinishDownload(trg::Task::State state, const std::string& error) {
  snapshot_.manual_check = false;
  if (state != trg::Task::State::kDone || !error.empty()) {
    CleanupWorkspace();
    Fail(error.empty() ? "The update download failed." : error, RetryKind::kDownload, false);
    return;
  }
  if (staging_root_ && !staging_root_->empty()) {
    if (config_.package_kind == UpdatePackageKind::kZip) staging_path_ = *staging_root_;
    else if (!config_.local_build_data.empty()) download_path_ = *staging_root_;
  }
  snapshot_.state = UpdateState::kReadyToRestart;
  snapshot_.progress = 1.0f;
  snapshot_.error.clear();
  snapshot_.retry_available = false;
  Log(config_, "Update downloaded and verified: " + snapshot_.latest_version);
}

bool UpdateController::Retry() {
  if (snapshot_.state != UpdateState::kFailed) {
    return false;
  }
  switch (retry_kind_) {
    case RetryKind::kCheck:
      StartCheckForVersion(true, snapshot_.repair);
      return false;
    case RetryKind::kDownload:
      StartDownload();
      return false;
    case RetryKind::kInstall:
      return BeginInstall();
  }
  return false;
}

bool UpdateController::BeginInstall() {
  if (snapshot_.state != UpdateState::kReadyToRestart &&
      !(snapshot_.state == UpdateState::kFailed && retry_kind_ == RetryKind::kInstall)) {
    return false;
  }
  if (!config_.install_supported) {
    snapshot_.state = UpdateState::kFailed;
    snapshot_.error = config_.install_unsupported_reason.empty()
                          ? "Automatic installation is not available in this build."
                          : config_.install_unsupported_reason;
    snapshot_.retry_available = false;
    return false;
  }

  std::string error;
  if (config_.package_kind == UpdatePackageKind::kZip) {
#ifdef _WIN32
    const std::filesystem::path helper_source = config_.install_dir / "trg-updater.exe";
    const std::filesystem::path helper = workspace_ / "trg-updater.exe";
    std::error_code ec;
    std::filesystem::copy_file(helper_source, helper, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
      Fail("The update helper is missing from this installation.", RetryKind::kInstall, false);
      return false;
    }
    UpdateJob job;
    job.parent_pid = CurrentProcessId();
    job.install_dir = config_.install_dir;
    job.staging_dir = staging_path_;
    job.backup_dir = backup_path_;
    job.manifest_file = manifest_path_;
    job.restart_executable = config_.restart_executable;
    job.restart_arguments = config_.restart_arguments;
    job.log_file = workspace_ / "trg-updater.log";
    const std::filesystem::path job_file = workspace_ / "job.txt";
    cleanup_.enabled = false;
    if (!WriteUpdateJob(job_file, job, error)) {
      Fail(error, RetryKind::kInstall, false);
      return false;
    }
    if (!LaunchUpdateHelper(helper, job_file, error)) {
      Fail(error, RetryKind::kInstall, false);
      return false;
    }
    install_started_ = true;
    if (lock_) lock_->Detach();
    Log(config_, "Update helper started");
    return true;
#else
    Fail("The update helper is only used on Windows.", RetryKind::kInstall, false);
    return false;
#endif
  }

  if (!ApplyAppImageUpdate(download_path_, config_.appimage_path, config_.restart_arguments, error)) {
    Fail(error, RetryKind::kInstall, false);
    return false;
  }
  if (!config_.runtime_version_file.empty() && release_) {
    auto pending = config_.runtime_version_file;
    pending += ".update-" + std::to_string(CurrentProcessId());
    std::ofstream version_file(pending, std::ios::binary | std::ios::trunc);
    version_file << release_->version.ToString() << '\n';
    version_file.close();
    std::error_code marker_error;
    if (version_file) std::filesystem::rename(pending, config_.runtime_version_file, marker_error);
    if (!version_file || marker_error) Log(config_, "Could not record the installed runtime version.");
  }
  Log(config_, "Updated AppImage started");
  return true;
}

void UpdateController::Cancel() {
  task_.Cancel();
}

void UpdateController::Poll() {
  if (task_kind_ == TaskKind::kNone) {
    return;
  }
  if (task_.running()) {
    if (task_kind_ == TaskKind::kCheck) {
      snapshot_.state = UpdateState::kChecking;
      snapshot_.progress = task_.fraction();
    } else {
      const int phase = worker_phase_.load(std::memory_order_acquire);
      snapshot_.state = phase == 0 ? UpdateState::kDownloading : UpdateState::kVerifying;
      snapshot_.building_locally = phase == 2;
      snapshot_.progress = task_.fraction();
      const double seconds =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - download_started_).count();
      if (snapshot_.state == UpdateState::kDownloading && seconds > 0.5 && snapshot_.progress > 0.0f) {
        snapshot_.download_speed = double(snapshot_.download_size) * snapshot_.progress / seconds;
      }
    }
    return;
  }

  const TaskKind kind = task_kind_;
  task_kind_ = TaskKind::kNone;
  std::string error;
  const trg::Task::State state = task_.Finish(&error);
  if (kind == TaskKind::kCheck) {
    FinishCheck(state, error);
  } else {
    FinishDownload(state, error);
  }
}

void UpdateController::Fail(std::string error, RetryKind retry, bool check_failure) {
  snapshot_.state = UpdateState::kFailed;
  snapshot_.manual_check = false;
  snapshot_.error = std::move(error);
  snapshot_.progress = -1.0f;
  snapshot_.retry_available = true;
  snapshot_.retry_check = check_failure;
  retry_kind_ = retry;
  Log(config_, "Update error: " + snapshot_.error);
}

bool UpdateController::MakeWorkspace(std::string& error) {
  CleanupWorkspace();
  std::error_code ec;
  const auto root = WorkspaceRoot(config_,ec);
  if (ec || root.empty()) {
    error = "Cannot find a temporary folder for the update.";
    return false;
  }
  const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count();
  std::filesystem::path workspace;
  bool found = false;
  for (int attempt = 0; attempt < 1000; ++attempt) {
    workspace = root / ("trg-update-" + std::to_string(CurrentProcessId()) + "-" + std::to_string(now) +
                        (attempt == 0 ? std::string() : "-" + std::to_string(attempt)));
    if (!std::filesystem::exists(workspace, ec) && !ec) {
      found = true;
      break;
    }
    ec.clear();
  }
  if (!found) {
    error = "Cannot find a free temporary folder for the update.";
    return false;
  }
  if (PathIsWithin(workspace, config_.install_dir) || PathIsWithin(config_.install_dir, workspace)) {
    error = "The update workspace cannot be inside the installation.";
    return false;
  }
  std::filesystem::create_directories(workspace / "staging", ec);
  if (ec) {
    std::filesystem::remove_all(workspace, ec);
    error = "Cannot create the update workspace.";
    return false;
  }
  std::filesystem::create_directories(workspace / "backup", ec);
  if (ec) {
    std::filesystem::remove_all(workspace, ec);
    error = "Cannot create the update workspace.";
    return false;
  }
#ifdef _WIN32
  if (!config_.local_build_data.empty()) std::ofstream(workspace/".hdre-workspace") << CurrentProcessId();
#endif
  workspace_ = workspace;
  cleanup_.path = workspace;
  cleanup_.enabled = true;
  return true;
}

void UpdateController::CleanupWorkspace() {
  if (install_started_) {
    return;
  }
  if (!workspace_.empty()) {
    std::error_code ec;
    std::filesystem::remove_all(workspace_, ec);
  }
  workspace_.clear();
  download_path_.clear();
  staging_path_.clear();
  backup_path_.clear();
  manifest_path_.clear();
  staging_root_.reset();
  cleanup_.path.clear();
  cleanup_.enabled = false;
}

}  // namespace trg::update
