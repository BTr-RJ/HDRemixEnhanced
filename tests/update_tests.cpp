// Updater tests: semantic versions, release parsing, SHA-256, ZIP path safety, staging validation, jobs and rollback.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "update_restart_arguments.h"
#include "updater/github_release.h"
#include "updater/install_integrity.h"
#include "updater/install_transaction.h"
#include "updater/json.h"
#include "updater/sha256.h"
#include "updater/third_party/miniz/miniz.h"
#include "updater/update_job.h"
#include "updater/update_lock.h"
#include "updater/update_paths.h"
#include "updater/update_platform.h"
#include "updater/update_zip.h"
#include "updater/url_policy.h"
#include "updater/version.h"

using namespace trg::update;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                 \
  do {                                                              \
    ++g_checks;                                                     \
    if (!(cond)) {                                                  \
      ++g_failures;                                                 \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
    }                                                               \
  } while (0)

class TempDir {
 public:
  TempDir() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() / ("ssf2t-update-tests-" + std::to_string(now));
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  std::filesystem::path path;
};

void WriteFile(const std::filesystem::path& path, const std::string& content) {
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(content.data(), std::streamsize(content.size()));
}

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::string MakeZip(const std::vector<std::pair<std::string, std::string>>& entries) {
  mz_zip_archive archive{};
  if (mz_zip_writer_init_heap(&archive, 0, 0) == MZ_FALSE) {
    return {};
  }
  for (const auto& [name, content] : entries) {
    if (mz_zip_writer_add_mem(&archive, name.c_str(), content.data(), content.size(), MZ_BEST_COMPRESSION) ==
        MZ_FALSE) {
      mz_zip_writer_end(&archive);
      return {};
    }
  }
  void* data = nullptr;
  size_t size = 0;
  if (mz_zip_writer_finalize_heap_archive(&archive, &data, &size) == MZ_FALSE) {
    mz_zip_writer_end(&archive);
    return {};
  }
  std::string result(static_cast<const char*>(data), size);
  mz_free(data);
  mz_zip_writer_end(&archive);
  return result;
}

void TestVersions() {
  std::printf("semantic versions\n");
  const auto v040 = ParseVersion("v0.4.0");
  const auto v040_plain = ParseVersion("0.4.0");
  const auto v0410 = ParseVersion("0.4.10");
  const auto v049 = ParseVersion("0.4.9");
  const auto v050 = ParseVersion("0.5.0");
  const auto v100 = ParseVersion("1.0.0");
  CHECK(v040 && v040_plain && v0410 && v049 && v050 && v100);
  CHECK(*v040 == *v040_plain);
  CHECK(*v040 < *v049);
  CHECK(*v049 < *v0410);
  CHECK(*v040 < *v0410);
  CHECK(*v0410 < *v050);
  CHECK(*v050 < *v100);
  CHECK(v040->CoreString() == "0.4.0");
  CHECK(v100->ToString() == "1.0.0");

  const auto rc = ParseVersion("0.3.2-rc1");
  const auto rc2 = ParseVersion("0.3.2-rc.2");
  const auto rc10 = ParseVersion("0.3.2-rc.10");
  const auto stable = ParseVersion("0.3.2");
  CHECK(rc && rc2 && rc10 && stable);
  CHECK(*rc < *stable);
  CHECK(*rc2 < *rc10);
  const auto with_build = ParseVersion("0.3.2+abc");
  CHECK(with_build && with_build->build == "abc");
  CHECK(with_build && SemanticVersion::Compare(*with_build, *stable) == 0);
  CHECK(ParseVersion("0.3.2-rc1+build.5")->prerelease.size() == 1);

  CHECK(!ParseVersion("1.0"));
  CHECK(!ParseVersion("1.0.0.0"));
  CHECK(!ParseVersion("01.0.0"));
  CHECK(!ParseVersion("1.0.0-"));
  CHECK(!ParseVersion("v"));
  CHECK(ParseVersion("V0.4.1").has_value());
}

void TestReleases() {
  std::printf("release JSON\n");
  constexpr const char* kJson = R"({
    "tag_name": "v0.5.0",
    "draft": false,
    "prerelease": false,
    "html_url": "https://github.com/BTr-RJ/HDRemixEnhanced/releases/tag/v0.5.0",
    "assets": [
      {"name": "HDRemixEnhanced-v0.5.0-windows-x64.zip",
       "browser_download_url": "https://github.com/example/release.zip",
       "size": 123456,
       "digest": "sha256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"},
      {"name": "HDRemixEnhanced-v0.5.0-windows-x64.sha256",
       "browser_download_url": "https://github.com/example/release.zip.sha256",
       "size": 107,
       "digest": "sha256:BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB"}
    ]
  })";

  std::string error;
  const std::optional<Release> release = ParseRelease(kJson, &error);
  CHECK(release.has_value());
  CHECK(error.empty());
  if (!release) {
    return;
  }
  CHECK(release->tag == "v0.5.0");
  CHECK(release->version.CoreString() == "0.5.0");
  CHECK(IsInstallableRelease(*release));
  CHECK(release->html_url.rfind("https://", 0) == 0);
  CHECK(release->assets.size() == 2);
  const ReleaseAsset* asset = FindAsset(*release, "HDRemixEnhanced-v0.5.0-windows-x64.zip");
  CHECK(asset != nullptr);
  CHECK(asset && asset->size == 123456);
  CHECK(asset && asset->sha256() == "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  CHECK(FindAsset(*release, "HDRemixEnhanced-v0.5.1-windows-x64.zip") == nullptr);
  CHECK(FindAsset(*release, "HDRemixEnhanced-v0.5.0-linux-x64.AppImage") == nullptr);

  const std::optional<Release> draft = ParseRelease(R"({
    "tag_name":"v0.5.1","draft":true,"prerelease":false,"assets":[]
  })");
  CHECK(draft && !IsInstallableRelease(*draft));
  const auto public_beta = ParseRelease(R"({
    "tag_name":"v0.50","draft":false,"prerelease":true,"assets":[]
  })");
  CHECK(public_beta && public_beta->version.ToString() == "0.50.0");
  CHECK(public_beta && ReleaseTag(public_beta->version) == "v0.50");
  CHECK(public_beta && IsInstallableRelease(*public_beta, ReleaseChannel::kBeta));
  CHECK(public_beta && IsInstallableRelease(*public_beta, ReleaseChannel::kDev));
  CHECK(public_beta && !IsInstallableRelease(*public_beta, ReleaseChannel::kStable));
  const std::optional<Release> prerelease = ParseRelease(R"({
    "tag_name":"v0.5.1-rc1","draft":false,"prerelease":true,"assets":[]
  })");
  CHECK(prerelease && !IsInstallableRelease(*prerelease));
  const std::optional<Release> prerelease_tag = ParseRelease(R"({
    "tag_name":"v0.5.1-rc1","draft":false,"prerelease":false,"assets":[]
  })");
  CHECK(prerelease_tag && !IsInstallableRelease(*prerelease_tag));

  CHECK(!ParseRelease(R"({"tag_name": 42})").has_value());
  CHECK(!ParseRelease(R"({"tag_name": "not-a-version"})").has_value());
  CHECK(!ParseRelease("[]").has_value());
  CHECK(!ParseRelease("{").has_value());
  CHECK(!ParseRelease(R"({"tag_name":"v0.5.0","assets":{}})").has_value());
  CHECK(!ParseRelease(R"({"tag_name":"v0.5.0","assets":[{"name":"x"}]})").has_value());

  CHECK(ParseSha256Digest("sha256:abc") == std::nullopt);
  CHECK(ParseSha256Digest("md5:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") == std::nullopt);
  CHECK(ParseSha256Digest("SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA") ==
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  CHECK(ParseSha256File("ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789  "
                        "HDRemixEnhanced-v0.5.0-windows-x64.zip\n") ==
        "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789");
  CHECK(ParseSha256File("not-a-hash  HDRemixEnhanced-v0.5.0-windows-x64.zip") == std::nullopt);
}

void TestSha256() {
  std::printf("SHA-256\n");
  CHECK(Sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  const std::string long_text(1000000, 'a');
  CHECK(Sha256Hex(long_text) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  CHECK(Sha256Hex("The quick brown fox jumps over the lazy dog") ==
        "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592");
  CHECK(Sha256Hex("tampered") != Sha256Hex("original"));

  TempDir temp;
  const std::filesystem::path file = temp.path / "hash.bin";
  WriteFile(file, "abc");
  std::string error;
  CHECK(Sha256FileHex(file, error) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(error.empty());
}

void TestZipAndStaging() {
  std::printf("ZIP extraction and staging\n");
  TempDir temp;
  std::string error;

  const std::filesystem::path wrapped_archive = temp.path / "wrapped.zip";
  const std::string wrapped = MakeZip({
      {"HDRemixEnhanced-v0.5.0-windows-x64/ssf2t_hd_remix.exe", "launcher"},
      {"HDRemixEnhanced-v0.5.0-windows-x64/assets/launcher/header-art.png", "art"},
      {"HDRemixEnhanced-v0.5.0-windows-x64/licenses/THIRD-PARTY-LICENSES.txt", "license"},
  });
  CHECK(!wrapped.empty());
  WriteFile(wrapped_archive, wrapped);
  const std::filesystem::path wrapped_staging = temp.path / "wrapped-staging";
  CHECK(ExtractZip(wrapped_archive, wrapped_staging, {}, error));
  std::filesystem::path wrapped_root;
  CHECK(ResolveStagingRoot(wrapped_staging, {"ssf2t_hd_remix.exe"}, wrapped_root, error));
  CHECK(wrapped_root == wrapped_staging / "HDRemixEnhanced-v0.5.0-windows-x64");
  CHECK(ReadFile(wrapped_root / "ssf2t_hd_remix.exe") == "launcher");
  CHECK(ValidateStaging(wrapped_root, {"ssf2t_hd_remix.exe", "assets/launcher/header-art.png"}, error));
  CHECK(ListStagingFiles(wrapped_root, error).size() == 3);

  const std::filesystem::path flat_archive = temp.path / "flat.zip";
  WriteFile(flat_archive, MakeZip({{"ssf2t_hd_remix.exe", "launcher"},
                                   {"assets/launcher/header-art.png", "art"},
                                   {"licenses/THIRD-PARTY-LICENSES.txt", "license"}}));
  const std::filesystem::path flat_staging = temp.path / "flat-staging";
  CHECK(ExtractZip(flat_archive, flat_staging, {}, error));
  std::filesystem::path flat_root;
  CHECK(ResolveStagingRoot(flat_staging, {"ssf2t_hd_remix.exe"}, flat_root, error));
  CHECK(flat_root == flat_staging);

  WriteFile(flat_root / "game" / "default.xex", "game");
  CHECK(!ValidateStaging(flat_root, {"ssf2t_hd_remix.exe"}, error));
  std::filesystem::remove_all(flat_root / "game");

  WriteFile(flat_root / "user_data" / "settings.toml", "settings");
  CHECK(!ValidateStaging(flat_root, {"ssf2t_hd_remix.exe"}, error));
  std::filesystem::remove_all(flat_root / "user_data");

  WriteFile(flat_root / "logs" / "a.log", "log");
  CHECK(!ValidateStaging(flat_root, {"ssf2t_hd_remix.exe"}, error));
  std::filesystem::remove_all(flat_root / "logs");

  CHECK(!ValidateStaging(flat_root, {"missing.exe"}, error));

  const std::vector<std::string> unsafe_names = {
      "../evil",        "C:/evil",          "C:\\evil",     "\\\\server\\share", "a/../../b",
      "a\\..\\b",       "a//b",             "game/default.xex", "game\\default.xex", "user_data/settings.toml",
      "logs/a.log",     "cache/a.bin",      "dlc/a.bin",     "settings.toml",     "a/b.",
      "con",            "C:evil",           "584108A4/a",    "default.xex",
  };
  int rejected = 0;
  for (const std::string& name : unsafe_names) {
    const std::filesystem::path unsafe_archive = temp.path / "unsafe.zip";
    const std::string bytes = MakeZip({{name, "payload"}});
    CHECK(!bytes.empty());
    WriteFile(unsafe_archive, bytes);
    const std::filesystem::path unsafe_staging = temp.path / "unsafe-staging";
    std::filesystem::remove_all(unsafe_staging);
    if (!ExtractZip(unsafe_archive, unsafe_staging, {}, error)) {
      ++rejected;
    }
    CHECK(!std::filesystem::exists(temp.path / "evil"));
  }
  CHECK(rejected == int(unsafe_names.size()));
  CHECK(IsSymlinkZipEntry(0120000u << 16));
  CHECK(!IsSymlinkZipEntry(0100644u << 16));
  CHECK(!IsSymlinkZipEntry(0));

  const std::filesystem::path two_folders = temp.path / "two-folders.zip";
  WriteFile(two_folders, MakeZip({{"one/ssf2t_hd_remix.exe", "one"}, {"two/ssf2t_hd_remix.exe", "two"}}));
  const std::filesystem::path two_staging = temp.path / "two-staging";
  CHECK(ExtractZip(two_folders, two_staging, {}, error));
  std::filesystem::path two_root;
  CHECK(!ResolveStagingRoot(two_staging, {"ssf2t_hd_remix.exe"}, two_root, error));

  const std::filesystem::path dot_archive = temp.path / "dot.zip";
  WriteFile(dot_archive, MakeZip({{"./ssf2t_hd_remix.exe", "launcher"}}));
  const std::filesystem::path dot_staging = temp.path / "dot-staging";
  CHECK(ExtractZip(dot_archive, dot_staging, {}, error));
  CHECK(std::filesystem::exists(dot_staging / "ssf2t_hd_remix.exe"));
}

std::filesystem::path MakeJob(UpdateJob& job, const std::filesystem::path& temp, const std::string& manifest_text) {
  const std::filesystem::path install = temp / "install dir";
  const std::filesystem::path staging = temp / "staging dir";
  const std::filesystem::path backup = temp / "backup dir";
  const std::filesystem::path manifest = temp / "manifest.txt";
  std::filesystem::create_directories(install);
  std::filesystem::create_directories(staging);
  WriteFile(manifest, manifest_text);
  job = {};
  job.parent_pid = 1234;
  job.install_dir = install;
  job.staging_dir = staging;
  job.backup_dir = backup;
  job.manifest_file = manifest;
  job.restart_executable = install / "ssf2t_hd_remix.exe";
  job.log_file = temp / "trg-updater.log";
  return install;
}

void TestJobs() {
  std::printf("update jobs\n");
  TempDir temp;
  UpdateJob job;
  const std::filesystem::path install = MakeJob(job, temp.path, "ssf2t_hd_remix.exe\n");
  WriteFile(install / "ssf2t_hd_remix.exe", "old launcher");
  WriteFile(job.staging_dir / "ssf2t_hd_remix.exe", "launcher");
  job.restart_arguments = {"--user_data_root=with space", "--ssf2t_launcher=true", ""};

  std::string error;
  const std::filesystem::path job_file = temp.path / "job.txt";
  CHECK(WriteUpdateJob(job_file, job, error));
  const std::optional<UpdateJob> read = ReadUpdateJob(job_file, error);
  CHECK(read.has_value());
  if (read) {
    CHECK(read->parent_pid == 1234);
    CHECK(read->install_dir == install);
    CHECK(read->restart_arguments == job.restart_arguments);
  }

  CHECK(ValidateInstallJob(job, error));

  UpdateJob inside = job;
  inside.staging_dir = install / "staging";
  std::filesystem::create_directories(inside.staging_dir);
  CHECK(!ValidateInstallJob(inside, error));

  UpdateJob relative = job;
  relative.manifest_file = "manifest.txt";
  CHECK(!ValidateInstallJob(relative, error));

  UpdateJob outside = job;
  outside.restart_executable = temp.path / "elsewhere.exe";
  CHECK(!ValidateInstallJob(outside, error));

  UpdateJob no_manifest = job;
  no_manifest.manifest_file = temp.path / "missing.txt";
  CHECK(!ValidateInstallJob(no_manifest, error));
}

void TestManifest() {
  std::printf("manifest validation\n");
  TempDir temp;
  UpdateJob job;
  const std::filesystem::path install = MakeJob(job, temp.path, "../evil\n");
  WriteFile(install / "ssf2t_hd_remix.exe", "old launcher");
  WriteFile(job.staging_dir / "ssf2t_hd_remix.exe", "new launcher");
  std::string error;
  InstallOutcome outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kInvalidJob);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "old launcher");

  WriteFile(job.manifest_file, "game/default.xex\n");
  WriteFile(job.staging_dir / "game" / "default.xex", "replacement");
  outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kInvalidJob);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "old launcher");

  WriteFile(job.manifest_file, "missing.dll\n");
  outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kInvalidJob);

  WriteFile(job.manifest_file, "");
  outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kInvalidJob);

  WriteFile(job.manifest_file, "ssf2t_hd_remix.exe\nrexruntime.dll\nssf2t_hd_remix.exe\n");
  WriteFile(job.staging_dir / "rexruntime.dll", "new runtime");
  outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kSuccess);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "new launcher");
  CHECK(ReadFile(install / "rexruntime.dll") == "new runtime");
}

void TestSameVersionReplacement() {
  std::printf("same-version replacement\n");
  TempDir temp;
  UpdateJob job;
  const std::filesystem::path install = MakeJob(job, temp.path, "ssf2t_hd_remix.exe\nrelease-version.txt\n");
  job.restart_executable = install / "ssf2t_hd_remix.exe";
  WriteFile(install / "ssf2t_hd_remix.exe", "DEVELOPMENT_BUILD");
  WriteFile(install / "release-version.txt", "0.4.0");
  WriteFile(install / "user_data" / "settings.toml", "player settings");
  WriteFile(install / "notes.txt", "keep me");
  WriteFile(job.staging_dir / "ssf2t_hd_remix.exe", "PUBLIC_RELEASE");
  WriteFile(job.staging_dir / "release-version.txt", "0.4.0");

  const InstallOutcome outcome = InstallFiles(job, {}, false);
  CHECK(outcome.status == InstallStatus::kSuccess);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "PUBLIC_RELEASE");
  CHECK(ReadFile(install / "release-version.txt") == "0.4.0");
  CHECK(ReadFile(install / "user_data" / "settings.toml") == "player settings");
  CHECK(ReadFile(install / "notes.txt") == "keep me");
}

void TestRollback() {
  std::printf("install and rollback\n");
  TempDir temp;
  UpdateJob job;
  const std::filesystem::path install = MakeJob(job, temp.path, "");
  const std::filesystem::path staging = job.staging_dir;
  const std::filesystem::path manifest = job.manifest_file;
  WriteFile(install / "ssf2t_hd_remix.exe", "old launcher");
  WriteFile(install / "rexruntime.dll", "old runtime");
  WriteFile(install / "user_data" / "settings.toml", "player settings");
  WriteFile(install / "user_data" / "584108A4" / "profile.bin", "profile data");
  WriteFile(install / "game" / "default.xex", "game files");
  WriteFile(install / "game" / "extracted" / "flog_x360.fpg", "game assets");
  WriteFile(install / "logs" / "session.log", "log");
  WriteFile(install / "cache" / "584108A4" / "pipeline.bin", "shader cache");
  WriteFile(install / "custom-notes.txt", "keep me");

  auto stage = [&] {
    WriteFile(staging / "ssf2t_hd_remix.exe", "new launcher");
    WriteFile(staging / "trg-updater.exe", "new helper");
    WriteFile(staging / "rexruntime.dll", "new runtime");
    WriteFile(staging / "assets" / "new" / "data.png", "new nested file");
    WriteFile(manifest, "ssf2t_hd_remix.exe\ntrg-updater.exe\nrexruntime.dll\nassets/new/data.png\n");
  };
  stage();

  int replacements = 0;
  InstallOptions fail;
  fail.replace = [&replacements](const std::filesystem::path& from, const std::filesystem::path& to) {
    ++replacements;
    if (replacements == 3) {
      return false;
    }
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    return !ec;
  };
  InstallOutcome failed = InstallFiles(job, fail, false);
  CHECK(failed.status == InstallStatus::kInstallFailedRolledBack);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "old launcher");
  CHECK(!std::filesystem::exists(install / "trg-updater.exe"));
  CHECK(ReadFile(install / "rexruntime.dll") == "old runtime");
  CHECK(ReadFile(install / "user_data" / "settings.toml") == "player settings");
  CHECK(ReadFile(install / "user_data" / "584108A4" / "profile.bin") == "profile data");
  CHECK(ReadFile(install / "game" / "default.xex") == "game files");
  CHECK(ReadFile(install / "game" / "extracted" / "flog_x360.fpg") == "game assets");
  CHECK(ReadFile(install / "logs" / "session.log") == "log");
  CHECK(ReadFile(install / "cache" / "584108A4" / "pipeline.bin") == "shader cache");
  CHECK(ReadFile(install / "custom-notes.txt") == "keep me");

  stage();
  replacements = 0;
  const InstallOutcome success = InstallFiles(job, {}, false);
  CHECK(success.status == InstallStatus::kSuccess);
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "new launcher");
  CHECK(ReadFile(install / "trg-updater.exe") == "new helper");
  CHECK(ReadFile(install / "rexruntime.dll") == "new runtime");
  CHECK(ReadFile(install / "assets" / "new" / "data.png") == "new nested file");
  CHECK(ReadFile(install / "user_data" / "settings.toml") == "player settings");
  CHECK(ReadFile(install / "user_data" / "584108A4" / "profile.bin") == "profile data");
  CHECK(ReadFile(install / "game" / "default.xex") == "game files");
  CHECK(ReadFile(install / "game" / "extracted" / "flog_x360.fpg") == "game assets");
  CHECK(ReadFile(install / "logs" / "session.log") == "log");
  CHECK(ReadFile(install / "cache" / "584108A4" / "pipeline.bin") == "shader cache");
  CHECK(ReadFile(install / "custom-notes.txt") == "keep me");
}

// A replacement that stops halfway (the helper killed, power lost) leaves the journal; the next start restores the
// previous files from the backup it names.
void TestInterruptedInstall() {
  std::printf("interrupted install journal and recovery\n");
  TempDir temp;
  UpdateJob job;
  const std::filesystem::path install = MakeJob(job, temp.path, "ssf2t_hd_remix.exe\nrexruntime.dll\nnew.dll\n");
  WriteFile(install / "ssf2t_hd_remix.exe", "old launcher");
  WriteFile(install / "rexruntime.dll", "old runtime");
  WriteFile(install / "user_data" / "settings.toml", "player settings");
  WriteFile(job.staging_dir / "ssf2t_hd_remix.exe", "new launcher");
  WriteFile(job.staging_dir / "rexruntime.dll", "new runtime");
  WriteFile(job.staging_dir / "new.dll", "new library");
  CHECK(!InterruptedInstallPending(install));
  CHECK(RecoverInterruptedInstall(install, {}).status == RecoveryStatus::kNothing);

  struct Crash {};
  int replacements = 0;
  bool journal_seen = false;
  InstallOptions crash;
  crash.replace = [&](const std::filesystem::path& from, const std::filesystem::path& to) -> bool {
    journal_seen = journal_seen || InterruptedInstallPending(install);
    if (++replacements == 3) throw Crash{};
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    return !ec;
  };
  bool crashed = false;
  try {
    InstallFiles(job, crash, false);
  } catch (const Crash&) {
    crashed = true;
  }
  CHECK(crashed);
  CHECK(journal_seen);
  CHECK(InterruptedInstallPending(install));
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "new launcher");
  CHECK(ReadFile(install / "rexruntime.dll") == "new runtime");

  // The journal and the backup it names are not the update's to touch, nor a lock to take over.
  CHECK(IsProtectedRelativePath(kInstallJournalName));
  std::string error;
  CHECK(!UpdateLock::Acquire(install, error).has_value());
  CHECK(!error.empty());

  const RecoveryOutcome recovered = RecoverInterruptedInstall(install, {});
  CHECK(recovered.status == RecoveryStatus::kRestored);
  CHECK(recovered.restored == 3);
  CHECK(!InterruptedInstallPending(install));
  CHECK(ReadFile(install / "ssf2t_hd_remix.exe") == "old launcher");
  CHECK(ReadFile(install / "rexruntime.dll") == "old runtime");
  CHECK(!std::filesystem::exists(install / "new.dll"));
  CHECK(ReadFile(install / "user_data" / "settings.toml") == "player settings");
  CHECK(!std::filesystem::exists(job.backup_dir));

  // A completed install removes its journal; a damaged or unsafe journal is refused, not followed.
  CHECK(InstallFiles(job, {}, false).status == InstallStatus::kSuccess);
  CHECK(!InterruptedInstallPending(install));
  WriteFile(InstallJournalPath(install), "trg-update-journal 1\npid 0\nbackup " + Utf8Path(job.backup_dir) +
                                             "\nentry 1 ../outside.dll\nend\n");
  CHECK(RecoverInterruptedInstall(install, {}).status == RecoveryStatus::kFailed);
  WriteFile(InstallJournalPath(install), "trg-update-journal 1\npid 0\nbackup " + Utf8Path(job.backup_dir) +
                                             "\nentry 1 rexruntime.dll\nend\n");
  CHECK(RecoverInterruptedInstall(install, {}).status == RecoveryStatus::kFailed);  // its backup is gone
  CHECK(ReadFile(install / "rexruntime.dll") == "new runtime");
  WriteFile(InstallJournalPath(install), "trg-update-journal 1\npid 0\n");
  CHECK(RecoverInterruptedInstall(install, {}).status == RecoveryStatus::kFailed);
  std::filesystem::remove(InstallJournalPath(install));
}

void TestIntegrity() {
  std::printf("installation integrity\n");
  TempDir temp;
  const std::filesystem::path install = temp.path / "install";
  WriteFile(install / "ssf2t_hd_remix.exe", "launcher");
  WriteFile(install / "assets" / "launcher" / "art.png", "art");
  WriteFile(install / "user_data" / "settings.toml", "player settings");
  IntegrityReport report = CheckInstallIntegrity(install);
  CHECK(!report.has_manifest && !report.intact());

  const std::string list = Sha256Hex("launcher") + "  ssf2t_hd_remix.exe\n" + Sha256Hex("art") +
                           "  assets/launcher/art.png\r\n" + Sha256Hex("x") + "  rexruntime.dll\n";
  WriteFile(install / kInstallManifestName, list);
  report = CheckInstallIntegrity(install);
  CHECK(report.has_manifest && report.error.empty());
  CHECK(report.checked == 3);
  CHECK(report.missing == std::vector<std::string>{"rexruntime.dll"});
  CHECK(report.damaged.empty());
  WriteFile(install / "rexruntime.dll", "x");
  WriteFile(install / "assets" / "launcher" / "art.png", "changed");
  report = CheckInstallIntegrity(install);
  CHECK(report.missing.empty());
  CHECK(report.damaged == std::vector<std::string>{"assets/launcher/art.png"});
  WriteFile(install / "assets" / "launcher" / "art.png", "art");
  CHECK(CheckInstallIntegrity(install).intact());

  // The list never reaches the player's data, the game files or outside the installation.
  std::vector<std::pair<std::string, std::string>> files;
  std::string error;
  const std::string hash = Sha256Hex("x");
  CHECK(!ParseInstallManifest(hash + "  user_data/settings.toml\n", files, error));
  CHECK(!ParseInstallManifest(hash + "  game/default.xex\n", files, error));
  CHECK(!ParseInstallManifest(hash + "  ../outside.dll\n", files, error));
  CHECK(!ParseInstallManifest(hash + "  a.dll\n" + hash + "  a.dll\n", files, error));
  CHECK(!ParseInstallManifest(std::string(64, 'z') + "  a.dll\n", files, error));
  CHECK(!ParseInstallManifest("", files, error));
  CHECK(ParseInstallManifest(hash + "  eos/ssf2t-eos-bridge.dll\n", files, error) && files.size() == 1);
}

// recomplauncher.json (RecompLauncher SDK, format 1): the programs it starts exist in the release and the setup step
// passes the player's two packages to ssf2t-setup.
std::string Collapse(const std::string& text) {
  std::string out;
  for (char c : text) {
    if (c != ' ' && c != '\n' && c != '\r') out += c;
  }
  return out;
}

void TestRecompLauncherManifest() {
  std::printf("recomplauncher.json\n");
  const std::filesystem::path root = std::filesystem::path(SSF2T_SOURCE_DIR);
  const std::string text = ReadFile(root / "recomplauncher.json");
  std::string error;
  const std::optional<json::Value> manifest = json::Parse(text, &error);
  CHECK(manifest && manifest->IsObject());
  if (!manifest || !manifest->IsObject()) return;
  const json::Value* format = manifest->Find("format");
  CHECK(format && format->IsNumber() && format->AsInt64() == 1);
  CHECK(text.find("\"$schema\": \"https://recomplauncher.com/schema/recomplauncher.json\"") != std::string::npos);
  // The source template lists both platforms. Packaging selects only installed entry points.
  CHECK(text.find("\"repo\": \"BTr-RJ/HDRemixEnhanced\"") != std::string::npos);
  CHECK(Collapse(text).find("\"program\":[\"HDRemixEnhanced.exe\",\"AppRun\"]") != std::string::npos);
  CHECK(Collapse(text).find("\"program\":[\"tools/HDRemixEnhanced-sdk.exe\",\"AppRun\"]") != std::string::npos);
  // Everything the game and its setup write goes to {data}, which RecompLauncher keeps through updates.
  CHECK(Collapse(text).find("\"--prepare\",\"--install={data}\"") != std::string::npos);
  CHECK(Collapse(text).find("\"--game={input:game}\",\"--title-update={input:update}\"") != std::string::npos);
  CHECK(Collapse(text).find("\"{data}/game/default.xex\",\"{data}/game/flog_x360.fpg\",\"{data}/game/default.xexp\"") !=
        std::string::npos);
  CHECK(Collapse(text).find("\"start\":{\"program\":[\"HDRemixEnhanced.exe\",\"AppRun\"],\"args\":[]}") != std::string::npos);
  CHECK(text.find("584108A4") != std::string::npos);
  // Both languages through the SDK's generic settings (it has no language feature): each choice writes the TOML string,
  // quotes included, into the settings file the game reads; the file's other keys stay as they are.
  CHECK(Collapse(text).find("\"file\":[{\"path\":\"{data}/user/settings.toml\"}]") != std::string::npos);
  for (const char* key : {"ssf2t_launcher_language", "ssf2t_language"}) {
    for (const char* language : {"en-US", "fr-FR", "de-DE", "it-IT", "es-ES"}) {
      CHECK(Collapse(text).find(std::string("{\"") + key + "\":\"\\\"" + language + "\\\"\"}") != std::string::npos);
    }
    CHECK(Collapse(text).find(std::string("\"defaults\":{\"") + key + "\":\"\\\"en-US\\\"\"}") != std::string::npos);
  }
  CHECK(Collapse(text).find("{\"ssf2t_launcher_language\":\"\\\"pt-BR\\\"\"}") != std::string::npos);
  CHECK(Collapse(text).find("{\"ssf2t_language\":\"\\\"pt-BR\\\"\"}") == std::string::npos);
  CHECK(text.find("\"label\": \"Fran\xC3\xA7" "ais\"") != std::string::npos);
  const std::string package = ReadFile(root / "tools" / "package-release.ps1");
  const std::string check = ReadFile(root / "tools" / "check-release-folder.ps1");
  const std::string linux_policy = ReadFile(root / "tools" / "linux-policy.sh");
  CHECK(linux_policy.find("cp \"$tree/recomplauncher.json\" \"$appdir/\"") != std::string::npos);
  CHECK(linux_policy.find("usr/bin/ssf2t-setup") != std::string::npos);
  CHECK(package.find("'recomplauncher.json'") != std::string::npos && package.find("'ssf2t-setup.exe'") != std::string::npos);
  CHECK(check.find("'recomplauncher.json'") != std::string::npos && check.find("'ssf2t-setup.exe'") != std::string::npos);
  // The game never updates itself under RecompLauncher, which brings the releases.
  CHECK(ReadFile(root / "src" / "update_config.cpp").find("ReleaseSourceConfigured() && !ManagedByRecompLauncher()") !=
        std::string::npos);
}

void TestUpdateLock() {
  std::printf("update lock\n");
  TempDir temp;
  const std::filesystem::path install = temp.path / "install";
  std::filesystem::create_directories(install);
  const std::filesystem::path path = UpdateLock::LockPath(install);
  std::error_code ec;
  std::filesystem::remove(path, ec);
  CHECK(UpdateLock::LockPath(install) == UpdateLock::LockPath(install / "."));
  CHECK(UpdateLock::LockPath(install) != UpdateLock::LockPath(temp.path / "other"));
  std::string error;
  {
    std::optional<UpdateLock> lock = UpdateLock::Acquire(install, error);
    CHECK(lock.has_value());
    CHECK(std::filesystem::exists(path));
  }
  CHECK(!std::filesystem::exists(path));

  // Held by a process that is running (here: this test's parent stands in, any live process works).
  CHECK(ProcessRunning(CurrentProcessId()));
  CHECK(!ProcessRunning(2147483646ul));
  WriteFile(path, "2147483646\n");  // left by a process that is gone: taken over
  {
    std::optional<UpdateLock> lock = UpdateLock::Acquire(install, error);
    CHECK(lock.has_value());
    CHECK(ReadFile(path) == std::to_string(CurrentProcessId()) + "\n");
    lock->Detach();  // handed to the helper: the file stays
  }
  CHECK(std::filesystem::exists(path));
  std::filesystem::remove(path, ec);
}

void TestChannels() {
  std::printf("release channels\n");
  const std::string list = R"([
    {"tag_name": "v1.3.0-dev.2", "prerelease": true, "draft": false, "name": "Dev 2", "body": "dev notes", "assets": []},
    {"tag_name": "v1.2.0-beta.1", "prerelease": true, "draft": false, "assets": []},
    {"tag_name": "v1.4.0", "prerelease": false, "draft": true, "assets": []},
    {"tag_name": "tooling", "prerelease": false, "draft": false, "assets": []},
    {"tag_name": "v1.1.0", "prerelease": false, "draft": false, "name": "Stable", "body": "## Changes\n- fixes",
     "assets": []},
    {"tag_name": "v1.2.0-rc.1", "prerelease": true, "draft": false, "assets": []}
  ])";
  std::string error;
  const auto releases = ParseReleaseList(list, &error);
  CHECK(releases.has_value());
  if (!releases) return;
  CHECK(releases->size() == 5);  // the non-version tag is skipped
  const auto stable = SelectChannelRelease(*releases, ReleaseChannel::kStable);
  const auto beta = SelectChannelRelease(*releases, ReleaseChannel::kBeta);
  const auto dev = SelectChannelRelease(*releases, ReleaseChannel::kDev);
  CHECK(stable && stable->tag == "v1.1.0" && stable->notes == "## Changes\n- fixes" && stable->name == "Stable");
  CHECK(beta && beta->tag == "v1.2.0-rc.1");  // rc sorts after beta; drafts never
  CHECK(dev && dev->tag == "v1.3.0-dev.2" && dev->notes == "dev notes");
  CHECK(!SelectChannelRelease({}, ReleaseChannel::kDev));
  CHECK(ReleaseChannelByName("beta") == ReleaseChannel::kBeta);
  CHECK(!ReleaseChannelByName("live"));
  CHECK(std::string(ReleaseChannelName(ReleaseChannel::kDev)) == "dev");
  CHECK(!ParseReleaseList("{}", &error));

  // The online protocol a release states in its text, for the compatibility warning.
  CHECK(NetplayProtocolFromNotes("Fixes.\n\nNetplay-Protocol: `2`\n") == 2);
  CHECK(NetplayProtocolFromNotes("netplay-protocol:1") == 1);
  CHECK(NetplayProtocolFromNotes("netplay-protocol: none") == -1);
  CHECK(NetplayProtocolFromNotes("no statement") == -1);
  CHECK(stable && stable->netplay_protocol == -1);
}

void TestPackagingNames() {
  std::printf("packaging names\n");
  const std::filesystem::path root = std::filesystem::path(SSF2T_SOURCE_DIR);
  const std::string config = ReadFile(root / "src" / "update_config.cpp");
  const std::string cmake = ReadFile(root / "CMakeLists.txt");
  const std::string windows_package = ReadFile(root / "tools" / "package-release.ps1");
  const std::string linux_package = ReadFile(root / "tools" / "package-linux.sh");
  const std::string launcher = ReadFile(root / "src" / "launcher.cpp");

  // The release source comes from the build (no other project's repository is built in), signed releases only.
  CHECK(config.find("saulob") == std::string::npos);
  CHECK(config.find("\"https://api.github.com/repos/\" + repository + \"/releases/latest\"") != std::string::npos);
  CHECK(config.find("SSF2T_RELEASE_REPOSITORY") != std::string::npos);
  CHECK(config.find("config.signing_public_key = std::string(kUpdatePublicKey);") != std::string::npos);
  CHECK(cmake.find("SSF2T_RELEASE_REPOSITORY") != std::string::npos);
  CHECK(config.find("-windows-x64.zip\"") != std::string::npos);
  CHECK(config.find("-windows-x64.sha256\"") != std::string::npos);
  CHECK(config.find("-windows-x64-bootstrap.zip\"") != std::string::npos);
  CHECK(config.find("-windows-x64-bootstrap.sha256\"") != std::string::npos);
  CHECK(config.find("version.CoreString() + \"-linux-x64.AppImage") != std::string::npos);
  CHECK(config.find("version.CoreString() + \"-linux-x64.sha256") != std::string::npos);
  CHECK(config.find("version.ToString() + \"-linux-x64-bootstrap.AppImage") != std::string::npos);
  CHECK(config.find("version.ToString() + \"-linux-x64-bootstrap.sha256") != std::string::npos);
  CHECK(config.find("config.current_version = SSF2T_PORT_VERSION;") != std::string::npos);
  CHECK(config.find("UpdateRestartArguments(trg::update::CurrentProcessArguments())") != std::string::npos);
  CHECK(config.find("Environment(\"SSF2T_UPDATE_TEST\")") != std::string::npos);
  CHECK(config.find("Environment(\"SSF2T_UPDATE_TEST_") == std::string::npos);
  CHECK(config.find("if (!TestMode()) {") != std::string::npos);
  CHECK(config.find("config.download_url_prefix = \"https://github.com/\" + repository + \"/releases/download/\";") !=
        std::string::npos);
  CHECK(config.find("*value == \"1\"") != std::string::npos);

  CHECK(cmake.find("project(ssf2t_hd_remix VERSION") != std::string::npos);
  CHECK(cmake.find("trg-updater") != std::string::npos);
  CHECK(cmake.find("update_config.cpp") != std::string::npos);
  CHECK(windows_package.find("HDRemixEnhanced-v$Version-windows-x64") != std::string::npos);
  CHECK(windows_package.find("trg-updater.exe") != std::string::npos);
  CHECK(windows_package.find("project\\(\\s*ssf2t_hd_remix\\s+VERSION") != std::string::npos);
  CHECK(linux_package.find("HDRemixEnhanced-v$VERSION-linux-x64") != std::string::npos);
  CHECK(linux_package.find("project\\([[:space:]]*ssf2t_hd_remix[[:space:]]+VERSION") != std::string::npos);

  CHECK(launcher.find("ui.Info(\"Installed version\", (update.current_version == SSF2T_PORT_VERSION ? kPortDisplayVersion.data() : update.current_version.c_str()))") != std::string::npos);
  CHECK(launcher.find("ui.Info(\"Port version\", kPortDisplayVersion.data())") != std::string::npos);
  CHECK(launcher.find("\"0.1.0\"") == std::string::npos);
  CHECK(config.find("\"0.1.0\"") == std::string::npos);

  for (const char* leaf : {"install_transaction.cpp", "update_job.cpp", "helper_main.cpp"}) {
    const std::string source = ReadFile(root / "src" / "updater" / leaf);
    CHECK(!source.empty());
    CHECK(source.find("SemanticVersion") == std::string::npos);
    CHECK(source.find("ParseVersion") == std::string::npos);
  }
}

void TestRestartArguments() {
  std::printf("restart arguments\n");
  const std::vector<std::string> cleaned = ssf2t::UpdateRestartArguments(
      {"--user_data_root=C:/with space", "--ssf2t_skip_launcher=true", "--ssf2t_launcher=false", "--ssf2t_launcher",
       "--ssf2t_launcher_x=5", "--game_data_root=D:/game"});
  const std::vector<std::string> expected = {"--user_data_root=C:/with space", "--ssf2t_launcher_x=5",
                                             "--game_data_root=D:/game", "--ssf2t_launcher=true"};
  CHECK(cleaned == expected);
  CHECK(ssf2t::UpdateRestartArguments({}) == std::vector<std::string>{"--ssf2t_launcher=true"});
  CHECK(!ssf2t::IsLauncherVisibilityArgument("--ssf2t_launcher_width=1"));
  CHECK(ssf2t::IsLauncherVisibilityArgument("--ssf2t_skip_launcher"));
}

void TestUrlPolicy() {
  std::printf("url policy\n");
  const std::vector<std::string> hosts = GitHubReleaseHosts();
  const std::string prefix = "https://github.com/BTr-RJ/HDRemixEnhanced/releases/download/";
  CHECK(UrlHostAllowed("https://api.github.com/repos/BTr-RJ/HDRemixEnhanced/releases/latest", hosts));
  CHECK(UrlHostAllowed("https://release-assets.githubusercontent.com/github-production-release-asset/1?sig=a", hosts));
  CHECK(UrlHostAllowed("https://objects.githubusercontent.com/x", hosts));
  CHECK(UrlHostAllowed("HTTPS://GitHub.com:443/BTr-RJ", hosts));
  CHECK(!UrlHostAllowed("http://github.com/BTr-RJ", hosts));
  CHECK(!UrlHostAllowed("https://example.com/github.com", hosts));
  CHECK(!UrlHostAllowed("https://github.com.example.com/x", hosts));
  CHECK(!UrlHostAllowed("https://github.com@example.com/x", hosts));
  CHECK(!UrlHostAllowed("https://github.com:8443/x", hosts));
  CHECK(!UrlHostAllowed("https://github.com\\@example.com/x", hosts));
  CHECK(!UrlHostAllowed("https://", hosts));
  CHECK(!UrlHostAllowed("https://github.com/x", {}));

  CHECK(UrlAllowed(prefix + "v0.5.0/HDRemixEnhanced-v0.5.0-windows-x64.zip", hosts, prefix));
  CHECK(!UrlAllowed("https://github.com/someone/else/releases/download/v1/HDRemixEnhanced-v1-windows-x64.zip", hosts,
                    prefix));
  CHECK(!UrlAllowed("https://objects.githubusercontent.com/HDRemixEnhanced-v0.5.0-windows-x64.zip", hosts, prefix));

  // Every redirect hop goes back through the policy instead of being followed by WinHTTP or curl.
  const std::filesystem::path root = std::filesystem::path(SSF2T_SOURCE_DIR);
  const std::filesystem::path trg = root / "third_party" / "trg-launcher";
  const std::string download_h = ReadFile(trg / "include" / "trg" / "download.h");
  const std::string download = ReadFile(trg / "src" / "download.cpp");
  CHECK(download_h.find("std::function<bool(const std::string& url)> allow_url;") != std::string::npos);
  CHECK(download.find("WINHTTP_OPTION_REDIRECT_POLICY_NEVER") != std::string::npos);
  CHECK(download.find("--max-redirs 0") != std::string::npos);
  CHECK(download.find("if (!options.allow_url(current)) {") != std::string::npos);
  const std::string controller =
      ReadFile(root / "src" / "updater" / "update_controller.cpp");
  CHECK(controller.find("options.allow_url = ") != std::string::npos);
  CHECK(controller.find("IsHttpsUrl") == std::string::npos);
}

void TestPaths() {
  std::printf("path safety\n");
  CHECK(IsSafeRelativePath("ssf2t_hd_remix.exe"));
  CHECK(IsSafeRelativePath("trg-updater.exe"));
  CHECK(IsSafeRelativePath("assets/launcher/header-art.png"));
  CHECK(IsSafeRelativePath("./ssf2t_hd_remix.exe"));
  CHECK(IsSafeRelativePath("HDRemixEnhanced-v0.5.0-windows-x64/ssf2t_hd_remix.exe"));
  CHECK(!IsSafeRelativePath("../ssf2t_hd_remix.exe"));
  CHECK(!IsSafeRelativePath("/absolute"));
  CHECK(!IsSafeRelativePath("C:/ssf2t_hd_remix.exe"));
  CHECK(!IsSafeRelativePath("\\\\server\\share"));
  CHECK(!IsSafeRelativePath("a//b"));
  CHECK(!IsSafeRelativePath("a/./../b"));
  CHECK(IsProtectedRelativePath("game/default.xex"));
  CHECK(IsProtectedRelativePath("game/extracted/flog_x360.fpg"));
  CHECK(IsProtectedRelativePath("game/extracted/default.xex"));
  CHECK(IsProtectedRelativePath("game/default.xexp"));
  CHECK(IsProtectedRelativePath("default.xexp"));
  CHECK(IsProtectedRelativePath("user_data/584108A4/savegames.dat"));
  CHECK(IsProtectedRelativePath("savegames.dat"));
  CHECK(IsProtectedRelativePath("game-install-temp/default.xex"));
  CHECK(IsProtectedRelativePath("game-install-backup/default.xex"));
  CHECK(IsProtectedRelativePath("user_data/settings.toml"));
  CHECK(IsProtectedRelativePath("user_data/584108A4/profile.bin"));
  CHECK(IsProtectedRelativePath("logs/a.log"));
  CHECK(IsProtectedRelativePath("cache/584108A4/a.bin"));
  CHECK(IsProtectedRelativePath("content/foo"));
  CHECK(IsProtectedRelativePath("screenshots/a.png"));
  CHECK(IsProtectedRelativePath("settings.toml"));
  CHECK(IsProtectedRelativePath("settings.toml.bak"));
  CHECK(IsProtectedRelativePath("settings.toml.invalid"));
  CHECK(IsProtectedRelativePath("584108A4/profile.bin"));
  CHECK(IsProtectedRelativePath("default.xex"));
  CHECK(IsProtectedRelativePath("flog_x360.fpg"));
  CHECK(IsProtectedRelativePath("user_data.migrating/a"));
  CHECK(IsProtectedRelativePath("save/a.sav"));
  CHECK(!IsProtectedRelativePath("ssf2t_hd_remix.exe"));
  CHECK(!IsProtectedRelativePath("trg-updater.exe"));
  CHECK(!IsProtectedRelativePath("rexruntime.dll"));
  CHECK(!IsProtectedRelativePath("rexgpu-xenos.dll"));
  CHECK(!IsProtectedRelativePath("ssf2t_hd_remix.toml"));
  CHECK(!IsProtectedRelativePath("assets/launcher/header-art.png"));
  CHECK(!IsProtectedRelativePath("assets/characters/ultra_portraits.bin"));
  CHECK(!IsProtectedRelativePath("licenses/THIRD-PARTY-LICENSES.txt"));
  CHECK(!IsProtectedRelativePath("README.txt"));
  CHECK(!IsProtectedRelativePath("LICENSE"));
}

void TestAppImageTarget() {
  std::printf("the updater replaces only the AppImage the running program was started from\n");
  TempDir dir;
  const std::filesystem::path root = dir.path;
  const std::filesystem::path appimage = root / "HDRemixEnhanced-v0.7.0-linux-x64.AppImage";
  WriteFile(appimage, "appimage");
  const std::filesystem::path mount = root / "mount";
  const std::filesystem::path program = mount / "usr" / "bin" / "ssf2t_hd_remix";
  std::filesystem::create_directories(program.parent_path());
  WriteFile(program, "program");
  CHECK(IsRunningAppImage(appimage, mount, program));

  const std::filesystem::path extracted = root / ".extract" / "squashfs-root";
  const std::filesystem::path extracted_program = extracted / "usr" / "bin" / "ssf2t_hd_remix";
  std::filesystem::create_directories(extracted_program.parent_path());
  WriteFile(extracted_program, "program");
  CHECK(IsRunningAppImage(appimage, extracted, extracted_program));

  const std::filesystem::path build = root / "build" / "ssf2t_hd_remix";
  std::filesystem::create_directories(build.parent_path());
  WriteFile(build, "program");
  CHECK(!IsRunningAppImage(appimage, mount, build));

  const std::filesystem::path other = root / "Other-v1.0.0-linux-x64.AppImage";
  WriteFile(other, "other");
  CHECK(!IsRunningAppImage(other, mount, program));
  const std::filesystem::path empty_version = root / "HDRemixEnhanced-v-linux-x64.AppImage";
  WriteFile(empty_version, "other");
  CHECK(!IsRunningAppImage(empty_version, mount, program));
  const std::filesystem::path odd_version = root / "HDRemixEnhanced-vx-linux-x64.AppImage";
  WriteFile(odd_version, "other");
  CHECK(!IsRunningAppImage(odd_version, mount, program));

  const std::filesystem::path inside = mount / "HDRemixEnhanced-v0.7.0-linux-x64.AppImage";
  WriteFile(inside, "appimage");
  CHECK(!IsRunningAppImage(inside, mount, program));

  CHECK(!IsRunningAppImage({}, mount, program));
  CHECK(!IsRunningAppImage(appimage, {}, program));
  CHECK(!IsRunningAppImage(appimage, mount, {}));
  CHECK(!IsRunningAppImage(appimage, root / "not-a-mount", program));
}

#ifdef _WIN32
void TestSourceKitBuildWorker() {
  std::printf("the source kit worker stages a local build without replacing a running version\n");
  TempDir dir;
  const auto kit = dir.path / "source kit";
  const auto data = dir.path / "player data";
  const auto live = data / "runtime" / "old" / "ssf2t_hd_remix.exe";
  const auto script = kit / "build-local.ps1";
  WriteFile(live, "old version");
  WriteFile(script, R"(param($DataRoot,$StageDirectory,$ExpectedVersion)
if($ExpectedVersion -ne '0.4.1' -or !(Test-Path (Join-Path $DataRoot 'runtime/old/ssf2t_hd_remix.exe'))){exit 1}
[IO.Directory]::CreateDirectory($StageDirectory) | Out-Null
[IO.File]::WriteAllText((Join-Path $StageDirectory 'ssf2t_hd_remix.exe'),'new version')
Write-Host 'progress 0.950 Validating'
exit 0
)");
  const auto pending = dir.path / "success" / "compiled";
  std::filesystem::create_directories(pending.parent_path());
  std::string error;
  float measured = 0.0f;
  CHECK(BuildVerifiedSourceKit(kit, data, pending, "0.4.1", [] { return false; },
                               [&](float progress) { measured = progress; }, error));
  CHECK(measured > 0.9f);
  CHECK(ReadFile(pending / "ssf2t_hd_remix.exe") == "new version");
  CHECK(ReadFile(live) == "old version");

  WriteFile(script, "param($DataRoot,$StageDirectory,$ExpectedVersion)\nexit 13\n");
  const auto failed = dir.path / "failure" / "compiled";
  std::filesystem::create_directories(failed.parent_path());
  CHECK(!BuildVerifiedSourceKit(kit, data, failed, "0.4.1", [] { return false; }, [](float) {}, error));
  CHECK(!std::filesystem::exists(failed));
  CHECK(ReadFile(live) == "old version");
}
#else
void TestSourceKitBuildWorker() {
  TempDir dir;
  const auto kit = dir.path / "verified kit.AppImage";
  const auto data = dir.path / "player data";
  const auto active = data / "runtime" / "HDRemixEnhanced.AppImage";
  const auto staged = dir.path / "success" / "compiled.AppImage";
  WriteFile(active, "old runtime");
  WriteFile(kit, R"(#!/bin/sh
set -eu
[ "$1" = --appimage-extract-and-run ] && [ "$2" = --prepare ]
[ "$5" = --expected-version=0.4.1-beta.1 ]
test -f "${3#--install=}/runtime/HDRemixEnhanced.AppImage"
printf 'new runtime' > "${4#--stage=}"
printf 'progress 0.945 Validating\n'
)");
  std::filesystem::create_directories(staged.parent_path());
  std::string error;
  float measured = 0;
  CHECK(BuildVerifiedSourceAppImage(kit, data, staged, "0.4.1-beta.1", [] { return false; },
                                    [&](float progress) { measured = progress; }, error));
  CHECK(measured > 0.9f);
  CHECK(ReadFile(staged) == "new runtime");
  CHECK(ReadFile(active) == "old runtime");

  const auto failed = dir.path / "failure" / "compiled.AppImage";
  std::filesystem::create_directories(failed.parent_path());
  WriteFile(kit, "#!/bin/sh\nprintf 'simulated compiler failure\\n'\nexit 13\n");
  CHECK(!BuildVerifiedSourceAppImage(kit, data, failed, "0.4.1-beta.1", [] { return false; }, [](float) {}, error));
  CHECK(error.find("simulated compiler failure") != std::string::npos);
  CHECK(!std::filesystem::exists(failed));
  CHECK(ReadFile(active) == "old runtime");

  const auto cancelled = dir.path / "cancelled" / "compiled.AppImage";
  std::filesystem::create_directories(cancelled.parent_path());
  WriteFile(kit, "#!/bin/sh\nsleep 30\n");
  CHECK(!BuildVerifiedSourceAppImage(kit, data, cancelled, "0.4.1-beta.1", [] { return true; }, [](float) {}, error));
  CHECK(error.find("cancelled") != std::string::npos);
  CHECK(ReadFile(active) == "old runtime");
}
#endif

}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  if (argc == 2 && std::string_view(argv[1]) == "--source-kit") {
    TestSourceKitBuildWorker();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
  }
  TestVersions();
  TestReleases();
  TestSha256();
  TestZipAndStaging();
  TestJobs();
  TestManifest();
  TestSameVersionReplacement();
  TestRollback();
  TestInterruptedInstall();
  TestIntegrity();
  TestRecompLauncherManifest();
  TestUpdateLock();
  TestChannels();
  TestPackagingNames();
  TestRestartArguments();
  TestUrlPolicy();
  TestPaths();
  TestAppImageTarget();
  TestSourceKitBuildWorker();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
