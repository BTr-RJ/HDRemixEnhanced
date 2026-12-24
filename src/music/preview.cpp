#include <SDL3/SDL.h>
#include "preview.h"
#ifndef SSF2T_STANDALONE_MARQUEE
#define SSF2T_DECODER_DECLARATIONS
#endif
#include "decoder.h"
#undef L
#undef C
#undef R
namespace ssf2t::music {
bool playable(const Track& t) {
  try {
    Decoder d;
    float data[2048];
    return d.open(t) && d.next(data,2048)!=0;
  } catch (...) { return false; }
}
void Preview::play(Track track) {
  stop();
  cancel=false;
  failed=false;
  active=true;
  worker=std::thread([this,track]{
    SDL_AudioStream* stream=nullptr;
    bool initialized=false;
    try {
      Decoder d;
      require(d.open(track));
      SDL_AudioSpec fmt{SDL_AUDIO_F32,int(d.channels),int(d.rate)};
      require((initialized=SDL_InitSubSystem(SDL_INIT_AUDIO)));
      stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&fmt,nullptr,nullptr);
      require(stream && SDL_ResumeAudioStreamDevice(stream));
      const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(30);
      float data[4096];
      while (!cancel && std::chrono::steady_clock::now()<end) {
        require(SDL_SetAudioStreamGain(stream,gain.load()));
        int queued=SDL_GetAudioStreamQueued(stream);
        require(queued>=0);
        if (queued>int(d.channels*d.rate/2)) {SDL_Delay(10);continue;}
        auto count=d.next(data,4096);
        require(count && SDL_PutAudioStreamData(stream,data,int(count*sizeof(float))));
      }
    } catch (...) { failed=true; }
    if (stream) SDL_DestroyAudioStream(stream);
    if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    active=false;
  });
}
}
