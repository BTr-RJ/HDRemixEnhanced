#include "music/editor.h"
#include <cassert>
#include <iostream>
using namespace ssf2t::music;
int main(int argc,char** argv) {
  assert(argc==3);
  auto root=fs::absolute(argv[1]);
  std::string old;
  assert(install(root,fs::absolute(argv[2]),"",old)==Result::Installed);
  auto prior=editor::load(root,old);
  assert(prior.tracks.size()==3);
  auto name=editor::create(root,"Test pack");
  assert(scan(root).size()==1 && scan(root,true).size()==2);
  auto pack=[&]{return editor::load(root,name);};
  auto sample=prior.tracks.begin()->second;
  editor::change(pack(),67,sample);
  auto single=pack();
  assert(single.tracks.size()==1 && single.tracks.count(67));
  editor::change(single,72,sample);
  assert(pack().bytes==single.bytes && pack().tracks.at(72).file==single.tracks.at(67).file);
  editor::change(pack(),67,{},true);
  assert(pack().tracks.size()==1 && fs::exists(single.tracks.at(67).file));
  editor::renamePack(pack(),"Test \"B\"");
  assert(pack().name=="Test \"B\"");
  auto changed=pack().tracks.at(72);
  changed.volume=.6f;changed.begin=20;changed.end=40;
  editor::change(pack(),72,changed);
  assert(pack().tracks.at(72).volume==.6f && pack().tracks.at(72).end==40);
  bool failed=false;
  try {changed.end=10;editor::change(pack(),72,changed);} catch (...) {failed=true;}
  assert(failed && pack().tracks.at(72).end==40);
  auto zip=root/"share.zip";
  editor::exportZip(pack(),zip);
  assert(save(root,{true,name,.75f}));
  editor::change(pack(),72,{},true);
  assert(pack().tracks.empty() && !fs::exists(changed.file));
  editor::erasePack(root,pack());
  assert(!selection(root).enabled && selection(root).id.empty());
  std::string imported;
  assert(install(root,zip,"",imported)==Result::Installed && imported==name);
  assert(pack().tracks.at(72).begin==20 && pack().name=="Test \"B\"");
  editor::erasePack(root,pack());
  editor::erasePack(root,prior);
  assert(scan(root,true).empty());
  for (auto p:{zip,root/"selection.txt",root/"packs",root}) assert(fs::remove(p));
  std::cout<<"Editor: legacy pack, draft, single, shared, restore, rename, loop, reject, ZIP roundtrip, delete passed\n";
}
