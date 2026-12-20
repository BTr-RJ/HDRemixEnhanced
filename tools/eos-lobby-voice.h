#pragma once

#include <eos_lobby.h>
#include <eos_rtc.h>
#include <eos_rtc_audio.h>
#include <eos_sdk.h>

#include <array>
#include <map>
#include <ostream>
#include <span>
#include <utility>

#include "online/eos_menu_link.h"
#include "online/lobby_voice.h"
#include "online/social.h"

namespace ssf2t::online {

inline EOS_Lobby_LocalRTCOptions MutedLobbyAudio() {
  EOS_Lobby_LocalRTCOptions options{};
  options.ApiVersion = EOS_LOBBY_LOCALRTCOPTIONS_API_LATEST;
  options.bLocalAudioDeviceInputStartsMuted = EOS_TRUE;
  return options;
}

class EosLobbyVoice {
  using Clock = std::chrono::steady_clock;

 public:
  void Start(EOS_HPlatform platform, EOS_HLobby lobby, EOS_ProductUserId local, std::ostream& log) {
    const auto rtc = EOS_Platform_GetRTCInterface(platform);
    if (!rtc) return;
    audio_ = EOS_RTC_GetAudioInterface(rtc);
    lobby_ = lobby;
    local_ = local;
    log_ = &log;
  }

  bool Available() const { return audio_ != nullptr; }

  void Stop() {
    ClearRoom();
  }

  void Pump(const EosMenuMailbox& mailbox, const std::string& lobby, EOS_ProductUserId peer, Clock::time_point now) {
    if (lobby != lobby_id_) {
      ClearRoom();
      lobby_id_ = lobby;
      settings_ = {};
      failed_ = false;
      room_available_ = Available() && !lobby_id_.empty() && !RoomName().empty();
    }
    if (peer != peer_) {
      peer_ = peer;
      peer_speaking_ = false;
      receiving_applied_ = false;
    }
    ReadRequests(mailbox, now);
    if (room_available_) {
      if (settings_.enabled && !failed_) {
        if (!joining_ && !leaving_ && !joined_) Join();
        if (joined_ && room_.empty()) FindRoom();
        if (joined_ && !room_.empty()) {
          ApplyReceiveSettings();
          SetSending((peer_ || !members_.empty()) && now < talk_until_);
        }
      } else if (joined_ && !leaving_) {
        Leave();
      }
    }
    Publish(mailbox);
  }

  void PumpGroup(const EosMenuMailbox& mailbox, const std::string& lobby, std::span<const EOS_ProductUserId> members,
                 Clock::time_point now) {
    if (lobby != lobby_id_) members_.clear();
    std::erase_if(members_, [&](const auto& entry) { return std::ranges::find(members, entry.first) == members.end(); });
    for (const auto member : members) {
      if (member && member != local_ && members_.try_emplace(member).second) receiving_applied_ = false;
    }
    Pump(mailbox, lobby, nullptr, now);
  }

 private:
  struct Participant {
    bool speaking = false;
    bool muted = false;
    bool audio_ready = false;
    bool preferences_set = false;
    int volume = 50;
  };

  static std::string VoiceUserId(EOS_ProductUserId user) {
    char text[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
    int32_t length = sizeof(text);
    return EOS_ProductUserId_ToString(user, text, &length) == EOS_EResult::EOS_Success ? text : "";
  }

  static std::string DevicesJson(const std::vector<VoiceDevice>& devices) {
    std::string json = "[";
    for (const auto& device : devices) {
      if (json.size() > 1) json += ',';
      json += "{\"id\":" + social_wire::Quote(device.id) + ",\"name\":" + social_wire::Quote(device.name) + '}';
    }
    return json + ']';
  }

  void Publish(const EosMenuMailbox& mailbox) {
    const char* status = !room_available_ ? "unavailable"
                         : failed_ ? "failed"
                         : !settings_.enabled ? "off"
                         : joined_ && !room_.empty() ? "ready" : "joining";
    std::string participants = "[";
    for (const auto& [id, member] : members_) {
      if (participants.size() > 1) participants += ',';
      participants += "{\"id\":" + social_wire::Quote(VoiceUserId(id)) +
                      ",\"speaking\":" + (member.speaking && !member.muted && !settings_.muted ? "true" : "false") +
                      ",\"muted\":" + (member.muted ? "true" : "false") +
                      ",\"volume\":" + std::to_string(member.volume) + '}';
    }
    participants += ']';
    const std::string state = "{\"lobby\":" + social_wire::Quote(lobby_id_) + ",\"status\":\"" + status +
                              "\",\"speaking\":" + (peer_speaking_ && !settings_.muted ? "true" : "false") +
                              ",\"talking\":" + (sending_ ? "true" : "false") +
                              ",\"inputs\":" + DevicesJson(inputs_) + ",\"outputs\":" + DevicesJson(outputs_) +
                              ",\"participants\":" + participants + '}';
    if (state != published_ && (members_.empty() || mailbox.CanSend("voice-state", outgoing_, 16)) &&
        mailbox.Send("voice-state", state, outgoing_)) published_ = state;
  }

  void ReadRequests(const EosMenuMailbox& mailbox, Clock::time_point now) {
    std::string wire;
    for (int i = 0; i < 32 && mailbox.Take("voice-request", wire, incoming_); ++i) {
      const auto message = trg::update::json::Parse(wire);
      if (!message || !message->IsObject() || !room_available_ || VoiceString(*message, "lobby") != lobby_id_) continue;
      const std::string op = VoiceString(*message, "op");
      if (op == "settings") {
        const auto settings = ReadVoiceSettings(*message);
        if (settings.enabled != settings_.enabled) {
          talk_until_ = {};
          failed_ = false;
          if (Available() && settings.enabled) QueryDevices();
        }
        if (settings.muted != settings_.muted || settings.volume != settings_.volume) receiving_applied_ = false;
        const bool changed = settings.input != settings_.input || settings.output != settings_.output;
        settings_ = settings;
        if (Available() && settings.enabled && changed) SetDevices();
      } else if (op == "talk") {
        talk_until_ = settings_.enabled && VoiceBool(*message, "held") ? now + kVoiceTalkLease : Clock::time_point{};
      } else if (op == "participant") {
        const auto id = VoiceString(*message, "id");
        const auto entry = std::ranges::find_if(members_, [&](const auto& member) { return VoiceUserId(member.first) == id; });
        if (entry != members_.end()) {
          const auto preferences = ReadVoiceSettings(*message);
          entry->second.muted = preferences.muted;
          entry->second.volume = preferences.volume;
          entry->second.preferences_set = true;
          if (!room_.empty() && entry->second.audio_ready) ApplyParticipant(entry->first, entry->second);
        }
      }
    }
  }

  void Join() {
    const auto rtc = MutedLobbyAudio();
    const EOS_Lobby_JoinRTCRoomOptions options{EOS_LOBBY_JOINRTCROOM_API_LATEST, lobby_id_.c_str(), local_, &rtc};
    joining_ = true;
    SetDevices();
    EOS_Lobby_JoinRTCRoom(lobby_, &options, this, OnJoin);
  }

  static void EOS_CALL OnJoin(const EOS_Lobby_JoinRTCRoomCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (!self.joining_ || (info->LobbyId && self.lobby_id_ != info->LobbyId)) return;
    self.joining_ = false;
    self.joined_ = info->ResultCode == EOS_EResult::EOS_Success;
    self.failed_ = !self.joined_ && self.settings_.enabled;
    *self.log_ << "voice_join=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  void Leave() {
    ClearAudio();
    const EOS_Lobby_LeaveRTCRoomOptions options{EOS_LOBBY_LEAVERTCROOM_API_LATEST, lobby_id_.c_str(), local_};
    leaving_ = true;
    EOS_Lobby_LeaveRTCRoom(lobby_, &options, this, OnLeave);
  }

  static void EOS_CALL OnLeave(const EOS_Lobby_LeaveRTCRoomCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (!self.leaving_ || (info->LobbyId && self.lobby_id_ != info->LobbyId)) return;
    self.leaving_ = false;
    self.joined_ = false;
    *self.log_ << "voice_leave=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  std::string RoomName() const {
    const EOS_Lobby_GetRTCRoomNameOptions options{EOS_LOBBY_GETRTCROOMNAME_API_LATEST, lobby_id_.c_str(), local_};
    std::array<char, 256> name{};
    uint32_t length = uint32_t(name.size());
    if (EOS_Lobby_GetRTCRoomName(lobby_, &options, name.data(), &length) != EOS_EResult::EOS_Success) return {};
    return name.data();
  }

  void FindRoom() {
    room_ = RoomName();
    if (room_.empty()) return;
    const EOS_RTCAudio_AddNotifyParticipantUpdatedOptions notify{
        EOS_RTCAUDIO_ADDNOTIFYPARTICIPANTUPDATED_API_LATEST, local_, room_.c_str()};
    participant_ = EOS_RTCAudio_AddNotifyParticipantUpdated(audio_, &notify, this, OnParticipant);
  }

  static void EOS_CALL OnParticipant(const EOS_RTCAudio_ParticipantUpdatedCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (!info->RoomName || self.room_ != info->RoomName) return;
    if (info->ParticipantId == self.peer_) self.peer_speaking_ = info->bSpeaking == EOS_TRUE;
    if (const auto it = self.members_.find(info->ParticipantId); it != self.members_.end()) {
      auto& member = it->second;
      member.speaking = info->bSpeaking == EOS_TRUE;
      if (!std::exchange(member.audio_ready, true) && member.preferences_set)
        self.ApplyParticipant(it->first, member);
    }
  }

  void SetSending(bool enabled) {
    if (room_.empty() || enabled == sending_) return;
    sending_ = enabled;
    const EOS_RTCAudio_UpdateSendingOptions options{EOS_RTCAUDIO_UPDATESENDING_API_LATEST, local_, room_.c_str(),
        enabled ? EOS_ERTCAudioStatus::EOS_RTCAS_Enabled : EOS_ERTCAudioStatus::EOS_RTCAS_Disabled};
    EOS_RTCAudio_UpdateSending(audio_, &options, this, OnSending);
  }

  static void EOS_CALL OnSending(const EOS_RTCAudio_UpdateSendingCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (info->ResultCode == EOS_EResult::EOS_Success || !info->RoomName || self.room_ != info->RoomName) return;
    self.failed_ = true;
    *self.log_ << "voice_sending_error=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  template <typename Info>
  static void EOS_CALL OnSettingsApplied(const Info* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (info->ResultCode != EOS_EResult::EOS_Success)
      *self.log_ << "voice_settings_error=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  void ApplyReceiveSettings() {
    if (receiving_applied_) return;
    const EOS_RTCAudio_UpdateReceivingVolumeOptions volume{EOS_RTCAUDIO_UPDATERECEIVINGVOLUME_API_LATEST, local_,
                                                           room_.c_str(), float(settings_.volume)};
    EOS_RTCAudio_UpdateReceivingVolume(audio_, &volume, this, OnSettingsApplied<EOS_RTCAudio_UpdateReceivingVolumeCallbackInfo>);
    SetReceiving(!settings_.muted);
    for (const auto& [id, member] : members_) {
      if (member.audio_ready && member.preferences_set) ApplyParticipant(id, member);
    }
    receiving_applied_ = true;
  }

  void ApplyParticipant(EOS_ProductUserId id, const Participant& participant) {
    SetReceiving(!settings_.muted && !participant.muted, id);
    const EOS_RTCAudio_UpdateParticipantVolumeOptions volume{EOS_RTCAUDIO_UPDATEPARTICIPANTVOLUME_API_LATEST,
                                                            local_, room_.c_str(), id, float(participant.volume)};
    EOS_RTCAudio_UpdateParticipantVolume(audio_, &volume, this, OnSettingsApplied<EOS_RTCAudio_UpdateParticipantVolumeCallbackInfo>);
  }

  void SetReceiving(bool enabled, EOS_ProductUserId id = nullptr) {
    const EOS_RTCAudio_UpdateReceivingOptions receive{EOS_RTCAUDIO_UPDATERECEIVING_API_LATEST, local_, room_.c_str(),
                                                      id, enabled ? EOS_TRUE : EOS_FALSE};
    EOS_RTCAudio_UpdateReceiving(audio_, &receive, this, OnSettingsApplied<EOS_RTCAudio_UpdateReceivingCallbackInfo>);
  }

  void SetDevices() {
    const EOS_RTCAudio_SetInputDeviceSettingsOptions input{EOS_RTCAUDIO_SETINPUTDEVICESETTINGS_API_LATEST,
                                                          local_, settings_.input.c_str(), EOS_TRUE};
    const EOS_RTCAudio_SetOutputDeviceSettingsOptions output{EOS_RTCAUDIO_SETOUTPUTDEVICESETTINGS_API_LATEST,
                                                            local_, settings_.output.c_str()};
    EOS_RTCAudio_SetInputDeviceSettings(audio_, &input, this, OnSettingsApplied<EOS_RTCAudio_OnSetInputDeviceSettingsCallbackInfo>);
    EOS_RTCAudio_SetOutputDeviceSettings(audio_, &output, this, OnSettingsApplied<EOS_RTCAudio_OnSetOutputDeviceSettingsCallbackInfo>);
  }

  void QueryDevices() {
    const EOS_RTCAudio_QueryInputDevicesInformationOptions input{EOS_RTCAUDIO_QUERYINPUTDEVICESINFORMATION_API_LATEST};
    const EOS_RTCAudio_QueryOutputDevicesInformationOptions output{EOS_RTCAUDIO_QUERYOUTPUTDEVICESINFORMATION_API_LATEST};
    EOS_RTCAudio_QueryInputDevicesInformation(audio_, &input, this, OnInputs);
    EOS_RTCAudio_QueryOutputDevicesInformation(audio_, &output, this, OnOutputs);
  }

  static void EOS_CALL OnInputs(const EOS_RTCAudio_OnQueryInputDevicesInformationCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (info->ResultCode != EOS_EResult::EOS_Success) return;
    auto& devices = self.inputs_;
    devices.clear();
    const EOS_RTCAudio_GetInputDevicesCountOptions count{EOS_RTCAUDIO_GETINPUTDEVICESCOUNT_API_LATEST};
    const uint32_t size = EOS_RTCAudio_GetInputDevicesCount(self.audio_, &count);
    for (uint32_t index = 0; index < size && index < 32; ++index) {
      const EOS_RTCAudio_CopyInputDeviceInformationByIndexOptions copy{
          EOS_RTCAUDIO_COPYINPUTDEVICEINFORMATIONBYINDEX_API_LATEST, index};
      EOS_RTCAudio_InputDeviceInformation* device = nullptr;
      if (EOS_RTCAudio_CopyInputDeviceInformationByIndex(self.audio_, &copy, &device) != EOS_EResult::EOS_Success) continue;
      if (device->DeviceId && device->DeviceName) devices.push_back({device->DeviceId, device->DeviceName});
      EOS_RTCAudio_InputDeviceInformation_Release(device);
    }
  }
  static void EOS_CALL OnOutputs(const EOS_RTCAudio_OnQueryOutputDevicesInformationCallbackInfo* info) {
    auto& self = *static_cast<EosLobbyVoice*>(info->ClientData);
    if (info->ResultCode != EOS_EResult::EOS_Success) return;
    auto& devices = self.outputs_;
    devices.clear();
    const EOS_RTCAudio_GetOutputDevicesCountOptions count{EOS_RTCAUDIO_GETOUTPUTDEVICESCOUNT_API_LATEST};
    const uint32_t size = EOS_RTCAudio_GetOutputDevicesCount(self.audio_, &count);
    for (uint32_t index = 0; index < size && index < 32; ++index) {
      const EOS_RTCAudio_CopyOutputDeviceInformationByIndexOptions copy{
          EOS_RTCAUDIO_COPYOUTPUTDEVICEINFORMATIONBYINDEX_API_LATEST, index};
      EOS_RTCAudio_OutputDeviceInformation* device = nullptr;
      if (EOS_RTCAudio_CopyOutputDeviceInformationByIndex(self.audio_, &copy, &device) != EOS_EResult::EOS_Success) continue;
      if (device->DeviceId && device->DeviceName) devices.push_back({device->DeviceId, device->DeviceName});
      EOS_RTCAudio_OutputDeviceInformation_Release(device);
    }
  }

  void Unsubscribe() {
    if (participant_ == EOS_INVALID_NOTIFICATIONID) return;
    EOS_RTCAudio_RemoveNotifyParticipantUpdated(audio_, participant_);
    participant_ = EOS_INVALID_NOTIFICATIONID;
  }

  void ClearAudio() {
    SetSending(false);
    if (!room_.empty()) SetReceiving(false);
    Unsubscribe();
    room_.clear();
    peer_speaking_ = false;
    for (auto& [_, member] : members_) {
      member.speaking = false;
      member.audio_ready = false;
    }
    talk_until_ = {};
    receiving_applied_ = false;
  }

  void ClearRoom() {
    ClearAudio();
    joining_ = false;
    joined_ = false;
    leaving_ = false;
  }

  EOS_HRTCAudio audio_ = nullptr;
  EOS_HLobby lobby_ = nullptr;
  EOS_ProductUserId local_ = nullptr, peer_ = nullptr;
  EOS_NotificationId participant_ = EOS_INVALID_NOTIFICATIONID;
  std::ostream* log_ = nullptr;
  std::string lobby_id_, room_, published_;
  VoiceSettings settings_;
  std::map<EOS_ProductUserId, Participant> members_;
  std::vector<VoiceDevice> inputs_, outputs_;
  Clock::time_point talk_until_{};
  unsigned incoming_ = 1, outgoing_ = 1;
  bool joined_ = false, joining_ = false, leaving_ = false, failed_ = false;
  bool room_available_ = false;
  bool peer_speaking_ = false, sending_ = false, receiving_applied_ = false;
};

}  // namespace ssf2t::online
