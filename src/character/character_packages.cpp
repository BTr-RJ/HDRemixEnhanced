#include "character/character_packages.h"

#include <atomic>
#include <chrono>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#endif
#include "updater/third_party/miniz/miniz.h"
#include <string>
#include <system_error>

#include "updater/sha256.h"

namespace ssf2t::character {
namespace {

std::atomic<bool> g_evil_ryu_ready{false};
std::atomic<bool> g_violent_ken_ready{false};

constexpr char kBothUnavailable[] =
    "Evil Ryu and Violent Ken are unavailable: required character files are missing or damaged.";
constexpr char kEvilRyuUnavailable[] =
    "Evil Ryu is unavailable: required character files are missing or damaged.";
constexpr char kViolentKenUnavailable[] =
    "Violent Ken is unavailable: required character files are missing or damaged.";

}  // namespace

namespace {
namespace fs = std::filesystem;
constexpr std::string_view kReference = "SSF2THDRemix-v0.4.0-windows-x64";

bool PlainDirectory(const fs::path& path) {
  std::error_code ec;
  if (!fs::is_directory(fs::symlink_status(path, ec))) return false;
#ifdef _WIN32
  if (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) return false;
#endif
  return true;
}

bool PlainFile(const fs::path& path) {
  std::error_code ec;
  if (!fs::is_regular_file(fs::symlink_status(path, ec))) return false;
#ifdef _WIN32
  if (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) return false;
#endif
  return true;
}

// Install only known bytes in the selected profile. An interrupted copy cannot
// pass validation. Preserve an unexpected file instead of deleting user data.
bool Store(const fs::path& user, const CharacterPackage& item, std::string_view bytes) {
  if (bytes.size() != item.size || trg::update::Sha256Hex(bytes) != item.sha256) return false;
  const auto folder = CharacterPackageFolder(user);
  std::error_code ec;
  if (!user.is_absolute()) return false;
  if (!PlainDirectory(user)) {
    // On the very first launch neither Data nor user may exist yet. Only
    // create the selected profile when a verified package is available.
    const auto root = user.parent_path();
    if (!PlainDirectory(root)) {
      if (!PlainDirectory(root.parent_path())) return false;
      fs::create_directory(root, ec);
      if (!PlainDirectory(root)) return false;
    }
    fs::create_directory(user, ec);
    if (!PlainDirectory(user)) return false;
  }
  for (const auto& dir : {folder.parent_path(), folder}) {
    fs::create_directory(dir, ec);
    if (!PlainDirectory(dir)) return false;
  }
  const auto dest = folder / item.file;
  const auto stage = folder / (std::string(item.file) + ".installing-" +
                               std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  if (!fs::create_directory(stage, ec)) return false;
  const auto temp = stage / item.file;
  bool written = false;
  {
    std::ofstream out(temp, std::ios::binary);
    out.write(bytes.data(), bytes.size());
    out.close();
    written = out.good();
  }
  const auto commit = [&] {
    if (!written || CheckCharacterPackage(stage, item) != PackageStatus::kValid) return false;
    auto previous = folder / (std::string(item.file) + ".previous");
    const bool replace = fs::symlink_status(dest, ec).type() != fs::file_type::not_found;
    if (replace) {
      if (!PlainFile(dest)) return false;
      if (CheckCharacterPackage(folder, item) == PackageStatus::kValid) return true;
      if (fs::symlink_status(previous, ec).type() != fs::file_type::not_found) {
        previous += "-" + stage.filename().string();
        if (fs::symlink_status(previous, ec).type() != fs::file_type::not_found) return false;
      }
      fs::rename(dest, previous, ec);
      if (ec) return false;
    }
    fs::rename(temp, dest, ec);
    if (!ec) return true;
    if (replace) fs::rename(previous, dest, ec);
    return false;
  };
  const bool ok = commit();
  fs::remove(temp, ec);
  fs::remove(stage, ec);
  return ok;
}

bool CopyKnown(const fs::path& user, const fs::path& file, const CharacterPackage& item) {
  std::error_code ec;
  if (!PlainFile(file) || fs::file_size(file, ec) != item.size) return false;
  std::string data(item.size, '\0');
  std::ifstream input(file, std::ios::binary);
  return input.read(data.data(), data.size()) && Store(user, item, data);
}

}  // namespace

bool InstallCharacterBytes(const fs::path& user, std::string_view name, std::string_view bytes) {
  for (const auto& item : kCharacterPackages)
    if (name == item.file) return Store(user, item, bytes);
  return false;
}

bool ImportCharacterArchive(const fs::path& user, const fs::path& archive) {
  // A player-supplied release only. No networking, execution or general extraction.
  constexpr size_t size = 35740362;
  constexpr auto digest = "6591054b96cdf2338d3a3119930ac4f3b4002a55d47d88f596345170d43de3ed";
  std::error_code ec;
  if (!PlainFile(archive) || fs::file_size(archive, ec) != size) return false;
  std::string contents(size, '\0');
  std::ifstream input(archive, std::ios::binary);
  if (!input.read(contents.data(), size) || trg::update::Sha256Hex(contents) != digest) return false;
  mz_zip_archive zip{};
  if (!mz_zip_reader_init_mem(&zip, contents.data(), contents.size(), 0)) return false;
  const auto folder = CharacterPackageFolder(user);
  bool ok = true;
  for (const auto& item : kCharacterPackages) {
    if (CheckCharacterPackage(folder, item) == PackageStatus::kValid) continue;
    const auto key = std::string(kReference) + "/assets/characters/" + std::string(item.file);
    std::string data(item.size, '\0');
    if (!mz_zip_reader_extract_file_to_mem(&zip, key.c_str(), data.data(), data.size(), MZ_ZIP_FLAG_CASE_SENSITIVE) ||
        !Store(user, item, data)) {
      ok = false;
      break;
    }
  }
  mz_zip_reader_end(&zip);
  return ok;
}

fs::path ResolveCharacterPackages(const fs::path& user, const fs::path& legacy, const fs::path& game) {
  const auto folder = CharacterPackageFolder(user);
  if (user.empty() || !user.is_absolute()) return legacy;
  auto report = InspectCharacterPackages(folder);
  if (report.valid == kCharacterPackages.size()) return folder;
  const auto recover = [&](const fs::path& source) {
    if (source.empty() || !source.is_absolute() || source == folder || !PlainDirectory(source) ||
        !PlainDirectory(source.parent_path())) return;
    for (size_t i = 0; i < kCharacterPackages.size(); ++i) {
      if (report.statuses[i] == PackageStatus::kValid) continue;
      const auto& item = kCharacterPackages[i];
      if (CopyKnown(user, source / item.file, item)) {
        report.statuses[i] = PackageStatus::kValid;
        ++report.valid;
      }
    }
  };
  recover(legacy);
  recover(user / "characters");
  if (!game.empty() && PlainDirectory(game)) {
    recover(CharacterPackageFolder(game));
    recover(game / "characters");
    recover(game);
  }
  // Only inspect slots belonging to this installation. Android's files directory
  // is already the profile root and must never be traversed upwards.
  if (user.filename() == "user" && report.valid < kCharacterPackages.size()) {
    const auto data = user.parent_path();
    recover(CharacterPackageFolder(data));
    const auto runtime = data / "runtime";
    std::error_code ec;
    if (PlainDirectory(runtime)) {
      fs::directory_iterator it(runtime, ec), end;
      for (; !ec && it != end && report.valid < kCharacterPackages.size(); it.increment(ec)) {
        const auto& path = it->path();
        const auto slot = path.filename().u8string();
        if (slot.size() == 32 && slot.find_first_not_of(u8"0123456789abcdef") == slot.npos &&
            PlainDirectory(path)) recover(CharacterPackageFolder(path));
      }
    }
  }
  if (report.valid != kCharacterPackages.size() && !legacy.empty() && legacy.is_absolute()) {
    const auto base = legacy.parent_path().parent_path();
    const auto prior = base / kReference;
    if (PlainDirectory(prior)) recover(CharacterPackageFolder(prior));
    // A previously extracted Linux release has its own usr/bin hierarchy.
    const auto extracted = base / "squashfs-root";
    if (report.valid < kCharacterPackages.size() && PlainDirectory(extracted) &&
        PlainDirectory(extracted / "usr") && PlainDirectory(extracted / "usr/bin"))
      recover(CharacterPackageFolder(extracted / "usr/bin"));
    if (report.valid < kCharacterPackages.size() &&
        ImportCharacterArchive(user, base / (std::string(kReference) + ".zip"))) return folder;
    // An unwritable profile should not hide a valid read-only installation.
    if (report.valid < kCharacterPackages.size() && PlainDirectory(legacy) && PlainDirectory(legacy.parent_path())) {
      const auto existing = InspectCharacterPackages(legacy);
      if (existing.evil_ryu && existing.violent_ken &&
          (!CharacterRequiredPackagesValid(kCharacterPackages, report.statuses, PackageOwner::kEvilRyu) ||
           !CharacterRequiredPackagesValid(kCharacterPackages, report.statuses, PackageOwner::kViolentKen)))
        return legacy;
    }
  }
  return folder;
}

const char* PackageStatusName(PackageStatus status) {
  switch (status) {
    case PackageStatus::kValid: return "valid";
    case PackageStatus::kMissing: return "missing";
    default: return "different from this build";
  }
}

PackageStatus CheckCharacterPackage(const std::filesystem::path& folder, const CharacterPackage& package) {
  const std::filesystem::path file = folder / package.file;
  std::error_code ec;
  if (!PlainFile(file)) return PackageStatus::kMissing;
  const std::uintmax_t size = std::filesystem::file_size(file, ec);
  if (ec) return PackageStatus::kMissing;
  if (size != package.size) return PackageStatus::kDifferent;
  std::string error;
  const std::string hash = trg::update::Sha256FileHex(file, error);
  if (hash.empty()) return PackageStatus::kMissing;
  return trg::update::NormalizeSha256(hash) == package.sha256 ? PackageStatus::kValid : PackageStatus::kDifferent;
}

bool CharacterRequiredPackagesValid(std::span<const CharacterPackage> table, std::span<const PackageStatus> statuses,
                                    PackageOwner owner) {
  for (size_t index = 0; index < table.size(); ++index) {
    const CharacterPackage& package = table[index];
    if (package.need != PackageNeed::kRequired) continue;
    if (package.owner != owner && package.owner != PackageOwner::kBoth) continue;
    if (statuses[index] != PackageStatus::kValid) return false;
  }
  return true;
}

CharacterPackageReport InspectCharacterPackages(const std::filesystem::path& folder) {
  CharacterPackageReport report;
  for (size_t index = 0; index < kCharacterPackages.size(); ++index) {
    report.statuses[index] = CheckCharacterPackage(folder, kCharacterPackages[index]);
    if (report.statuses[index] == PackageStatus::kValid) ++report.valid;
  }
  report.evil_ryu = CharacterRequiredPackagesValid(kCharacterPackages, report.statuses, PackageOwner::kEvilRyu);
  report.violent_ken = CharacterRequiredPackagesValid(kCharacterPackages, report.statuses, PackageOwner::kViolentKen);
  return report;
}

CharacterPackageReport ValidateCharacterPackages(const std::filesystem::path& folder) {
  auto report = InspectCharacterPackages(folder);
  g_evil_ryu_ready.store(report.evil_ryu, std::memory_order_relaxed);
  g_violent_ken_ready.store(report.violent_ken, std::memory_order_relaxed);
  return report;
}

bool EvilRyuPackagesReady() { return g_evil_ryu_ready.load(std::memory_order_relaxed); }

bool ViolentKenPackagesReady() { return g_violent_ken_ready.load(std::memory_order_relaxed); }

const char* CharacterPackageNotice() {
  const bool evil_ryu = EvilRyuPackagesReady();
  const bool violent_ken = ViolentKenPackagesReady();
  if (evil_ryu && violent_ken) return nullptr;
  if (!evil_ryu && !violent_ken) return kBothUnavailable;
  return evil_ryu ? kViolentKenUnavailable : kEvilRyuUnavailable;
}

}  // namespace ssf2t::character
