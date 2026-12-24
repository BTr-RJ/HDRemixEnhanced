#pragma once
#include "packs.h"
#include <atomic>
#include <thread>

namespace ssf2t::music {
struct Preview {
  std::atomic<bool> failed{}, active{}, cancel{};
  std::atomic<float> gain{1};
  std::thread worker;
  void stop() {
    cancel=true;
    if (worker.joinable()) worker.join();
    active=false;
  }
  ~Preview() { stop(); }
  void play(Track track);
};
bool playable(const Track& t);
}
