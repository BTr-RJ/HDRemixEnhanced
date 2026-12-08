#include <android/log.h>

#include <SDL3/SDL_hints.h>
#include <rex/memory/utils.h>
#include <rex/thread.h>

int ssf2t_rex_main(int argc, char** argv);

extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char** argv) {
  __android_log_write(ANDROID_LOG_INFO, "SSF2T", "SDL_main entered");
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
  rex::memory::AndroidInitialize();
  rex::thread::AndroidInitialize();
  const int result = ssf2t_rex_main(argc, argv);
  rex::thread::AndroidShutdown();
  rex::memory::AndroidShutdown();
  return result;
}
