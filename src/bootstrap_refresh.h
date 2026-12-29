#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif
#include <vector>

#include "bootstrap_pin.h"
#include "updater/sha256.h"

namespace ssf2t::bootstrap {
namespace fs = std::filesystem;

inline bool Regular(const fs::path& p) {
  std::error_code ec;
  if (!fs::is_regular_file(fs::symlink_status(p, ec))) return false;
#ifdef _WIN32
  if (GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) return false;
#endif
  return fs::canonical(p,ec) == p && !ec;
}

inline std::string Digest(const fs::path& p) {
  std::string error;
  return Regular(p) ? trg::update::Sha256FileHex(p, error) : std::string();
}

// Older launchers update only the compiled runtime. The signed build worker pins a plan to that
// new runtime. A cancelled download never runs it. Files outside the plan stay untouched.
inline bool Refresh(const fs::path& data, std::string_view pin = HDREMIX_BOOTSTRAP_PIN) {
  if (pin.empty()) return true;
  try {
    if (!data.is_absolute() || !trg::update::IsValidSha256(pin)) return false;
    auto work = data / "build-cache";
#ifndef _WIN32
    work /= "linux";
#endif
    const auto stage = work / ("bootstrap-" + std::string(pin));
    const auto receipt = stage / "plan";
    if (!fs::exists(receipt)) return true;
    if (Digest(receipt) != pin) return false;
    std::ifstream input(receipt, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(input)), {});
    if (trg::update::Sha256Hex(text) != pin) return false;
    input.close();
    std::istringstream lines(text);
    std::string directory, row;
    if (!std::getline(lines, directory)) return false;
    const fs::path root = fs::u8path(directory);
    if (!root.is_absolute() || root == root.root_path() || root != fs::canonical(root)) return false;
    struct Entry {
      fs::path src, dst;
      std::string previous, next;
    };
    std::vector<Entry> files;
    while (std::getline(lines, row)) {
      if (row.size() < 131 || row[64] != ' ' || row[129] != ' ') return false;
      const auto name = fs::u8path(row.substr(130));
      if (name.has_root_path() || name != name.lexically_normal() || *name.begin() == "..") return false;
      Entry e{stage / std::to_string(files.size()),root / name,row.substr(0,64),row.substr(65,64)};
      if (Digest(e.src) != e.next || !trg::update::IsValidSha256(e.next)) return false;
      const auto current = Digest(e.dst);
      if (current.empty()) {
        if (e.previous != std::string(64,'0') || fs::symlink_status(e.dst).type()!=fs::file_type::not_found)
          return false;
      } else if (current != e.previous && current != e.next) return false;
      files.push_back(std::move(e));
    }
    if (files.empty()) return false;
#ifdef _WIN32
    if (files.back().dst.filename() != "HDRemixEnhanced.exe" ||
        (files.back().previous != "63e94dc0df4fed51b45f5b31fa2db5c8d4c81438ca71a78a1d8d1e0a2639eafc" &&
         files.back().previous != "fa7cac05156f79866d1bff50fa827345ebf193a19a49fbb24faa3ec7ea6ccb92" &&
         files.back().previous != "3322919e2abb7d2cc8a7f20380bc1f4efc8d91747b6ca4984eeb5a45102e4f2c")) return false;
#else
    if (files.size() != 1 || (files.front().previous != "af49064376f0499d0885f8a15e93940758d9f5f4613943ac48f001ea694097dc" &&
        files.front().previous != "4dd8eef492c9194ad7195e2625b1b4b3225d1dc783efa24a93562fbc6a664415")) return false;
#endif
    // Each replacement is atomic. A retry accepts only the original or exact target digest.
    // Install the launcher last so an interrupted write cannot activate a partial kit.
    for (const auto& e : files) {
      if (Digest(e.dst) == e.next) continue;
      if (fs::weakly_canonical(e.dst.parent_path()) != e.dst.parent_path()) return false;
      fs::create_directories(e.dst.parent_path());
      auto temp=e.dst;
      temp += ".update-" + std::string(pin.substr(0,16));
      if (!fs::exists(temp)) fs::copy_file(e.src,temp,fs::copy_options::none);
      if (Digest(temp) != e.next || fs::hard_link_count(temp) != 1) return false;
      if (e.previous == std::string(64,'0')) {
        if (fs::symlink_status(e.dst).type()!=fs::file_type::not_found) return false;
      } else if (Digest(e.dst) != e.previous) return false;
#ifndef _WIN32
      fs::permissions(temp,fs::perms::owner_exec,fs::perm_options::add);
#endif
      fs::rename(temp,e.dst);
    }
    for (const auto& e : files) if (Digest(e.dst) != e.next) return false;
    fs::remove(receipt);
    for (const auto& e : files) fs::remove(e.src);
    fs::remove(stage);
    return true;
  } catch (const std::exception&) { return false; }
}
}  // namespace ssf2t::bootstrap
