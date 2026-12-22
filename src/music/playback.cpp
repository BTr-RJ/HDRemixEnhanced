#include <atomic>
#include <thread>
#include <memory>
#include <SDL3/SDL.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include "title_update_image.h"
#include "music/decoder.h"
#undef L
#undef C
#undef R

namespace ssf2t::music {
namespace {
struct Player {
  std::array<std::atomic<bool>,slots> ready{};
  std::atomic<int> playing{-1};
  std::atomic<float> gain{1};
  std::atomic<bool> quit{false};
  std::thread worker;

  void run(const Pack& pack,float master) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    SDL_AudioSpec fmt{SDL_AUDIO_F32,2,48000};
    auto* sink=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&fmt,nullptr,nullptr);
    if (!sink || !SDL_ResumeAudioStreamDevice(sink)) {
      if (sink) SDL_DestroyAudioStream(sink);
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      return;
    }
    std::array<float,4096> samples;
    std::unique_ptr<Decoder> current;
    int active=-1;
    float volume=1;
    // Direct play (including the title screen) does not issue a prepare event.
    // Probe one file at a time, starting with the title. Keep no decoded library.
    unsigned probe=0;
    std::map<std::pair<Path,int64_t>,bool> verified;
    while (!quit.load()) {
      int requested=playing.load();
      try {
        if (active!=requested) {
          SDL_ClearAudioStream(sink);
          current.reset();
          active=requested;
          if (active>=0) {
            auto& track=pack.tracks.at(active);
            current=std::make_unique<Decoder>();
            require(current->open(track));
            volume=track.volume;
            SDL_AudioSpec source{SDL_AUDIO_F32,int(current->channels),int(current->rate)};
            require(SDL_SetAudioStreamFormat(sink,&source,nullptr));
            REXLOG_INFO("Custom Soundtrack: bgm_{} started",active);
          }
        }
        if (current) {
          SDL_SetAudioStreamGain(sink,master*gain.load()*volume);
          if (SDL_GetAudioStreamQueued(sink)<32768) {
            unsigned n=current->next(samples.data(),unsigned(samples.size()));
            require(n && SDL_PutAudioStreamData(sink,samples.data(),int(n*sizeof(float))));
            continue;
          }
        }
        if (probe<slots) {
          auto id=(probe++ + slots-1)%slots;
          if (auto it=pack.tracks.find(id);it!=pack.tracks.end()) {
            auto& track=it->second;
            auto key=std::make_pair(track.file,track.end);
            if (!verified.contains(key)) {
              Decoder test;
              verified[key]=test.open(track) && test.next(samples.data(),unsigned(samples.size()));
            }
            ready[id]=verified[key];
          }
          continue;
        }
      } catch (...) {
        if (active>=0) {
          ready[active]=false;
          playing=-1;
          current.reset();
        }
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    SDL_DestroyAudioStream(sink);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  void stop() {
    quit=true;
    if (worker.joinable()) worker.join();
    playing=-1;
    for (auto& flag:ready) flag=false;
  }
  ~Player() {stop();}
};
Player player;
std::atomic<bool> enabled{false};
bool trace=false;
thread_local bool starting=false;
int slot(uint32_t address,uint32_t first) {
  uint32_t offset=address-first;
  return offset<slots*28 && offset%28==0?int(offset/28):-1;
}
void volume(PPCContext& ctx,uint8_t* base,PPCFunc* original,uint32_t first) {
  if (enabled.load()) {
    int id=slot(ctx.r3.u32,first);
    if (id>=0) {
      if (trace && starting) REXLOG_INFO("BGM play {} ready {}",id,player.ready[id].load());
      if (starting) player.playing=player.ready[id].load()?id:-1;
      if (player.playing.load()==id) {
        player.gain=std::clamp(float(ctx.f1.f64),0.f,1.f);
        auto left=ctx.f1, right=ctx.f2;
        ctx.f1.f64=ctx.f2.f64=0;
        original(ctx,base);
        ctx.f1=left; ctx.f2=right;
        return;
      }
    }
  }
  original(ctx,base);
}
void stop(PPCContext& ctx,uint8_t* base,PPCFunc* original,uint32_t first) {
  if (!starting && enabled.load() && player.playing.load()==slot(ctx.r3.u32,first)) player.playing=-1;
  original(ctx,base);
}
} // namespace
void shutdown() {enabled=false;player.stop();}
void configure(const std::filesystem::path& user,bool mute) {
  shutdown();
  if (mute) return;
  try {
    auto root=user/"custom_music";
    auto s=selection(root);
    trace=std::getenv("HDRE_MUSIC_TRACE")!=nullptr;
    if (trace) REXLOG_INFO("BGM selection {} enabled {}",s.id,s.enabled);
    if (!s.enabled || s.id.empty()) return;
    for (const auto& p:scan(root)) if (p.id==s.id) {
      if (trace) REXLOG_INFO("BGM registered {}",p.tracks.size());
      player.quit=false;
      player.worker=std::thread([p,s]{player.run(p,s.gain);});
      enabled=true;
      break;
    }
  } catch (...) { shutdown(); }
}
} // namespace ssf2t::music

// The two music tables end exactly where the effect slots begin.
#define MUSIC_HOOKS(PLAY,GAIN,STOP,FREE,FIRST) \
REX_EXTERN(__imp__##PLAY); \
REX_HOOK_RAW(PLAY) { ssf2t::music::starting=true; __imp__##PLAY(ctx,base); ssf2t::music::starting=false; } \
REX_EXTERN(__imp__##GAIN); \
REX_HOOK_RAW(GAIN) { ssf2t::music::volume(ctx,base,__imp__##GAIN,FIRST); } \
REX_EXTERN(__imp__##STOP); \
REX_HOOK_RAW(STOP) { ssf2t::music::stop(ctx,base,__imp__##STOP,FIRST); } \
REX_EXTERN(__imp__##FREE); \
REX_HOOK_RAW(FREE) { ssf2t::music::stop(ctx,base,__imp__##FREE,FIRST); }
MUSIC_HOOKS(base013_sub_82376908,base013_sub_823D4ED0,base013_sub_823D4E00,base013_sub_823D4DB0,0x83C2A6E8)
#if SSF2T_TITLE_UPDATE_IMAGE
MUSIC_HOOKS(tu023_sub_823769D8,tu023_sub_823D5598,tu023_sub_823D54C8,tu023_sub_823D5478,0x83C2AA60)
#endif
