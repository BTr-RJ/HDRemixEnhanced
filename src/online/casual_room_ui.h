#pragma once

#include <array>
#include <deque>

#include <imgui.h>

#include "localization/ui_text.h"
#include "online/eos_menu_link.h"
#include "online/lobby_voice.h"
#include "online/social.h"

namespace ssf2t::online {

inline bool PickLobbyVoiceDevice(const char* label, const std::vector<VoiceDevice>& devices, std::string& selected) {
  const char* preview = Tr("System default");
  for (const auto& device : devices) {
    if (device.id == selected) preview = device.name.c_str();
  }
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    if (ImGui::Selectable(Tr("System default"), selected.empty())) {
      selected.clear();
      changed = true;
    }
    for (const auto& device : devices) {
      ImGui::PushID(device.id.c_str());
      if (ImGui::Selectable(device.name.c_str(), selected == device.id)) {
        selected = device.id;
        changed = true;
      }
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  return changed;
}

// The same room and voice mailboxes run on desktop and Android.
class CasualRoomUi {
 public:
  explicit CasualRoomUi(const std::filesystem::path& session)
      : room_(session), voice_(session / "casual-voice") {}

  void Poll() {
    using trg::update::json::Parse;
    std::string wire;
    for (int n = 0; n < 8 && room_.Take("casual-state", wire, state_received_); ++n) {
      const auto next = Parse(wire);
      if (!next || !next->IsObject()) continue;
      auto id = VoiceString(*next, "id");
      if (id != id_) {
        id_ = std::move(id);
        lines_.clear();
        draft_.fill('\0');
        status_.clear();
        voice_settings_ = {};
        watching_ = false;
        was_talking_ = false;
        panel_mic_frame_ = -2;
      }
      state_ = *next;
    }
    for (int n = 0; n < 16 && room_.Take("casual-chat", wire, chat_received_); ++n) {
      const auto line = Parse(wire);
      if (!line || !line->IsObject() || VoiceString(*line, "id") != id_ || id_.empty()) continue;
      if (lines_.size() == kLobbyChatHistory) lines_.pop_front();
      lines_.push_back({VoiceString(*line, "from"), VoiceString(*line, "text")});
    }
    for (int n = 0; n < 16 && voice_.Take("voice-state", wire, voice_received_); ++n) {
      const auto next = Parse(wire);
      if (next && next->IsObject()) voice_state_ = *next;
    }
  }

  bool Available() const { return state_.IsObject(); }
  bool InRoom() const { return !id_.empty(); }
  bool VoiceEnabled() const { return InRoom() && voice_settings_.enabled; }
  bool VoiceReady() const {
    return VoiceEnabled() && VoiceString(voice_state_, "lobby") == id_ && VoiceString(voice_state_, "status") == "ready";
  }

  void TickVoice(bool held, bool can_transmit) {
    const bool panel_held = panel_mic_frame_ >= ImGui::GetFrameCount() - 1;
    const bool talking = can_transmit && (held || panel_held) && VoiceReady();
    if (!talking && !was_talking_) return;
    if (talking && ImGui::GetTime() < next_talk_) return;
    if (VoiceRequest("talk", talking ? ",\"held\":true" : ",\"held\":false")) was_talking_ = talking;
    next_talk_ = ImGui::GetTime() + 0.1;
  }

  void Draw(bool can_use_mic) {
    if (!InRoom()) {
      ImGui::SliderInt(Tr("Capacity"), &capacity_, 2, 8);
      ImGui::Checkbox(Tr("Private room"), &private_);
      if (ImGui::Button(Tr("Create room"))) {
        Send("host", {}, ",\"capacity\":" + std::to_string(capacity_) + ",\"private\":" + (private_ ? "true" : "false"));
      }
      ImGui::SameLine();
      if (ImGui::Button(Tr("Search"))) Send("search", {});
      if (const auto* rooms = state_.Find("rooms"); rooms && rooms->IsArray()) {
        size_t index = 0;
        for (const auto& room : rooms->AsArray()) {
          ImGui::PushID(int(++index));
          const auto* capacity = room.Find("capacity");
          ImGui::Text("%s %zu (%lld)", Tr("Room"), index, static_cast<long long>(capacity ? capacity->AsInt64().value_or(0) : 0));
          ImGui::SameLine();
          if (ImGui::SmallButton(Tr("Join"))) Send("join", VoiceString(room, "id"));
          ImGui::PopID();
        }
      }
    } else {
      DrawMembers();
      if (ImGui::SmallButton(watching_ ? Tr("Stop watching") : Tr("Watch match"))) {
        if (Send(watching_ ? "spectate.stop" : "spectate", id_)) watching_ = !watching_;
      }
      if (watching_) ImGui::TextWrapped("%s", Tr("Open Multiplayer to watch the current match."));
      if (ImGui::SmallButton(Tr("Enter queue"))) Send(requeue_ ? "queue_again" : "queue", id_);
      ImGui::SameLine();
      if (ImGui::SmallButton(Tr("Leave queue"))) Send("watch", id_);
      ImGui::SameLine();
      if (ImGui::SmallButton(Tr("Leave room"))) Send("leave", id_);
      ImGui::Checkbox(Tr("Rejoin queue after losing"), &requeue_);
      if (VoiceBool(state_, "owner") && ImGui::SmallButton(Tr("Assign fighters"))) Send("assign", id_);
      DrawChat();
      if (can_use_mic) DrawVoice();
    }
    const auto status = VoiceString(state_, "status");
    if (status == "creating" || status == "searching" || status == "joining") ImGui::TextDisabled("%s", Tr("Connecting..."));
    if (status == "room_unavailable" || status == "search_failed" || status == "leave_failed")
      ImGui::TextWrapped("%s", Tr("Not available right now."));
    if (!status_.empty()) ImGui::TextWrapped("%s", status_.c_str());
  }

 private:
  using Value = trg::update::json::Value;
  struct ChatLine {
    std::string sender;
    std::string text;
  };

  bool Send(std::string_view op, std::string_view id, const std::string& options = {}) {
    if (!room_.CanSend("casual-command", command_sent_, 4) ||
        !room_.Send("casual-command", "{\"op\":" + social_wire::Quote(op) + ",\"id\":" + social_wire::Quote(id) +
                                       options + '}', command_sent_))
      status_ = Tr("Not available right now.");
    else
      status_.clear();
    return status_.empty();
  }

  std::string Name(const std::string& id) const {
    const auto* names = state_.Find("names");
    const auto name = names ? VoiceString(*names, id.c_str()) : std::string{};
    return name.empty() ? Tr("Epic player") : name;
  }

  void DrawMembers() const {
    const auto* view = state_.Find("room");
    const auto* members = view ? view->Find("members") : nullptr;
    if (!members || !members->IsArray()) return;
    const auto* queue = view->Find("queue");
    for (const auto& member : members->AsArray()) {
      const auto id = VoiceString(member, "id");
      const auto* key = member.Find("role");
      static constexpr const char* roles[] = {"Watching", "In queue", "Fighting", "Waiting for challenger"};
      const auto role = key ? key->AsInt64().value_or(-1) : -1;
      const auto name = Name(id);
      ImGui::Text("%s%s", name.c_str(), VoiceBool(member, "owner") ? " *" : "");
      if (role >= 0 && role <= 3) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", Tr(roles[role]));
      }
      if (role == 1 && queue && queue->IsArray()) {
        size_t position = 0;
        for (const auto& entry : queue->AsArray()) {
          ++position;
          if (entry.IsString() && entry.AsString() == id) {
            ImGui::SameLine();
            ImGui::TextDisabled("#%zu", position);
            break;
          }
        }
      }
    }
  }

  void DrawChat() {
    ImGui::Separator();
    if (ImGui::BeginChild("##casual_chat_history", ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * 4.0f))) {
      const bool bottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
      for (const auto& line : lines_) ImGui::TextWrapped("%s: %s", Name(line.sender).c_str(), line.text.c_str());
      if (bottom) ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
    const bool enter = ImGui::InputText("##casual_chat", draft_.data(), draft_.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if ((ImGui::SmallButton(Tr("Send")) || enter) && draft_[0] && room_.CanSend("casual-chat-send", chat_sent_, 4)) {
      const auto wire = social_wire::Quote(draft_.data());
      if (DecodeLobbyChatText(wire) &&
          room_.Send("casual-chat-send", "{\"id\":" + social_wire::Quote(id_) + ",\"text\":" + wire + '}', chat_sent_))
        draft_.fill('\0');
    }
  }

  bool VoiceRequest(std::string_view op, const std::string& options) {
    return voice_.CanSend("voice-request", voice_sent_, 8) &&
           voice_.Send("voice-request", "{\"lobby\":" + social_wire::Quote(id_) + ",\"op\":" +
                         social_wire::Quote(op) + options + '}', voice_sent_);
  }

  void DrawVoice() {
    if (VoiceString(voice_state_, "lobby") != id_) return;
    const auto status = VoiceString(voice_state_, "status");
    if (status == "unavailable" || status.empty()) return;
    ImGui::Separator();
    auto settings = voice_settings_;
    bool changed = ImGui::Checkbox(Tr("Enable voice"), &settings.enabled);
    if (settings.enabled && status != "off") {
      const auto inputs = ReadVoiceDevices(voice_state_, "inputs");
      const auto outputs = ReadVoiceDevices(voice_state_, "outputs");
      if (!inputs.empty()) changed |= PickLobbyVoiceDevice(Tr("Microphone"), inputs, settings.input);
      if (!outputs.empty()) changed |= PickLobbyVoiceDevice(Tr("Audio output"), outputs, settings.output);
    }
    if (changed && VoiceRequest("settings", std::string(",\"enabled\":") + (settings.enabled ? "true" : "false") +
                 ",\"input\":" + social_wire::Quote(settings.input) + ",\"output\":" + social_wire::Quote(settings.output)))
      voice_settings_ = std::move(settings);
    if (!VoiceEnabled()) return;
    if (status != "ready") {
      ImGui::TextDisabled("%s", status == "failed" ? Tr("Not available right now.") : Tr("Connecting..."));
      return;
    }
    ImGui::PushID("casual_ptt");
    ImGui::Button(Tr("Microphone"));
    panel_mic_frame_ = ImGui::IsItemActive() ? ImGui::GetFrameCount() : -2;
    ImGui::PopID();
    const auto* participants = voice_state_.Find("participants");
    if (!participants || !participants->IsArray()) return;
    for (const auto& participant : participants->AsArray()) {
      const auto id = VoiceString(participant, "id");
      if (id.empty()) continue;
      ImGui::PushID(id.c_str());
      ImGui::TextUnformatted(Name(id).c_str());
      if (VoiceBool(participant, "speaking")) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", Tr("Speaking"));
      }
      bool muted = VoiceBool(participant, "muted");
      int volume = ReadVoiceSettings(participant).volume;
      const bool mute_changed = ImGui::Checkbox(Tr("Mute"), &muted);
      const bool volume_changed = ImGui::SliderInt(Tr("Volume"), &volume, 0, 100);
      if (mute_changed || volume_changed)
        VoiceRequest("participant", ",\"id\":" + social_wire::Quote(id) + ",\"volume\":" + std::to_string(volume) +
                                        ",\"muted\":" + (muted ? "true" : "false"));
      ImGui::PopID();
    }
  }

  EosMenuMailbox room_, voice_;
  Value state_, voice_state_;
  std::string id_, status_;
  std::deque<ChatLine> lines_;
  std::array<char, kLobbyChatTextBytes + 1> draft_{};
  unsigned state_received_ = 1, command_sent_ = 1, chat_received_ = 1, chat_sent_ = 1;
  unsigned voice_received_ = 1, voice_sent_ = 1;
  int capacity_ = 8;
  int panel_mic_frame_ = -2;
  double next_talk_ = 0;
  VoiceSettings voice_settings_;
  bool watching_ = false;
  bool private_ = false, requeue_ = true, was_talking_ = false;
};

}  // namespace ssf2t::online
