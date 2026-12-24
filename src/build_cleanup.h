#pragma once
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace ssf2t::maintenance {
namespace fs = std::filesystem;
using Path = fs::path;
struct Usage {
  uintmax_t total{}, generated{}, objects{}, tools{}, recovered{}, shared_objects{}, shared_tools{};
  bool incomplete{};
  uintmax_t Reclaimable(bool full) const { return generated + objects - shared_objects + (full ? tools - shared_tools : 0); }
};
inline bool Link(const Path& p) {
#ifdef _WIN32
  auto a = GetFileAttributesW(p.c_str());
  return a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT);
#else
  std::error_code ec;
  return fs::is_symlink(p,ec) || ec;
#endif
}
inline bool Inside(const Path& base, const Path& file) {
  auto rel = file.lexically_relative(base);
  if (rel.empty() || rel.is_absolute() || Link(base)) return false;
  auto here = base;
  for (const auto& part : rel) {
    if (part == ".." || Link(here /= part)) return false;
  }
  return true;
}
struct BuildLock {
#ifdef _WIN32
  HANDLE file;
  explicit BuildLock(const Path& p) : file(CreateFileW(p.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                                                        FILE_FLAG_OPEN_REPARSE_POINT,nullptr)) {}
  bool Held() const { return file != INVALID_HANDLE_VALUE; }
  ~BuildLock() { if (Held()) CloseHandle(file); }
#else
  int file;
  explicit BuildLock(const Path& p) : file(open(p.c_str(),O_RDWR|O_NOFOLLOW|O_CLOEXEC)) {
    if (file >= 0 && flock(file,LOCK_EX|LOCK_NB)) { close(file); file = -1; }
  }
  bool Held() const { return file >= 0; }
  ~BuildLock() { if (Held()) close(file); }
#endif
  BuildLock(const BuildLock&) = delete;
};
enum class Action { Scan, Objects, All };
inline Usage Inspect(const Path& root, Action action) {
  Usage result;
  if (!root.is_absolute() || root == root.root_path() || Link(root)) { result.incomplete=true; return result; }
  std::error_code ec;
  if (action==Action::Scan) {
    for (fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
         !ec && it!=end;it.increment(ec)) {
      if (Link(it->path())) { it.disable_recursion_pending(); continue; }
      if (it->is_regular_file(ec)) { auto n=it->file_size(ec); if (!ec) result.total+=n; }
    }
    result.incomplete=bool(ec);
  }
  Path cache=root/"build-cache";
#ifndef _WIN32
  cache/="linux";
#endif
  if (!Inside(root,cache/"build.lock")) { result.incomplete = action!=Action::Scan; return result; }
  BuildLock lock(cache/"build.lock");
  if (!lock.Held()) { result.incomplete=true; return result; }
  auto folder = [&](const Path& dir,uintmax_t& category,bool tool=false) {
    if (!Inside(cache,dir) || !fs::is_directory(dir,ec)) return;
    const bool erase=action==Action::All || (!tool && action==Action::Objects);
    std::vector<Path> directories{dir};
    for (fs::recursive_directory_iterator it(dir,ec),end; !ec && it!=end;it.increment(ec)) {
      auto p=it->path();
      if (Link(p)) {
        it.disable_recursion_pending();
#ifndef _WIN32
        // Linux toolchains contain relative symlinks. Only unlink the directory entry.
        if (tool && erase && fs::is_symlink(p,ec) && Inside(cache,p.parent_path())) fs::remove(p,ec);
#endif
        continue;
      }
      if (it->is_directory(ec)) { if (erase) directories.push_back(p); continue; }
      if (!it->is_regular_file(ec)) continue;
      auto size=it->file_size(ec);
      if (ec) break;
      const auto count=fs::hard_link_count(p,ec);
      if (ec) break;
      category+=size;
      if (count>1) (tool ? result.shared_tools : result.shared_objects)+=size;
      if (erase) {
        if (!Inside(cache,p) || !fs::remove(p,ec)) {result.incomplete=true; break;}
        if (count==1) result.recovered+=size;
      }
    }
    if (ec) result.incomplete=true;
    if (erase) for (auto it=directories.rbegin();it!=directories.rend();++it) {
      if (!Inside(cache,*it) || !fs::remove(*it,ec)) result.incomplete=true;
    }
  };
  // Never traverse the kit, original game, runtime slots, user or update workspace for deletion.
  // Keep the small source mirror and build recipes. Codegen recreates both trees from game/.
  folder(cache/"source/generated",result.generated);
  folder(cache/"source/out/codegen",result.generated);
  if (action!=Action::Scan && Inside(cache,cache/"generator.sha256"))
    if (!fs::remove(cache/"generator.sha256",ec)) result.incomplete=true;
#ifdef _WIN32
  for (fs::directory_iterator it(cache,ec),end;!ec && it!=end;it.increment(ec)) {
    const auto n=it->path().filename().u8string();
    if (n.starts_with(u8"cmake-") && n.size()>6 && n.find_first_not_of(u8"0123456789.-",6)==n.npos)
      folder(it->path(),result.objects);
  }
  for (auto name:{"llvm-f229769f11d6","cmake-81aa9964dbab","ninja-07fc8261b42b"})
    folder(cache/"tools"/name,result.tools,true);
#else
  folder(cache/"cmake",result.objects);
  for (fs::directory_iterator it(cache,ec),end;!ec && it!=end;it.increment(ec)) {
    auto n=it->path().filename().string();
    if (!n.starts_with("focal-") || n.size()!=70 || n.find_first_not_of("0123456789abcdef",6)!=n.npos) continue;
    if (action==Action::All && Inside(cache,it->path()/".ready"))
      if (!fs::remove(it->path()/".ready",ec)) { result.incomplete=true; continue; }
    folder(it->path(),result.tools,true);
  }
#endif
  if (ec) result.incomplete=true;
  return result;
}
}  // namespace ssf2t::maintenance
