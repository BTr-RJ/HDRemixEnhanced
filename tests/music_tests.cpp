#include "music/import.h"
#include "music/decoder.h"
#include <iostream>
using namespace ssf2t::music;
int main(int argc,char** argv) {
  if (argc!=2) return 1;
  Path dir=argv[1],root=dir/"custom_music";
  std::string id;
  require(!selection(root).enabled);
  require(!audio("nul.wav") && !audio("com1.mp3") && !audio("lpt1.ogg"));
  Zip small;
  require(!small.z.m_pAlloc(nullptr,1,Zip::limit+1));
  require(!small.z.m_pRealloc(nullptr,nullptr,SIZE_MAX,2));
  for(auto name:{"a","b"}) {
    auto file=dir/(std::string(name)+".zip");
    require(install(root,file,"",id)==Result::Installed && id==name);
    require(install(root,file,"",id)==Result::Conflict);
    require(install(root,file,name,id)==Result::Installed);
  }
  auto packs=scan(root);
  require(packs.size()==2 && packs[0].tracks.size()==3 && packs[1].tracks.size()==1);
  for (auto& p:packs) for(auto& [num,t]:p.tracks) {
    Decoder d;
    require(d.open(t));
    float samples[2048];
    int crossings=0;
    float last=0;
    for(unsigned i=0;i<50;i++) {
      auto count=d.next(samples,2048);
      require(count && d.at<=d.end);
      for(unsigned j=0;j<count;j+=d.channels) {
        if(last<=0 && samples[j]>0) crossings++;
        last=samples[j];
      }
    }
    std::cout<<p.id<<" "<<num<<" "<<d.rate<<" "<<d.start<<" "<<d.end<<" "<<crossings<<std::endl;
    require(crossings>100 && t.volume==0.5f);
  }
  for(auto s:{"a","b","a",""}) {
    require(save(root,Selection{*s!=0,s,.75f}));
    require(selection(root).id==s && selection(root).enabled==(*s!=0));
  }
  for(auto f:{"escape","bad","exe","bomb","broken"})
    require(install(root,dir/(std::string(f)+".zip"),"",id)==Result::Invalid);
  require(!fs::exists(root/"test.wav") && scan(root).size()==2);
  auto dirA=packs.front().folder;
  auto extra=dirA/"my_notes.txt";
  std::ofstream(extra)<<"player data";
  require(install(root,dir/"a.zip","a",id)==Result::Invalid && fs::exists(extra));
  auto manifest=dirA/"soundtrack.toml";
  std::ofstream(manifest,std::ios::app)
    <<"\n[tracks.bgm_01]\nfile='missing.ogg'\n[tracks.bgm_02]\nfile='tone.wav'\nloop_start_ms=800\nloop_end_ms=500\n";
  require(read(dirA).tracks.size()==3);
  auto track=packs[0].tracks.at(33);
  track.end=2000;
  Decoder past;
  require(!past.open(track));
  std::ofstream(manifest,std::ios::app)<<"[tracks.bgm_03]\nfile='tone.wav'\nvolume=1.5\n";
  require(scan(root).size()==1);
  Decoder invalid;
  require(!invalid.open(Track{dir/"broken.ogg"}));
  std::cout<<"PASS"<<std::endl;
}