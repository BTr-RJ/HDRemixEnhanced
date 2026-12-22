#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "updater/update_paths.h"
#include "updater/sha256.h"

namespace ssf2t::storage {
namespace fs = std::filesystem;
using Path = fs::path;
inline Path Standard() {
  wchar_t* value = nullptr;
  size_t length = 0;
  if (_wdupenv_s(&value, &length, L"LOCALAPPDATA") || !value) return {};
  Path root(value);
  std::free(value);
  return root.is_absolute() ? root / L"BTr-RJ/HDRemixEnhanced" : Path{};
}
inline bool Linked(const Path& path) {
  const auto attributes = GetFileAttributesW(path.c_str());
  return attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT);
}
inline Path Resolve(const Path& kit) {
  std::error_code ec;
  const auto marker = kit / "portable.flag";
  if (fs::is_regular_file(marker, ec)) return kit / "Data";
  if (ec && ec != std::errc::no_such_file_or_directory) return {};
  const auto standard = Standard();
  // A pre-0.63 Standard install has no marker. Keep even incomplete installs.
  if (!standard.empty() && (fs::exists(standard, ec) || ec)) return standard;
  if (kit.empty() || !kit.is_absolute() || Linked(kit)) return {};
  const auto data = kit / "Data";
  if (fs::exists(data, ec) && Linked(data)) return {};
  HANDLE flag = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (flag != INVALID_HANDLE_VALUE) {
    CloseHandle(flag);
    return data;
  }
  if (fs::is_regular_file(marker, ec)) return data;
  // Read-only kit: keep Standard available, never silently switch a Portable copy.
  if (fs::exists(data, ec) || ec) return {};
  return standard;
}
inline Path Pick(HWND owner) {
  Path result;
  const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IFileOpenDialog* dialog = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
    if (SUCCEEDED(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                                     FOS_NOCHANGEDIR | FOS_DONTADDTORECENT)) && SUCCEEDED(dialog->Show(owner))) {
      IShellItem* item = nullptr;
      if (SUCCEEDED(dialog->GetResult(&item))) {
        PWSTR path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) result = path;
        CoTaskMemFree(path);
        item->Release();
      }
    }
    dialog->Release();
  }
  if (SUCCEEDED(init)) CoUninitialize();
  return result;
}
inline bool Writable(const Path& folder) {
  if (folder.empty() || Linked(folder)) return false;
  auto probe = folder / (L".hdremix-probe-" + std::to_wstring(GetCurrentProcessId()));
  HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  CloseHandle(file);
  return true;
}
struct Usage {
  uintmax_t game{}, tools{}, cache{}, logs{}, recoverable{}, available{}, temporary{};
  bool writable{};
};
inline bool OldLog(const Path& file) {
  const auto name = file.filename().wstring();
  if (!name.starts_with(L"installation-") || !name.ends_with(L".log") || name.size() <= 17 ||
      name.find_first_not_of(L"0123456789", 13) != name.size()-4) return false;
  std::error_code ec;
  const auto time = fs::last_write_time(file,ec);
  return !ec && time < fs::file_time_type::clock::now() - std::chrono::hours(24 * 30);
}
inline uintmax_t Size(const Path& root) {
  uintmax_t total = 0;
  if (Linked(root)) return 0;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
       !ec && it != end; it.increment(ec)) {
    if (Linked(it->path())) { it.disable_recursion_pending(); continue; }
    if (it->is_regular_file(ec)) {
      auto n = it->file_size(ec);
      if (!ec) total += n;
    }
  }
  return total;
}
// Only closed installation transcripts are disposable. Never traverse player data or links for deletion.
inline uintmax_t Logs(const Path& root, bool clean) {
  const auto logs = root / "user/logs";
  if (Linked(root) || Linked(root/"user") || Linked(logs)) return 0;
  std::error_code ec;
  std::vector<Path> list;
  for (fs::directory_iterator it(logs,ec),end; !ec && it!=end; it.increment(ec)) {
    if (!Linked(it->path()) && it->is_regular_file(ec) && OldLog(it->path())) list.push_back(it->path());
  }
  std::sort(list.begin(),list.end());
  uintmax_t total = 0;
  for (size_t i=0; i+2<list.size(); ++i) {
    auto n = fs::file_size(list[i],ec);
    if (!ec && (!clean || DeleteFileW(list[i].c_str()))) total += n;
  }
  return total;
}
inline Usage Measure(const Path& root) {
  Usage u;
  if (Linked(root)) return u;
  u.writable = Writable(root);
  std::error_code ec;
  auto space = fs::space(root,ec);
  if (!ec) u.available = space.available;
  u.game = Size(root/"game")+Size(root/"runtime");
  u.temporary = Size(root/"updates");
  auto build = Size(root/"build-cache");
  if (!Linked(root/"build-cache")) u.tools = Size(root/"build-cache/tools");
  u.cache = build - (std::min)(build,u.tools);
  if (!Linked(root/"user")) {
    u.cache += Size(root/"user/cache");
    u.logs = Size(root/"user/logs");
  }
  u.recoverable = Logs(root,false);
  return u;
}

// Copy into a new sibling, verify every byte, then publish in one rename. Keep the source for rollback.
template<class Progress>
std::string Create(const Path& kit, const Path& source, const Path& destination,
                   bool portable, bool migrate, Progress progress) {
  using namespace trg::update;
  if (!destination.is_absolute() || !destination.has_relative_path() || source.empty() ||
      PathIsWithin(destination,source) || PathIsWithin(destination,kit) ||
      PathIsWithin(source,destination) || PathIsWithin(kit,destination))
    return "Choose a different folder.";
  std::error_code ec;
  if (fs::exists(destination,ec) || ec) return "Destination already exists. No files were replaced.";
  const auto parent = destination.parent_path();
  if (!portable && destination == Standard()) fs::create_directories(parent,ec);
  if (!Writable(parent)) return "This folder is not writable.";
  const auto stage = parent / (L".hdre-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
  if (!fs::create_directory(stage,ec)) return "This folder is not writable.";
  const auto app = portable ? stage : stage/"Launcher";
  const auto data = portable ? stage/"Data" : stage;
  std::vector<std::pair<Path,Path>> files;
  auto add = [&](const Path& from, const Path& to) {
    if (Linked(from)) throw std::runtime_error("Cannot copy links or inaccessible files.");
    if (fs::is_regular_file(from)) { files.emplace_back(from,to); return; }
    for (const auto& entry:fs::recursive_directory_iterator(from)) {
      if (Linked(entry.path())) throw std::runtime_error("Cannot copy links or inaccessible files.");
      if (entry.is_regular_file()) files.emplace_back(entry.path(),to/entry.path().lexically_relative(from));
    }
  };
  std::string message;
  try {
    for (const auto* file:{"HDRemixEnhanced.exe","build-kit.json","bootstrap-tools.ps1","build-local.ps1",
         "ssf2t-setup.exe","ssf2t_hd_remix.toml","rexruntime.dll","rexgpu-xenos.dll","msvcp140.dll",
         "msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll","recomplauncher.json",
         "source","assets","tools"}) add(kit/file, app/file);
    if (migrate) {
      std::string slot;
      std::ifstream(source/"runtime/active") >> slot;
      if (slot.size()!=32 || slot.find_first_not_of("0123456789abcdef")!=std::string::npos ||
          Linked(source/"runtime") || !IsRegularFile(source/"runtime"/slot/"ssf2t_hd_remix.exe"))
        throw std::runtime_error("No installed runtime to copy.");
      for (auto part:{"game","runtime/active"}) add(source/part,data/part);
      if (Linked(source/"user")) throw std::runtime_error("Cannot copy links or inaccessible files.");
      for (const auto& entry:fs::directory_iterator(source/"user")) {
        if (entry.path().filename()!="logs") add(entry.path(),data/"user"/entry.path().filename());
      }
      add(source/"runtime"/slot,data/"runtime"/slot);
      // Native binaries and generated code can move. CMake/Ninja metadata has absolute paths.
      if (!Linked(source/"build-cache")) {
        for (auto part:{"tools","source","generator.sha256","files.json"}) {
          const auto cache = Path("build-cache")/part;
          if (fs::exists(source/cache)) add(source/cache,data/cache);
        }
      }
    }
    uintmax_t total=0,done=0;
    for (const auto& [from,to]:files) total += fs::file_size(from);
    if (fs::space(parent).available < total) throw std::runtime_error("Not enough free disk space.");
    for (const auto& [from,to]:files) {
      if (!progress(done,total)) throw std::runtime_error("Copy cancelled.");
      fs::create_directories(to.parent_path());
      fs::copy_file(from,to);
      std::string err;
      const auto hash=Sha256FileHex(from,err);
      if (!err.empty() || hash.empty() || hash!=Sha256FileHex(to,err) || !err.empty())
        throw std::runtime_error("File verification failed.");
      done+=fs::file_size(to);
    }
    if (portable) {
      fs::create_directories(data);
      std::ofstream marker(stage/"portable.flag");
      marker << "HD Remix Enhanced\n";
      marker.close();
      if (!marker) throw std::runtime_error("This folder is not writable.");
    }
    if (!MoveFileW(stage.c_str(),destination.c_str())) throw std::runtime_error("Destination already exists. No files were replaced.");
    return {};
  } catch (const fs::filesystem_error&) {
    message="Copy failed. Check permissions, free space and path length.";
  } catch (const std::exception& e) { message=e.what(); }
  // Only discard the staging tree created by this invocation, never the source or an existing destination.
  if (!Linked(stage)) fs::remove_all(stage,ec);
  return message;
}
} // namespace ssf2t::storage
#endif
