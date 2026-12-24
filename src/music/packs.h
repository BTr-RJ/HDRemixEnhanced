#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <toml++/toml.hpp>

namespace ssf2t::music {
namespace fs = std::filesystem;
using Path = fs::path;
constexpr size_t MiB = 1024 * 1024;
constexpr unsigned slots = 73;
struct Track {
  Path file;
  float volume = 1;
  int64_t begin = 0, end = 0;
};
struct Pack {
  std::string id, name, author, version, description, license;
  Path folder;
  uint64_t bytes = 0;
  std::map<unsigned, Track> tracks;
};
struct Selection {
  bool enabled = false;
  std::string id;
  float gain = 1;
};
inline void require(bool valid) {
  if (!valid) throw std::runtime_error("Invalid soundtrack pack");
}
inline bool safe(const Path& p) {
  std::error_code ec;
  if (!fs::exists(p,ec) || fs::is_symlink(p,ec) || ec) return false;
#ifdef __ANDROID__
  // The private app root is provided by Context. SELinux may disallow
  // resolving its ancestors. Check every component below filesDir.
  for (auto dir=p.parent_path(); !dir.empty() && dir!=dir.root_path(); dir=dir.parent_path()) {
    if (dir.filename()=="files") return true;
    if (fs::is_symlink(dir,ec) || ec) return false;
  }
  return false;
#else
  return fs::canonical(p,ec)==fs::absolute(p) && !ec;
#endif
}
inline bool token(std::string_view s) {
  return !s.empty() && s.size()<=64 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==s.npos;
}
inline bool audio(std::string_view s) {
  if (s.size()<5 || !token(s.substr(0,s.size()-4))) return false;
  const auto stem=s.substr(0,s.size()-4);
  if (stem=="con" || stem=="aux" || stem=="prn" || stem=="nul") return false;
  if (stem.size()==4 && (stem.starts_with("com") || stem.starts_with("lpt")) &&
      stem.back()>='0' && stem.back()<='9') return false;
  return s.ends_with(".ogg") || s.ends_with(".wav") || s.ends_with(".mp3");
}
inline Pack read(const Path& dir,bool drafts=false) {
  auto file = dir/"soundtrack.toml";
  require(safe(dir) && safe(file) && fs::is_regular_file(file) && fs::file_size(file)<=65536);
  std::ifstream stream(file,std::ios::binary);
  auto doc=toml::parse(stream);
  require(doc["schema_version"].value_exact<int64_t>()==1);
  auto text=[&](const char* key) {
    if (!doc.contains(key)) return std::string{};
    auto v=doc[key].value_exact<std::string>();
    require(v && v->size()<=256 && v->find_first_of("\r\n\t\0",0,4)==v->npos);
    return *v;
  };
  Pack p{text("id"),text("name"),text("author"),text("version"),text("description"),text("license"),dir};
  require(token(p.id) && p.id!="-" && !p.name.empty());
  auto* tracks=doc["tracks"].as_table();
  require(tracks && tracks->size()<=slots &&
          (!tracks->empty() || (drafts && doc["editor_draft"].value_or(false))));
  std::set<std::string> seen;
  for (auto&& [key,node]:*tracks) {
    std::string k(key.str());
    require(k.size()==6 && k.starts_with("bgm_") && k.find_first_not_of("0123456789",4)==k.npos);
    unsigned id=unsigned(std::stoi(k.substr(4)));
    require(id<slots && node.is_table());
    auto f=(*node.as_table())["file"].value_or(std::string{});
    require(audio(f));
    Track t{dir/f};
    if (node.as_table()->contains("volume")) t.volume=(*node.as_table())["volume"].value_or(-1.0);
    require(std::isfinite(t.volume) && t.volume>=0 && t.volume<=1);
    if (node.as_table()->contains("loop_start_ms") || node.as_table()->contains("loop_end_ms")) {
      t.begin=(*node.as_table())["loop_start_ms"].value_exact<int64_t>().value_or(-1);
      t.end=(*node.as_table())["loop_end_ms"].value_exact<int64_t>().value_or(-1);
      if (t.begin<0 || t.end<=t.begin || t.end>3600000) continue;
    }
    if (!safe(t.file) || !fs::is_regular_file(t.file)) continue;
    auto n=fs::file_size(t.file);
    require(n<=128*MiB);
    if (!n) continue;
    if (seen.insert(f).second) p.bytes+=n;
    require(p.bytes<=512*MiB);
    p.tracks.emplace(id,t);
  }
  return p;
}
inline std::vector<Pack> scan(const Path& root,bool drafts=false) {
  std::vector<Pack> result;
  auto dir=root/"packs";
  if (!safe(dir)) return result;
  std::set<std::string> ids,duplicates;
  std::error_code ec;
  for (fs::directory_iterator i(dir,ec),end; !ec && i!=end; i.increment(ec)) {
    try {
      auto p=read(i->path(),drafts);
      if (!ids.insert(p.id).second) duplicates.insert(p.id);
      else if (drafts || !p.tracks.empty()) result.push_back(std::move(p));
    } catch (...) {}
  }
  std::erase_if(result,[&](const Pack& p){return duplicates.contains(p.id);});
  std::sort(result.begin(),result.end(),[](auto& a,auto& b){return a.id<b.id;});
  return result;
}
inline Selection selection(const Path& root) {
  Selection s;
  std::ifstream in(root/"selection.txt");
  if (!(in>>s.enabled>>s.gain>>s.id) || !token(s.id) || !(s.gain>=0 && s.gain<=1)) return {};
  if (s.id=="-") s.id.clear();
  return s;
}
inline bool save(const Path& root,const Selection& s) {
  try {
    fs::create_directories(root);
    auto tmp=root/"selection.tmp";
    if (!safe(root) || fs::exists(tmp) || fs::is_symlink(tmp)) return false;
    std::ofstream out(tmp);
    out<<s.enabled<<" "<<s.gain<<" "<<(s.id.empty()?"-":s.id)<<"\n";
    out.close();
    if (!out) {fs::remove(tmp);return false;}
    fs::rename(tmp,root/"selection.txt");
    return true;
  } catch (...) { return false; }
}
} // namespace ssf2t::music
