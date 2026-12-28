// Test helper only. Offsets are tied to a SHA-256 verified development core.
#include <jni.h>
#include <dlfcn.h>
#include <cstdint>
#include <mutex>
#include <string>

namespace {
uint8_t* core = nullptr;
void Fail(JNIEnv* env, const char* text) {
  env->ThrowNew(env->FindClass("java/lang/AssertionError"), text);
}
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
