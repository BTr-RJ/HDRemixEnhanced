#include "build_cleanup.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <chrono>

int main(int argc,char** argv) {
  using namespace ssf2t::maintenance;
  if (argc==2) {
    auto u=Inspect(fs::absolute(argv[1]),Action::Scan);
    std::cout << "total=" << u.total << " code=" << u.generated << " intermediate=" << u.objects
              << " tools=" << u.tools << " remaining=" << u.total-u.Reclaimable(true)
              << " incomplete=" << u.incomplete << '\n';
    return u.incomplete?1:0;
  }
  auto root=fs::temp_directory_path()/("hdremix-clean-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  assert(fs::create_directory(root));
  auto work=root/"build-cache";
#ifdef _WIN32
  auto objects=work/"cmake-14.51.1234-10.0.26100.0";
  auto tool=work/"tools/llvm-f229769f11d6";
#else
  work/="linux";
  auto objects=work/"cmake";
  auto tool=work/("focal-"+std::string(64,'a'));
#endif
  auto write=[](Path p) {fs::create_directories(p.parent_path());std::ofstream(p)<<"data";};
  auto lock=work/"build.lock";
  auto code=work/"source/generated/tu/part.cpp";
  auto copy=work/"source/out/codegen/base/temp.bin";
  auto exe=tool/"bin/clang";
  for (auto p:{lock,code,copy,exe,objects/"main.o",work/"generator.sha256"}) write(p);
  std::vector<Path> keep={root/"game/default.xex",root/"game/default.xexp",root/"user/custom_music/packs/a/song.ogg",
    root/"runtime/active",root/"user/settings.toml",root/"user/cache/pipeline",root/"user/online/auth",
    root/"updates/pending",work/"tools/unknown",work/"cmake-personal/notes",work/"source/src/plugin.cpp"};
  for (auto& p:keep) write(p);
  std::error_code ec;
  auto link=objects/"external";
  fs::create_directory_symlink(root/"user",link,ec);
  if(!ec) { assert(!Inside(work,link/"settings.toml")); fs::remove(link); }
  auto scan=Inspect(root,Action::Scan);
  assert(!scan.incomplete && scan.generated==8 && scan.objects==4 && scan.tools==4);
  { BuildLock busy(lock); assert(busy.Held() && Inspect(root,Action::All).incomplete && fs::exists(code)); }
  auto slim=Inspect(root,Action::Objects);
  assert(!slim.incomplete && !fs::exists(code) && !fs::exists(copy) && fs::exists(exe));
  write(code);
  auto full=Inspect(root,Action::All);
  assert(!full.incomplete && !fs::exists(exe) && !fs::exists(code));
  assert(Inspect(root,Action::All).recovered==0);
  for(auto& p:keep) {assert(fs::file_size(p)==4);fs::remove(p);}
  fs::remove(lock);
  std::vector<Path> dirs;
  for(auto& it:fs::recursive_directory_iterator(root)) {assert(it.is_directory()); dirs.push_back(it.path());}
  for(auto it=dirs.rbegin();it!=dirs.rend();++it) fs::remove(*it);
  assert(fs::remove(root));
  std::cout << "Build cleanup: lock, scope, scan, both levels, repeat and preservation passed\n";
}
