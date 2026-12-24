#pragma once
#include "import.h"
#include <cstdio>
#include <sstream>

// Operations shared by Marquee and the Android document picker. Only the manifest
// is replaced. Unchanged tracks are neither transcoded nor copied to a staging tree.
namespace ssf2t::music::editor {
inline std::string key(unsigned i) {
  require(i<slots);
  return std::string("bgm_")+(i<10?"0":"")+std::to_string(i);
}
inline const char* hint(unsigned id) {
  switch (id) {
    case 1:return "Casual";
    case 2:return "Training";
    case 3:return "E. Honda";
    case 5:return "Chun-Li";
    case 7:return "Zangief";
    case 13:return "Ryu / Fei Long";
    case 19:return "bgm_03 (low health)";
    case 21:return "bgm_05 (low health)";
    case 23:return "bgm_07 (low health)";
    case 29:return "bgm_13 (low health)";
    case 33:return "Ken / Violent Ken";
    case 35:return "Ryu / Evil Ryu";
    case 52:case 67:return "Character select";
    case 53:return "Fight intro";
    case 54:return "Results";
    case 55:case 57:return "Arcade";
    case 72:return "Title / menus / lobby";
    default:return nullptr;
  }
}
inline std::string stamp() {
  return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
}
inline void validateName(const std::string& s) {
  require(!s.empty() && s.size()<=256 && s.find_first_not_of(" ")!=s.npos);
  for (unsigned char c:s) require(c>=32 && c!=127);
}
inline Pack load(const Path& root,const std::string& id) {
  require(token(id) && safe(root/"packs"));
  for (const auto& p:scan(root,true)) if (p.id==id) return p;
  throw std::runtime_error("Unavailable pack");
}
inline toml::table manifest(const Pack& p) {
  std::ifstream input(p.folder/"soundtrack.toml",std::ios::binary);
  auto table=toml::parse(input);
  require(table["id"].value_or(std::string{})==p.id && table["tracks"].is_table());
  return table;
}
inline void commit(const Path& dir,toml::table& table) {
  const auto tmp=dir/(".edit-"+stamp());
  require(safe(dir) && !fs::exists(tmp) && !fs::is_symlink(tmp));
  try {
    std::ofstream output(tmp,std::ios::binary);
    output<<table<<"\n";
    output.close();
    require(output.good() && fs::file_size(tmp)<=65536);
    fs::rename(tmp,dir/"soundtrack.toml");
  } catch (...) { std::error_code ec;fs::remove(tmp,ec);throw; }
}
inline std::string create(const Path& root,const std::string& name) {
  validateName(name);
  fs::create_directories(root);
  require(safe(root));
  fs::create_directories(root/"packs");
  require(safe(root/"packs"));
  auto id="local_"+stamp();
  auto dir=root/"packs"/("pack-"+id);
  require(fs::create_directory(dir));
  try {
    toml::table table{{"schema_version",1},{"id",id},{"name",name},{"editor_draft",true},{"tracks",toml::table{}}};
    commit(dir,table);
    return id;
  } catch (...) {std::error_code ec;fs::remove(dir,ec);throw;}
}
inline void renamePack(const Pack& p,const std::string& name) {
  validateName(name);
  auto doc=manifest(p);
  doc.insert_or_assign("name",name);
  commit(p.folder,doc);
}
inline bool sameFile(const Path& a,const Path& b) {
  if (fs::file_size(a)!=fs::file_size(b)) return false;
  if (fs::equivalent(a,b)) return true;
  std::ifstream x(a,std::ios::binary),y(b,std::ios::binary);
  std::array<char,32768> u,v;
  while (x && y) {
    x.read(u.data(),u.size());y.read(v.data(),v.size());
    if (x.gcount()!=y.gcount() || !std::equal(u.begin(),u.begin()+x.gcount(),v.begin())) return false;
  }
  return x.eof() && y.eof();
}
// Check all references, including entries whose missing/invalid audio uses fallback.
inline bool referenced(const toml::table& tracks,const std::string& name) {
  for (auto&& [k,v]:tracks)
    if (v.is_table() && (*v.as_table())["file"].value_or(std::string{})==name) return true;
  return false;
}
inline void change(const Pack& p,unsigned slot,Track t,bool restore=false) {
  const auto k=key(slot);
  auto doc=manifest(p);
  auto& tracks=*doc["tracks"].as_table();
  std::string old=tracks[k]["file"].value_or(std::string{});
  Path added;
  try {
    if (restore) tracks.erase(k);
    else {
      require(std::isfinite(t.volume) && t.volume>=0 && t.volume<=1);
      require((!t.begin && !t.end) || (t.begin>=0 && t.begin<t.end && t.end<=3600000));
      auto ext=t.file.extension().string();
      for (char& c:ext) if (c>='A' && c<='Z') c+='a'-'A';
      require(audio("new"+ext) && fs::is_regular_file(t.file) && !fs::is_symlink(t.file));
      auto size=fs::file_size(t.file);
      require(size && size<=128*MiB);
      std::set<Path> used;
      Path selected;
      uint64_t bytes=0;
      for (auto& [i,track]:p.tracks) {
        if (i!=slot && used.insert(track.file).second) bytes+=fs::file_size(track.file);
        if (selected.empty() && track.file.extension()==ext && sameFile(track.file,t.file)) selected=track.file;
      }
      if (selected.empty() && t.file.parent_path()==p.folder && audio(t.file.filename().string())) selected=t.file;
      if (selected.empty() || !used.count(selected)) bytes+=size;
      require(bytes<=512*MiB);
      if (selected.empty()) {
        selected=p.folder/(k+"_"+stamp()+ext);
        require(!fs::exists(selected) && !fs::is_symlink(selected));
        added=selected;
        require(fs::copy_file(t.file,added) && fs::file_size(added)==size);
      }
      toml::table row{{"file",selected.filename().string()},{"volume",double(t.volume)}};
      if (t.end) { row.insert("loop_start_ms",t.begin);row.insert("loop_end_ms",t.end); }
      tracks.insert_or_assign(k,std::move(row));
    }
    if (tracks.empty()) doc.insert_or_assign("editor_draft",true);
    else doc.erase("editor_draft");
    commit(p.folder,doc);
  } catch (...) { std::error_code ec;if (!added.empty()) fs::remove(added,ec);throw; }
  if (audio(old) && !referenced(tracks,old)) {
    std::error_code ec;
    auto file=p.folder/old;
    if (fs::is_regular_file(fs::symlink_status(file,ec))) fs::remove(file,ec);
  }
}
inline void erasePack(const Path& root,const Pack& p) {
  require(p.folder.parent_path()==root/"packs" && safe(p.folder));
  if (!p.tracks.empty()) complete(p);
  else for (auto& entry:fs::directory_iterator(p.folder)) require(entry.path().filename()=="soundtrack.toml");
  auto state=selection(root);
  if (state.id==p.id) require(save(root,{false,"",state.gain}));
  const auto retired=root/("removed-"+stamp());
  require(!fs::exists(retired));
  fs::rename(p.folder,retired);
  std::set<Path> files;
  for (auto& [slot,t]:p.tracks) files.insert(t.file.filename());
  for (const auto& file:files) fs::remove(retired/file);
  fs::remove(retired/"soundtrack.toml");
  fs::remove(retired);
}
inline void exportZip(const Pack& p,const Path& dest) {
  require(!p.tracks.empty() && !fs::exists(dest) && !fs::is_symlink(dest));
  std::set<Path> files{p.folder/"soundtrack.toml"};
  for (auto& [i,t]:p.tracks) files.insert(t.file);
  auto tmp=dest.parent_path()/("export-"+stamp()+".tmp");
  require(!fs::exists(tmp) && !fs::is_symlink(tmp));
  auto open=[](const Path& file,bool write) {
#ifdef _WIN32
    auto* fp=_wfopen(file.c_str(),write?L"wb":L"rb");
#else
    auto* fp=fopen(file.c_str(),write?"wb":"rb");
#endif
    return std::unique_ptr<FILE,decltype(&fclose)>(fp,fclose);
  };
  try {
    auto out=open(tmp,true);
    mz_zip_archive zip{};
    require(out && mz_zip_writer_init_cfile(&zip,out.get(),0));
    try {
      for (auto& file:files) {
        require(safe(file) && fs::is_regular_file(file));
        auto in=open(file,false);
        require(in && mz_zip_writer_add_cfile(&zip,file.filename().string().c_str(),in.get(),fs::file_size(file),
          nullptr,nullptr,0,0,nullptr,0,nullptr,0));
      }
      require(mz_zip_writer_finalize_archive(&zip));
    } catch (...) { mz_zip_writer_end(&zip); throw; }
    require(mz_zip_writer_end(&zip)!=0);
    require(!fflush(out.get()));
    out.reset();
    require(fs::file_size(tmp)<=512*MiB);
    fs::rename(tmp,dest);
  } catch (...) {std::error_code ec; fs::remove(tmp,ec);throw;}
}
}  // namespace ssf2t::music::editor
