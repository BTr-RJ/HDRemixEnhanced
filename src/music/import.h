#pragma once
#include "packs.h"
#include "updater/third_party/miniz/miniz.h"
#include <memory>
#include <chrono>
#include <cstdlib>

namespace ssf2t::music {
struct Zip {
  mz_zip_archive z{};
  // Bound miniz's central-directory allocation before it trusts the entry count.
  static constexpr size_t limit=4*MiB;
  Zip() {
    z.m_pAlloc=[](void*,size_t count,size_t width)->void* {
      return width && count<=limit/width ? std::malloc(count*width) : nullptr;
    };
    z.m_pRealloc=[](void*,void* data,size_t count,size_t width)->void* {
      return width && count<=limit/width ? std::realloc(data,count*width) : nullptr;
    };
    z.m_pFree=[](void*,void* data) { std::free(data); };
  }
  Zip(const Zip&)=delete;
  ~Zip() { mz_zip_reader_end(&z); }
};
struct Sink {
  std::ofstream out;
  uint64_t remaining;
  static size_t write(void* opaque,mz_uint64,void const* data,size_t n) {
    auto& dst=*static_cast<Sink*>(opaque);
    if (n>dst.remaining) return 0;
    dst.remaining-=n;
    return dst.out.write(static_cast<const char*>(data),n)?n:0;
  }
};
// A flat ZIP has no paths to normalize. Never use an archive name for the destination.
inline void unpack(const Path& source,const Path& stage) {
  require(fs::is_regular_file(source) && fs::file_size(source)<=512*MiB);
#ifdef _WIN32
  auto* handle=_wfopen(source.c_str(),L"rb");
#else
  auto* handle=fopen(source.c_str(),"rb");
#endif
  std::unique_ptr<FILE,decltype(&fclose)> fp(handle,fclose);
  Zip zip;
  require(handle && mz_zip_reader_init_cfile(&zip.z,handle,0,0));
  unsigned count=mz_zip_reader_get_num_files(&zip.z);
  require(count>1 && count<=slots+1);
  uint64_t total=0;
  std::set<std::string> names;
  for (unsigned i=0;i<count;++i) {
    mz_zip_archive_file_stat st{};
    require(mz_zip_reader_file_stat(&zip.z,i,&st) && !st.m_is_encrypted && !st.m_is_directory);
    std::string name(st.m_filename);
    require(mz_zip_reader_get_filename(&zip.z,i,nullptr,0)==name.size()+1);
    auto type=(st.m_external_attr>>16)&0170000;
    require((!type || type==0100000) && names.insert(name).second);
    require(name=="soundtrack.toml" || audio(name));
    require(st.m_uncomp_size && st.m_uncomp_size<=(name=="soundtrack.toml"?65536:128*MiB));
    require(st.m_comp_size<=512*MiB && st.m_uncomp_size<=200*st.m_comp_size);
    total+=st.m_uncomp_size;
    require(total<=512*MiB);
    Sink sink{std::ofstream(stage/name,std::ios::binary),st.m_uncomp_size};
    require(sink.out && mz_zip_reader_extract_to_callback(&zip.z,i,Sink::write,&sink,0));
    sink.out.close();
    require(sink.out.good() && !sink.remaining);
  }
}
inline void complete(const Pack& p) {
  std::set<Path> expected{p.folder/"soundtrack.toml"};
  for (const auto& [id,t]:p.tracks) expected.insert(t.file);
  require(expected.size()>1);
  for (auto& entry:fs::directory_iterator(p.folder))
    require(safe(entry.path()) && entry.is_regular_file() && expected.erase(entry.path())==1);
  require(expected.empty());
}
enum class Result { Invalid, Conflict, Installed };
inline Result install(const Path& root,const Path& file,const std::string& replace,std::string& id) {
  Path stage;
  bool created=false;
  try {
    fs::create_directories(root);
    require(safe(root));
    fs::create_directories(root/"packs");
    require(safe(root/"packs"));
    stage=root/("import-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    created=fs::create_directory(stage);
    require(created);
    unpack(file,stage);
    auto pack=read(stage);
    complete(pack);
    id=pack.id;
    auto dest=root/"packs"/("pack-"+id);
    auto previous=root/("previous-"+id);
    for (auto& entry:fs::directory_iterator(root/"packs")) {
      if (entry.path()==dest) continue;
      Pack other;
      try { other=read(entry.path()); } catch (...) {continue;}
      require(other.id!=id);
    }
    if (fs::exists(dest)) {
      auto old=read(dest);
      require(old.id==id);
      complete(old);
      if (replace!=id) {fs::remove_all(stage);return Result::Conflict;}
      require(!fs::exists(previous));
      fs::rename(dest,previous);
      try {fs::rename(stage,dest);} catch (...) {fs::rename(previous,dest);throw;}
      std::error_code ec;
      fs::remove_all(previous,ec);
    } else fs::rename(stage,dest);
    return Result::Installed;
  } catch (...) {
    std::error_code ec;
    if (created) fs::remove_all(stage,ec);
    return Result::Invalid;
  }
}
} // namespace ssf2t::music
