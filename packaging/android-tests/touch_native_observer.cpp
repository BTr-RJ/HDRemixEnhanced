// Test helper only. Offsets are tied to a SHA-256 verified development core.
#include <jni.h>
#include <dlfcn.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/syscall.h>
#include <unistd.h>
#include <ucontext.h>
#include <sys/prctl.h>
#include <cerrno>

namespace {
uint8_t* core = nullptr;
void Fail(JNIEnv* env, const char* text) {
  env->ThrowNew(env->FindClass("java/lang/IllegalStateException"), text);
}
}
extern "C" JNIEXPORT jlongArray JNICALL
Java_org_ssf2t_hdremix_touchtest_AudioEvidenceInstrumentation_counters(JNIEnv* env, jclass, jstring directory, jlong rva, jint count) {
  if(count!=6 && count!=18) { Fail(env,"Invalid counter schema"); return nullptr; }
  const char* chars=env->GetStringUTFChars(directory,nullptr);
  const std::string path=std::string(chars)+"/librexruntime.so";
  env->ReleaseStringUTFChars(directory,chars);
  void* handle=dlopen(path.c_str(),RTLD_NOW|RTLD_NOLOAD);
  using Read=int (*)(uint64_t*,size_t);
  auto read=handle ? reinterpret_cast<Read>(dlsym(handle,"hdr_audio_diagnostic_read")) : nullptr;
  if (!read) {
    // Android isolates the instrumentation linker namespace. The caller has
    // verified this one diagnostic ELF's SHA-256 before using its exported RVA.
    std::ifstream maps("/proc/self/maps"); std::string line;
    uintptr_t image=0; bool executable=false;
    while (std::getline(maps,line)) {
      if (line.find(path)==std::string::npos) continue;
      unsigned long start=0,end=0,offset=0; char permissions[5]{};
      if (sscanf(line.c_str(),"%lx-%lx %4s %lx",&start,&end,permissions,&offset)!=4) continue;
      if (!offset) image=start;
      if (image && rva>=4096 && rva<=32000000 && permissions[2]=='x' && image+rva>=start && image+rva+128<=end)
        executable=true;
    }
    if (image && executable) read=reinterpret_cast<Read>(image+rva);
  }
  uint64_t values[18]{};
  const bool ok=read && read(values,static_cast<size_t>(count));
  if (handle) dlclose(handle);
  if (!ok) { Fail(env,"Diagnostic counter API absent"); return nullptr; }
  jlong copy[18];
  for (int i=0;i<count;++i) copy[i]=static_cast<jlong>(values[i]);
  auto result=env->NewLongArray(count);
  env->SetLongArrayRegion(result,0,count,copy);
  return result;
}
extern "C" JNIEXPORT void JNICALL
Java_org_ssf2t_hdremix_touchtest_TouchNativeInstrumentation_attach(JNIEnv* env, jclass, jclass activity, jstring directory) {
  const char* chars = env->GetStringUTFChars(directory, nullptr);
  const std::string root(chars); env->ReleaseStringUTFChars(directory, chars);
  for (const char* name : {"libc++_shared.so", "librexruntime.so", "libssf2t_hd_remix.so"})
    if (!dlopen((root + "/" + name).c_str(), RTLD_NOW | RTLD_GLOBAL)) { Fail(env, dlerror()); return; }
  void* update = dlsym(RTLD_DEFAULT, "Java_org_ssf2t_hdremix_dev_MainActivity_updateTouch");
  Dl_info info{};
  if (!update || !dladdr(update, &info) || reinterpret_cast<uintptr_t>(update) - reinterpret_cast<uintptr_t>(info.dli_fbase) != 0x36b131c) {
    Fail(env, "unexpected installed JNI address"); return;
  }
  core = static_cast<uint8_t*>(info.dli_fbase);
  JNINativeMethod method{const_cast<char*>("updateTouch"), const_cast<char*>("(IZ)V"), update};
  if (env->RegisterNatives(activity, &method, 1) != JNI_OK) { core = nullptr; return; }
}
extern "C" JNIEXPORT jint JNICALL
Java_org_ssf2t_hdremix_touchtest_TouchNativeInstrumentation_heldNative(JNIEnv* env, jclass) {
  if (!core) { Fail(env, "observer unattached"); return -1; }
  const std::lock_guard lock(*reinterpret_cast<std::mutex*>(core + 0x3c42080));
  return *reinterpret_cast<const uint32_t*>(core + 0x3c4206c);
}

// Bounded, read-only ARM64 frame-pointer sampling. The temporary signal handler
// allocates nothing, takes no locks and only reads the interrupted thread's
// mapped stack. Never part of the game APK.
namespace {
struct Range { uintptr_t begin, end; } readable[8192];
size_t range_count;
uintptr_t frames[40];
std::atomic<int> frame_count{0};
std::atomic<long> sampled_timer_slack{0};
static_assert(std::atomic<int>::is_always_lock_free);
void Sample(int, siginfo_t*, void* raw) {
  const int saved_errno=errno;
  sampled_timer_slack.store(syscall(SYS_prctl,PR_GET_TIMERSLACK,0,0,0),std::memory_order_relaxed);
  auto& context = static_cast<ucontext_t*>(raw)->uc_mcontext;
  constexpr uintptr_t address_mask = 0x0000FFFFFFFFFFFFULL;
  frames[0] = context.pc & address_mask;
  frames[1] = context.regs[30] & address_mask;
  uintptr_t fp = context.regs[29] & address_mask, sp = context.sp;
  uintptr_t limit = sp;
  for (size_t i = 0; i < range_count; ++i)
    if (sp >= readable[i].begin && sp < readable[i].end) { limit = readable[i].end; break; }
  int count = 2;
  while (count < 40 && fp >= sp && fp <= limit && limit - fp >= 16 && (fp & 15) == 0) {
    const auto* record = reinterpret_cast<const uintptr_t*>(fp);
    const uintptr_t next = record[0] & address_mask;
    frames[count++] = record[1] & address_mask;
    if (next <= fp) break;
    fp = next;
  }
  errno=saved_errno;
  frame_count.store(count, std::memory_order_release);
}
}
extern "C" JNIEXPORT jstring JNICALL
Java_org_ssf2t_hdremix_touchtest_LiveThreadEvidenceInstrumentation_nativeThreadFrames(JNIEnv* env, jclass, jint tid) {
  if (tid <= 0 || access(("/proc/self/task/" + std::to_string(tid)).c_str(), F_OK)) {
    Fail(env, "Thread is not in this process"); return nullptr;
  }
  std::ifstream maps("/proc/self/maps"); std::string line; range_count = 0;
  while (std::getline(maps, line)) {
    unsigned long begin, end; char permission;
    if (std::sscanf(line.c_str(), "%lx-%lx %c", &begin, &end, &permission) == 3 && permission == 'r') {
      if (range_count == 8192) { Fail(env, "Too many mappings"); return nullptr; }
      readable[range_count++] = {begin, end};
    }
  }
  const int signal = SIGRTMIN + 6;
  struct sigaction old{}, action{};
  if (signal > SIGRTMAX || sigaction(signal, nullptr, &old) || old.sa_handler != SIG_DFL) {
    Fail(env, "Diagnostic signal already owned"); return nullptr;
  }
  action.sa_sigaction = Sample; action.sa_flags = SA_SIGINFO | SA_RESTART;
  sigemptyset(&action.sa_mask); frame_count.store(0);
  if (sigaction(signal, &action, nullptr)) { Fail(env, "Cannot install sampler"); return nullptr; }
  if (syscall(SYS_tgkill, getpid(), tid, signal)) {
    sigaction(signal, &old, nullptr); Fail(env, "Cannot sample thread"); return nullptr;
  }
  for (int i = 0; i < 1000 && !frame_count.load(std::memory_order_acquire); ++i) usleep(1000);
  const int count = frame_count.load(std::memory_order_acquire);
  // Keep the harmless handler if delivery is still pending: reverting to DFL
  // would turn a delayed diagnostic signal into process termination.
  if (!count) return env->NewStringUTF("Sampling timed out; handler retained");
  sigaction(signal, &old, nullptr);
  std::ostringstream out;
  out<<"thread="<<tid<<" timer_slack_ns="<<sampled_timer_slack.load()<<'\n';
  for (int i = 0; i < count; ++i) {
    Dl_info module{};
    if (dladdr(reinterpret_cast<void*>(frames[i]), &module))
      out << std::hex << frames[i] - reinterpret_cast<uintptr_t>(module.dli_fbase) << " "
          << (module.dli_fname ? module.dli_fname : "?") << " " << (module.dli_sname ? module.dli_sname : "?") << '\n';
    else out << std::hex << frames[i] << " unknown\n";
  }
  return env->NewStringUTF(out.str().c_str());
}
