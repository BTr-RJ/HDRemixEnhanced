#include <jni.h>
#include <android/asset_manager_jni.h>
#include <memory>

#include <string>

#include "game_files.h"
#include "character/character_packages.h"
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
    JNIEnv* env, jclass, jstring data, jobject assets) {
  using namespace ssf2t::character;
  const std::filesystem::path game = Read(env, data);
  const auto user = game.parent_path();
  const auto folder = ResolveCharacterPackages(user, {}, game);
  // This runs on the installer's I/O worker before Play becomes available.
  // No storage permissions, original documents or ZIP staging are needed.
  if (auto* manager = assets ? AAssetManager_fromJava(env, assets) : nullptr) {
    for (const auto& item : kCharacterPackages) {
      if (item.need != PackageNeed::kRequired || CheckCharacterPackage(folder, item) == PackageStatus::kValid)
        continue;
      const auto key = "characters/" + std::string(item.file);
      std::unique_ptr<AAsset, decltype(&AAsset_close)> asset(
          AAssetManager_open(manager, key.c_str(), AASSET_MODE_BUFFER), AAsset_close);
      if (!asset || AAsset_getLength64(asset.get()) != static_cast<off64_t>(item.size)) continue;
      if (const auto* buffer = static_cast<const char*>(AAsset_getBuffer(asset.get())))
        InstallCharacterBytes(user, item.file, std::string_view(buffer, item.size));
    }
  }
  const auto result = ssf2t::CheckGameFiles(game);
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

#include "music/editor.h"
#include "music/decoder.h"
#undef L
#undef C
#undef R
extern "C" JNIEXPORT jobjectArray JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_events(
    JNIEnv* env,jclass,jstring directory,jstring id) {
  using namespace ssf2t::music;
  try {
    const auto pack=editor::load(Read(env,directory),Read(env,id));
    auto result=env->NewObjectArray(slots*5,env->FindClass("java/lang/String"),nullptr);
    int index=0;
    auto add=[&](const std::string& value){
      auto item=env->NewStringUTF(value.c_str());
      env->SetObjectArrayElement(result,index++,item);
      env->DeleteLocalRef(item);
    };
    for(unsigned i=0;i<slots;i++) {
      auto it=pack.tracks.find(i);
      auto t=it==pack.tracks.end()?Track{}:it->second;
      std::string label=editor::key(i);
      if (auto hint=editor::hint(i)) label+="  "+ssf2t::Tr(std::string(hint));
      add(label+" - "+ssf2t::Tr(std::string(t.file.empty()?"Original":"Custom")));
      add(t.file.string());add(std::to_string(t.volume));add(std::to_string(t.begin));add(std::to_string(t.end));
    }
    return result;
  } catch (...) { return nullptr; }
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_edit(
    JNIEnv* env,jclass,jstring directory,jstring cmd,jstring pack,jint slot,jstring value,jfloat volume,jint begin,jint end) {
  using namespace ssf2t::music;
  try {
    Path root=Read(env,directory);
    const auto op=Read(env,cmd),arg=Read(env,value);
    if (op=="create") {
      auto id=editor::create(root,arg);
      return save(root,{true,id,selection(root).gain});
    }
    auto p=editor::load(root,Read(env,pack));
    if (op=="rename") editor::renamePack(p,arg);
    else if (op=="delete") editor::erasePack(root,p);
    else if (op=="export") editor::exportZip(p,arg);
    else if (op=="restore") editor::change(p,slot,{},true);
    else if (op=="track") {
      Track track{arg,volume,begin,end};
      require(begin>=0 && ((!begin && !end) || (begin<end && end<=3600000)));
      Decoder decoder;
      float samples[2048];
      require(decoder.open(track) && decoder.next(samples,2048));
      editor::change(p,slot,track);
    } else return false;
    return true;
  } catch (...) { return false; }
}

extern "C" JNIEXPORT jobjectArray JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_packs(
    JNIEnv* env, jclass, jstring directory) {
  using namespace ssf2t::music;
  auto root=Read(env,directory);
  auto selected=selection(root);
  auto list=scan(root,true);
  auto result=env->NewObjectArray(3+list.size()*3,env->FindClass("java/lang/String"),nullptr);
  int index=0;
  auto add=[&](const std::string& s) {
    auto bytes=env->NewByteArray(s.size());
    env->SetByteArrayRegion(bytes,0,s.size(),reinterpret_cast<const jbyte*>(s.data()));
    auto cls=env->FindClass("java/lang/String");
    auto text=env->NewObject(cls,env->GetMethodID(cls,"<init>","([BLjava/lang/String;)V"),bytes,env->NewStringUTF("UTF-8"));
    env->SetObjectArrayElement(result,index++,text);
    env->DeleteLocalRef(bytes);
    env->DeleteLocalRef(text);
    env->DeleteLocalRef(cls);
  };
  add(selected.id); add(selected.enabled?"1":"0"); add(std::to_string(selected.gain));
  for (auto& p:list) {
    add(p.id); add(p.name);
    add(std::to_string(p.tracks.size())+" | "+std::to_string(p.bytes/1024)+" KiB  "+p.author+"  "+p.version+" "+p.description);
  }
  return result;
}
extern "C" JNIEXPORT jstring JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_fighterStatus(
    JNIEnv* env,jclass,jstring directory,jbooleanArray ready,jboolean diagnostics) {
  using namespace ssf2t::character;
  const std::filesystem::path folder = Read(env, directory);
  const auto user = folder.parent_path().parent_path();
  const auto report = InspectCharacterPackages(ResolveCharacterPackages(user, {}, user / "game"));
  const jboolean states[] = {static_cast<jboolean>(report.evil_ryu), static_cast<jboolean>(report.violent_ken)};
  if (ready && env->GetArrayLength(ready) == 2) env->SetBooleanArrayRegion(ready, 0, 2, states);
  std::string text="Evil Ryu - "+ssf2t::Tr(std::string(report.evil_ryu?"Ready":"Unavailable"))+
    "\nViolent Ken - "+ssf2t::Tr(std::string(report.violent_ken?"Ready":"Unavailable"));
  if (!diagnostics) return env->NewStringUTF(text.c_str());
  for (size_t i=0;i<kCharacterPackages.size();++i) {
    auto& p=kCharacterPackages[i];
    if (p.need==PackageNeed::kRequired && report.statuses[i]!=PackageStatus::kValid)
      text+="\n"+std::string(p.file)+" - "+ssf2t::Tr(std::string(report.statuses[i]==PackageStatus::kMissing?"Missing":"Invalid file"));
  }
  return env->NewStringUTF(text.c_str());
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_importFighter(
    JNIEnv* env,jclass,jstring directory,jstring source) {
  namespace fs=std::filesystem;
  try {
    const fs::path path=Read(env,source), dest=Read(env,directory);
    if (fs::file_size(path) > 4 * 1024 * 1024)
      return ssf2t::character::ImportCharacterArchive(dest.parent_path().parent_path(), path);
    std::string err;
    const auto hash=trg::update::Sha256FileHex(path,err);
    for (const auto& p:ssf2t::character::kCharacterPackages) {
      if (p.size!=fs::file_size(path) || trg::update::NormalizeSha256(hash)!=p.sha256) continue;
      fs::create_directories(dest);
      fs::rename(path,dest/p.file);
      return true;
    }
  } catch (...) {}
  return false;
}
extern "C" JNIEXPORT jstring JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_importPack(
    JNIEnv* env,jclass,jstring directory,jstring file,jstring replace) {
  std::string id;
  auto status=ssf2t::music::install(Read(env,directory),Read(env,file),Read(env,replace),id);
  return env->NewStringUTF(status==ssf2t::music::Result::Conflict?id.c_str():
                          status==ssf2t::music::Result::Installed?"":"!");
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_ssf2t_hdremix_dev_AndroidLauncherFiles_selectPack(
    JNIEnv* env,jclass,jstring directory,jstring id,jboolean enabled,jfloat gain) {
  return ssf2t::music::save(Read(env,directory),{enabled!=0,Read(env,id),gain});
}
