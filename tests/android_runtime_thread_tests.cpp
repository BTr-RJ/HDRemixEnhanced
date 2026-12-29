#include <rex/thread.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <memory>
#include <mutex>
#include <thread>

static std::atomic<int> automatic_destructors{0}, tls_destructors{0}, captures{0};
struct Automatic { ~Automatic() { ++automatic_destructors; } };
struct Local { ~Local() { ++tls_destructors; } };
struct Capture { ~Capture() { ++captures; } };
thread_local Local local;
int main(int argc,char** argv) {
  const bool cooperative=argc==2 && !std::strcmp(argv[1],"cooperative");
  using Exit=void(*)(int);
  auto exit=cooperative?reinterpret_cast<Exit>(dlsym(RTLD_DEFAULT,"_ZN3rex6thread6Thread17ExitCooperativelyEi")):&rex::thread::Thread::Exit;
  if (!exit) { std::puts("missing cooperative entry API");return 2; }
  auto owned_lock=std::make_unique<std::mutex>();
  auto& lock=*owned_lock;
  auto capture=std::make_shared<Capture>();
  auto thread=rex::thread::Thread::Create({},[capture,exit,&lock] {
    std::lock_guard guard(lock);Automatic local_guard;(void)&local;
    exit(17);
    std::puts("ERROR: thread exit returned");
  });
  capture.reset();
  if (!thread || rex::thread::Wait(thread.get(),false,std::chrono::seconds(3))!=rex::thread::WaitResult::kSuccess) return 3;
  for (int i=0;i<100 && tls_destructors!=1;++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  const bool released=lock.try_lock();if (released) lock.unlock();
  // Do not destroy a mutex left locked by the original non-unwinding API.
  if (!released) (void)owned_lock.release();
  std::printf("{\"cooperative\":%s,\"automatic_destructors\":%d,\"tls_destructors\":%d,\"capture_destructors\":%d,\"mutex_released\":%s,\"completion_signaled\":true}\n",
    cooperative?"true":"false",automatic_destructors.load(),tls_destructors.load(),captures.load(),released?"true":"false");
  // The original non-unwinding API intentionally fails this clean-exit contract.
  return automatic_destructors==1 && tls_destructors==1 && captures==1 && released?0:7;
}
