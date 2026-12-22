#include <atomic>
#include <thread>
#include <memory>
#include <SDL3/SDL.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include "title_update_image.h"
#include "guest_memory.h"
#include "music/decoder.h"
#undef L
#undef C
#undef R

namespace ssf2t::music {
namespace {
struct Player {
  std::array<std::atomic<bool>,slots> ready{};
  // Low byte is the slot plus one. A late read failure may only restore its
  // own play request, even when the following request uses the same slot.
  std::atomic<uint64_t> sequence{0}, playing{0}, failed{0};
  std::atomic<float> left{1}, right{1};
  std::atomic<uint32_t> table{0}, voice{0};
  static int index(uint64_t ticket) {return int(ticket & 255)-1;}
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
    uint64_t active=0;
    float volume=1;
    // Direct play (including the title screen) does not issue a prepare event.
    // Probe one file at a time, starting with the title. Keep no decoded library.
    unsigned probe=0;
    std::map<std::pair<Path,int64_t>,bool> verified;
    while (!quit.load()) {
      const auto requested=playing.load();
      try {
        if (active!=requested) {
          SDL_ClearAudioStream(sink);
          current.reset();
          active=requested;
          if (active) {
            auto& track=pack.tracks.at(index(active));
            current=std::make_unique<Decoder>();
            require(current->open(track));
            volume=track.volume;
            SDL_AudioSpec source{SDL_AUDIO_F32,int(current->channels),int(current->rate)};
            require(SDL_SetAudioStreamFormat(sink,&source,nullptr));
            REXLOG_INFO("Custom Soundtrack: bgm_{} started",index(active));
          }
        }
        if (current) {
          require(SDL_SetAudioStreamGain(sink,master*gain.load()*volume));
          const int queued=SDL_GetAudioStreamQueued(sink);
          require(queued>=0);
          if (queued<32768) {
            unsigned n=current->next(samples.data(),unsigned(samples.size()));
            if (playing.load()!=active) continue;
            require(n && SDL_PutAudioStreamData(sink,samples.data(),int(n*sizeof(float))));
            continue;
          }
        }
        if (probe<slots) {
          auto id=(probe++ + slots-1)%slots;
          if (auto it=pack.tracks.find(id);it!=pack.tracks.end()) {
            try {
            auto& track=it->second;
            auto key=std::make_pair(track.file,track.end);
            if (!verified.contains(key)) {
              Decoder test;
              verified[key]=test.open(track) && test.next(samples.data(),unsigned(samples.size()));
            }
            ready[id]=verified[key];
            } catch (...) {ready[id]=false;}
          }
          continue;
        }
      } catch (...) {
        if (active) {
          SDL_ClearAudioStream(sink);
          current.reset();
          ready[index(active)]=false;
          failed.store(active);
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
    playing=0; failed=0;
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
      if (starting) {
        player.table=first;
        player.voice=LoadBE32(base,ctx.r3.u32+12);
        player.playing=player.ready[id].load()?((++player.sequence<<8)|uint64_t(id+1)):0;
      }
      if (Player::index(player.playing.load())==id) {
        player.left=float(ctx.f1.f64);
        player.right=float(ctx.f2.f64);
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
  if (!starting && enabled.load() && Player::index(player.playing.load())==slot(ctx.r3.u32,first)) player.playing=0;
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

// The decoder never calls guest code. Restore on a guest swap using a
// separate register context and space for the callee's stack arguments.
namespace ssf2t::music {
void recover(PPCContext& ctx,uint8_t* base) {
  if (!enabled.load(std::memory_order_relaxed) || !player.failed.load()) return;
  auto ticket=player.failed.exchange(0);
  if (!ticket || !player.playing.compare_exchange_strong(ticket,0)) return;
  const auto id=Player::index(ticket);
  const uint32_t first=player.table.load(), addr=first+28*id;
  if (!player.voice.load() || LoadBE32(base,addr+12)!=player.voice.load()) return;
  PPCContext call=ctx;
  call.r1.u64-=128;
  call.r3.u64=addr;
  call.f1.f64=player.left.load();
  call.f2.f64=player.right.load();
#if SSF2T_TITLE_UPDATE_IMAGE
  if (first==0x83C2AA60) __imp__tu023_sub_823D5598(call,base);
  else
#endif
    __imp__base013_sub_823D4ED0(call,base);
  REXLOG_WARN("Custom Soundtrack: restored original bgm_{} after stream failure",id);
}
} // namespace ssf2t::music
