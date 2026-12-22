#include "windows_storage.h"
#include <cassert>
#include <iostream>
using namespace ssf2t::storage;
int main() {
  auto tmp = fs::temp_directory_path()/("hdre-portable-"+std::to_string(GetCurrentProcessId()));
  if (!fs::create_directory(tmp)) return 1;
  if (_wputenv_s(L"LOCALAPPDATA",tmp.c_str())) return 1;
  const Path kit=tmp/"kit",src=Standard(),dir=tmp/"portable";
  if (src!=tmp/"BTr-RJ/HDRemixEnhanced") return 1;
  for(auto folder:{"source","assets","tools"}) fs::create_directories(kit/folder);
  for(auto name:{"source/test","assets/test","tools/test","HDRemixEnhanced.exe","build-kit.json","bootstrap-tools.ps1","build-local.ps1",
      "ssf2t-setup.exe","ssf2t_hd_remix.toml","rexruntime.dll","rexgpu-xenos.dll","msvcp140.dll",
      "msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll","recomplauncher.json"})
    std::ofstream(kit/name)<<"test";
  auto go=[](auto,auto){return true;};
  assert(!fs::exists(dir)&&!fs::exists(src));
  assert(Resolve(kit)==kit/"Data");
  fs::create_directories(Standard());
  assert(Resolve(kit)==kit/"Data");
  assert(Resolve(kit.parent_path())==Standard());
  fs::remove(Standard());
  assert(Create(kit,src,dir,true,false,go).empty());
  assert(Resolve(dir)==dir/"Data");
  assert(!Create(kit,src,dir,true,false,go).empty());
  auto data=dir/"Data";
  const Path slot="aabbccddeeff00112233445566778899";
  for(auto p:{"user/custom_music/packs/test","user/cache","user/logs","game","build-cache/tools"}) fs::create_directories(data/p);
  fs::create_directories(data/"runtime"/slot);
  std::ofstream(data/"runtime/active")<<slot.string();
  std::ofstream(data/"runtime"/slot/"ssf2t_hd_remix.exe")<<"fixture";
  for(auto file:{"user/settings.toml","user/saves.sav","user/custom_music/packs/test/soundtrack.toml","game/default.xex","user/cache/shader","build-cache/tools/test"})std::ofstream(data/file)<<"synthetic";
  for(int i=0;i<6;++i){
    auto log=data/"user/logs"/("installation-123456"+std::to_string(i)+".log");
    std::ofstream(log)<<"old";
    fs::last_write_time(log,fs::file_time_type::clock::now()-std::chrono::hours(24*40));
  }
  std::ofstream(data/"user/logs/failure.log")<<"keep";
  auto usage=Measure(data);
  assert(usage.writable && usage.recoverable==12);
  assert(Logs(data,true)==12 && Logs(data,true)==0);
  assert(fs::exists(data/"user/logs/failure.log"));
  assert(!Create(dir,data,src,false,true,[](auto,auto){return false;}).empty());
  assert(!fs::exists(src));
  assert(Create(dir,data,src,false,true,go).empty());
  assert(Resolve(src/"Launcher")==Standard());
  auto moved=dir.parent_path()/L"Movido \u00e7 \u00e9";
  fs::rename(dir,moved);
  assert(Resolve(moved)==moved/"Data");
  for(auto file:{"user/settings.toml","user/saves.sav","user/custom_music/packs/test/soundtrack.toml","game/default.xex","user/cache/shader","build-cache/tools/test"}){
    assert(fs::file_size(src/file)==9&&fs::file_size(moved/"Data"/file)==9);
  }
  fs::remove_all(tmp);
  std::cout<<"PASS standard, portable, duplicate refused, cleanup, cancellation, migration, Unicode relocation, files intact"<<std::endl;
}
