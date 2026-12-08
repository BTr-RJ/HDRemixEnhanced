#include <jni.h>

#include <string>

#include "game_files.h"
#include "localization/active_language.h"
#include "localization/ui_text.h"
#include "updater/release_signature.h"
#include "updater/sha256.h"

namespace {

std::string Read(JNIEnv* env, jstring value) {
  if (!value) return {};
  const char* chars = env->GetStringUTFChars(value, nullptr);
  if (!chars) return {};
  std::string text(chars);
  env->ReleaseStringUTFChars(value, chars);
  return text;
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_setLanguage(
    JNIEnv* env, jclass, jstring language) {
  ssf2t::localization::SetActiveLanguage(Read(env, language));
}

extern "C" JNIEXPORT jstring JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_translate(
    JNIEnv* env, jclass, jstring label) {
  return env->NewStringUTF(ssf2t::Tr(Read(env, label)).c_str());
}

extern "C" JNIEXPORT jint JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_check(
    JNIEnv* env, jclass, jstring data) {
  const auto result = ssf2t::CheckGameFiles(Read(env, data));
  const auto guest = ssf2t::SelectGuest(result, {true, true});
  if (guest == ssf2t::GuestVersion::kTitleUpdate023) return 1;
  if (result.state == ssf2t::GameFiles::kUnsupported ||
      result.state == ssf2t::GameFiles::kUpdateUnsupported) return 3;
  return result.state == ssf2t::GameFiles::kReady ? 2 : 0;
}

extern "C" JNIEXPORT jstring JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_install(
    JNIEnv* env, jclass, jstring root, jstring game, jstring update, jobject listener) {
  const auto path = Read(env, root);
  const auto listener_class = env->GetObjectClass(listener);
  const auto phase = env->GetMethodID(listener_class, "phase", "(Ljava/lang/String;)V");
  const auto progress = env->GetMethodID(listener_class, "progress", "(JJ)Z");
  if (!phase || !progress) return nullptr;
  ssf2t::InstallHooks hooks;
  hooks.phase = [&](const char* description) {
    const auto message = env->NewStringUTF(description);
    if (message) {
      env->CallVoidMethod(listener, phase, message);
      env->DeleteLocalRef(message);
    }
  };
  hooks.progress = [&](uint64_t done, uint64_t total) {
    return !env->ExceptionCheck() &&
           env->CallBooleanMethod(listener, progress, jlong(done), jlong(total)) == JNI_TRUE;
  };
  const auto result = ssf2t::InstallGameFiles(path, {Read(env, game), Read(env, update), {}}, hooks);
  if (env->ExceptionCheck() || result.ok()) return nullptr;
  const auto message = ssf2t::DescribeInstall(result);
  return env->NewStringUTF((message.title + '\n' + message.text).c_str());
}

extern "C" JNIEXPORT jstring JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_verifiedDigest(
    JNIEnv* env, jclass, jstring sums, jstring signature, jstring key, jstring apk) {
  using namespace trg::update;
  const auto manifest = Read(env, sums);
  if (!VerifyReleaseManifest(manifest, Read(env, signature), Read(env, key))) return nullptr;
  const auto entries = ParseSha256Sums(manifest);
  if (!entries) return nullptr;
  const auto entry = entries->find(Read(env, apk));
  return entry == entries->end() ? nullptr : env->NewStringUTF(entry->second.c_str());
}
