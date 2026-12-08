#pragma once

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include "updater/json.h"

namespace ssf2t::online {

inline constexpr auto kVoiceTalkLease = std::chrono::milliseconds(400);

struct VoiceDevice {
  std::string id;
  std::string name;
};

struct VoiceSettings {
  bool enabled = false;
  bool muted = false;
  int volume = 50;
  std::string input;
  std::string output;
};

inline std::string VoiceString(const trg::update::json::Value& root, const char* key) {
  const auto* value = root.Find(key);
  return value && value->IsString() ? value->AsString() : std::string{};
}

inline bool VoiceBool(const trg::update::json::Value& root, const char* key) {
  const auto* value = root.Find(key);
  return value && value->IsBool() && value->AsBool();
}

inline VoiceSettings ReadVoiceSettings(const trg::update::json::Value& root) {
  VoiceSettings settings;
  settings.enabled = VoiceBool(root, "enabled");
  settings.muted = VoiceBool(root, "muted");
  if (const auto* volume = root.Find("volume"); volume && volume->IsNumber()) {
    settings.volume = int(std::clamp(volume->AsNumber(), 0.0, 100.0));
  }
  settings.input = VoiceString(root, "input");
  settings.output = VoiceString(root, "output");
  return settings;
}

inline std::vector<VoiceDevice> ReadVoiceDevices(const trg::update::json::Value& root, const char* key) {
  std::vector<VoiceDevice> devices;
  const auto* list = root.Find(key);
  if (!list || !list->IsArray()) return devices;
  for (const auto& item : list->AsArray()) {
    VoiceDevice device{VoiceString(item, "id"), VoiceString(item, "name")};
    if (!device.id.empty() && !device.name.empty()) devices.push_back(std::move(device));
  }
  return devices;
}

}  // namespace ssf2t::online