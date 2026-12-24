#pragma once
#include "packs.h"
// Compile the implementations in the music playback translation unit only.
#ifdef SSF2T_DECODER_DECLARATIONS
#define STB_VORBIS_HEADER_ONLY
#else
#define DR_MP3_IMPLEMENTATION
#define DR_WAV_IMPLEMENTATION
#endif
#define STB_VORBIS_NO_PUSHDATA_API
#include "codecs/dr_mp3.h"
#include "codecs/dr_wav.h"
#include "codecs/stb_vorbis.c"

namespace ssf2t::music {
struct Decoder {
  drmp3 mp3{};
  drwav wav{};
  stb_vorbis* ogg=nullptr;
  bool is_mp3=false, is_wav=false;
  unsigned channels=0, rate=0;
  uint64_t at=0, start=0, end=0;
  Decoder()=default;
  Decoder(const Decoder&)=delete;
  ~Decoder() {
    if (ogg) stb_vorbis_close(ogg);
    if (is_mp3) drmp3_uninit(&mp3);
    if (is_wav) drwav_uninit(&wav);
  }
  bool open(const Track& t) {
    if (!safe(t.file) || !fs::is_regular_file(t.file) || fs::file_size(t.file)>128*MiB) return false;
    auto ext=t.file.extension().string();
    for (char& ch:ext) if (ch>='A' && ch<='Z') ch+='a'-'A';
    if (ext==".ogg") {
#ifdef _WIN32
      FILE* file=_wfopen(t.file.c_str(),L"rb");
#else
      FILE* file=fopen(t.file.c_str(),"rb");
#endif
      if (!file) return false;
      ogg=stb_vorbis_open_file(file,1,nullptr,nullptr);
      if (!ogg) return false;
      auto info=stb_vorbis_get_info(ogg);
      channels=info.channels;
      rate=info.sample_rate;
      end=stb_vorbis_stream_length_in_samples(ogg);
    } else if (ext==".mp3") {
#ifdef _WIN32
      is_mp3=drmp3_init_file_w(&mp3,t.file.c_str(),nullptr);
#else
      is_mp3=drmp3_init_file(&mp3,t.file.c_str(),nullptr);
#endif
      if (!is_mp3) return false;
      rate=mp3.sampleRate;
      channels=mp3.channels;
      end=drmp3_get_pcm_frame_count(&mp3);
    } else if (ext==".wav") {
#ifdef _WIN32
      is_wav=drwav_init_file_w(&wav,t.file.c_str(),nullptr);
#else
      is_wav=drwav_init_file(&wav,t.file.c_str(),nullptr);
#endif
      if (!is_wav) return false;
      channels=wav.channels;
      rate=wav.sampleRate;
      end=wav.totalPCMFrameCount;
    } else return false;
    if (!end || !channels || channels>2 || rate<8000 || rate>96000) return false;
    if (t.end) {
      start=t.begin*rate/1000;
      uint64_t limit=t.end*rate/1000;
      if (limit>end || start>=limit) return false;
      end=limit;
    }
    return true;
  }
  unsigned next(float* samples,unsigned capacity) {
    if (at==end) {
      if (!(ogg?stb_vorbis_seek(ogg,unsigned(start)):is_mp3?drmp3_seek_to_pcm_frame(&mp3,start):
            drwav_seek_to_pcm_frame(&wav,start))) return 0;
      at=start;
    }
    unsigned count=unsigned(std::min<uint64_t>(capacity/channels,end-at));
    unsigned n=ogg?stb_vorbis_get_samples_float_interleaved(ogg,channels,samples,int(count*channels)):
        is_mp3?unsigned(drmp3_read_pcm_frames_f32(&mp3,count,samples)):
               unsigned(drwav_read_pcm_frames_f32(&wav,count,samples));
    if (!n || n>count) return 0;
    for (unsigned i=0;i<n*channels;i++) if (!std::isfinite(samples[i])) return 0;
    at+=n;
    return n*channels;
  }
};
} // namespace ssf2t::music
