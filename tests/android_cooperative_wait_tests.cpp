#include <rex/system/cooperative_wait.h>
#include <atomic>
#include <cstdio>
#include <stdexcept>
#include <thread>
using namespace std::chrono_literals;
using rex::thread::WaitResult;
using rex::system::detail::CooperativeWait;
static int checks=0;
static void Require(bool ok) { ++checks;if (!ok) throw std::runtime_error("wait contract failed"); }
struct Stop {};
int main() {
 try {
  int calls=0,probes=0;
  auto result=CooperativeWait(0ms,[&](auto slice,bool first) {
    ++calls;Require(slice==0ms && first);return WaitResult::kTimeout;
  },[&] { ++probes; });
  Require(result==WaitResult::kTimeout && calls==1 && probes==2);
  calls=0;int signals=0;
  auto begin=std::chrono::steady_clock::now();
  result=CooperativeWait(125ms,[&](auto slice,bool first) {
    ++calls;signals+=first;Require(slice>=0ms && slice<=50ms);
    std::this_thread::sleep_for(slice);return WaitResult::kTimeout;
  },[] {});
  auto elapsed=std::chrono::steady_clock::now()-begin;
  Require(result==WaitResult::kTimeout && calls>=2 && signals==1 && elapsed>=125ms && elapsed<500ms);
  for (auto early:{WaitResult::kSuccess,WaitResult::kUserCallback,WaitResult::kFailed,WaitResult::kAbandoned}) {
    calls=0;
    result=CooperativeWait(std::chrono::milliseconds::max(),[&](auto,bool first) { ++calls;Require(first);return early; },[] {});
    Require(result==early && calls==1);
  }
  auto pair=CooperativeWait(1s,[](auto,bool) { return std::pair{WaitResult::kSuccess,size_t(3)}; },[] {});
  Require(pair.first==WaitResult::kSuccess && pair.second==3);
  bool stop=false,caught=false;calls=0;
  try {
    CooperativeWait(std::chrono::milliseconds::max(),[&](auto,bool) { ++calls;stop=true;return WaitResult::kTimeout; },[&] { if (stop) throw Stop{}; });
  } catch (const Stop&) { caught=true; }
  Require(caught && calls==1);
  auto event=rex::thread::Event::CreateManualResetEvent(false);
  std::thread signal([&] { std::this_thread::sleep_for(10ms);event->Set(); });
  result=CooperativeWait(1s,[&](auto slice,bool) { return rex::thread::Wait(event.get(),false,slice); },[] {});
  signal.join();Require(result==WaitResult::kSuccess);
  auto first=rex::thread::Event::CreateManualResetEvent(false),second=rex::thread::Event::CreateManualResetEvent(false);
  rex::thread::WaitHandle* handles[]={first.get(),second.get()};
  std::thread both([&] { std::this_thread::sleep_for(10ms);first->Set();std::this_thread::sleep_for(60ms);second->Set(); });
  pair=CooperativeWait(1s,[&](auto slice,bool) { return rex::thread::WaitMultiple(handles,2,true,false,slice); },[] {});
  both.join();Require(pair.first==WaitResult::kSuccess);
  std::printf("PASS: %d cooperative wait checks with actual Android runtime events\n",checks);
  return 0;
 } catch (const std::exception& error) { std::printf("FAIL: %s after %d checks\n",error.what(),checks);return 1; }
}
