#pragma once

// The game's end of the social mailbox (src/online/social.h): the bridge's snapshot of friends, requests and invitations,
// and the requests the game's screens send back. Everything is polled from the UI thread; nothing blocks.

#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include "online/eos_menu_link.h"
#include "online/lobby_voice.h"
#include "online/protocol.h"
#include "online/social.h"
#include "updater/json.h"

namespace ssf2t::online {

struct VoiceState {
  std::string lobby;
  std::string status;
  bool speaking = false;
  bool talking = false;
  std::vector<VoiceDevice> inputs;
  std::vector<VoiceDevice> outputs;
};

struct SocialReply {
  std::string code;  // "ok", "not_found", "unavailable", "expired", "error", ...
  std::optional<PlayerMatchAd> ad;
};

class SocialClient {
 public:
  explicit SocialClient(const std::filesystem::path& control) : mailbox_(control / "social") {}

  // The control folder the game and the bridge share; empty when the bridge is not in use.
  static std::filesystem::path ControlFolder() {
    const char* directory = std::getenv("SSF2T_EOS_MENU_CONTROL");
    return directory && *directory ? std::filesystem::path(directory) : std::filesystem::path();
  }

  void Poll() {
    std::string text;
    while (mailbox_.Take("event", text, received_)) {
      const auto root = trg::update::json::Parse(text);
      if (!root || !root->IsObject()) continue;
      std::lock_guard<std::mutex> lock(mutex_);
      if (const auto snapshot = DecodeSocialSnapshot(*root)) {
        snapshot_ = *snapshot;
        seen_ = true;
      } else if (social_wire::Text(root->Find("ev")) == "overlay.expired") {
        overlay_join_.reset();
        overlay_expired_ = true;
      } else if (social_wire::Text(root->Find("ev")) == "overlay.join") {
        if (const auto* ad = root->Find("ad"); ad && ad->IsObject()) overlay_join_ = DecodePlayerMatchAd(*ad);
      } else if (const auto* re = root->Find("re"); re && re->IsNumber() && re->AsInt64()) {
        SocialReply reply;
        reply.code = social_wire::Text(root->Find("code"));
        if (const auto* ad = root->Find("ad"); ad && ad->IsObject()) reply.ad = DecodePlayerMatchAd(*ad);
        replies_[int(*re->AsInt64())] = std::move(reply);
      }
    }
    PollChat();
    PollVoice();
  }

  std::optional<PlayerMatchAd> TakeOverlayJoin() {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(overlay_join_, std::nullopt);
  }

  bool OverlayExpired() { return std::exchange(overlay_expired_, false); }
  void CancelOverlay(const std::string& session) { mailbox_.Send("overlay-cancel", session, cancelled_); }

  LobbyChatHistory& Chat() { return chat_; }
  const std::string& ChatStatus() const { return chat_status_; }

  bool SendChat(std::string_view text) {
    if (chat_.Room().empty()) return false;
    const std::string wire = social_wire::Quote(text);
    if (!DecodeLobbyChatText(wire)) {
      chat_status_ = "invalid";
      return false;
    }
    if (mailbox_.Send("chat-send", chat_.Room() + ' ' + wire, chat_sent_)) return true;
    chat_status_ = "failed";
    return false;
  }

  const VoiceState& Voice() const { return voice_; }
  const VoiceSettings& VoicePreferences() const { return voice_settings_; }

  bool SetVoicePreferences(const VoiceSettings& settings) {
    if (voice_.lobby.empty()) return false;
    const std::string wire = "{\"op\":\"settings\",\"lobby\":" + social_wire::Quote(voice_.lobby) +
        ",\"enabled\":" + (settings.enabled ? "true" : "false") + ",\"muted\":" + (settings.muted ? "true" : "false") +
        ",\"volume\":" + std::to_string(settings.volume) + ",\"input\":" + social_wire::Quote(settings.input) +
        ",\"output\":" + social_wire::Quote(settings.output) + '}';
    if (!mailbox_.Send("voice-request", wire, voice_out_)) return false;
    voice_settings_ = settings;
    return true;
  }

  void VoiceTalk(bool held) {
    if (voice_.lobby.empty()) return;
    const std::string wire = "{\"op\":\"talk\",\"lobby\":" + social_wire::Quote(voice_.lobby) +
        ",\"held\":" + (held ? "true}" : "false}");
    mailbox_.Send("voice-request", wire, voice_out_);
  }

  SocialSnapshot Snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_;
  }
  bool HasInvite(std::string_view id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::any_of(snapshot_.invites.begin(), snapshot_.invites.end(), [&](const auto& invite) {
      return invite.id == id;
    });
  }

  // False until the bridge has said anything: no bridge, no Epic sign-in, or Online play off.
  bool Active() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return seen_ && snapshot_.ready;
  }

  // Sends a request; its answer is taken with TakeReply(seq). 0 when the request could not be written.
  int Send(std::string_view op, std::string_view id = {}, std::string_view name = {}) {
    const int seq = ++seq_;
    return mailbox_.Send("request", EncodeSocialRequest(seq, op, id, name), sent_) ? seq : 0;
  }

  std::optional<SocialReply> TakeReply(int seq) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = replies_.find(seq);
    if (it == replies_.end()) return std::nullopt;
    SocialReply reply = std::move(it->second);
    replies_.erase(it);
    return reply;
  }

 private:
  void PollChat() {
    std::string wire;
    for (unsigned i = 0; i < kLobbyChatHistory && mailbox_.Take("chat-event", wire, chat_received_); ++i) {
      const auto separator = wire.find(' ');
      if (separator == std::string::npos) continue;
      const std::string_view kind(wire.data(), separator);
      const auto value = trg::update::json::Parse(std::string_view(wire).substr(separator + 1));
      if (!value || !value->IsString()) continue;
      const auto& text = value->AsString();
      if (kind == "room") {
        if (chat_.SetRoom(text)) chat_status_.clear();
      } else if (kind == "local" || kind == "peer") {
        chat_.Add(kind == "local", text);
        if (kind == "local") chat_status_.clear();
      } else if (kind == "status") {
        chat_status_ = text;
      }
    }
  }

  void PollVoice() {
    std::string wire;
    for (int i = 0; i < 32 && mailbox_.Take("voice-state", wire, voice_in_); ++i) {
      const auto root = trg::update::json::Parse(wire);
      if (!root || !root->IsObject()) continue;
      const auto lobby = VoiceString(*root, "lobby");
      if (lobby != voice_.lobby) {
        voice_settings_.enabled = false;
        voice_settings_.muted = false;
      }
      voice_ = {lobby, VoiceString(*root, "status"), VoiceBool(*root, "speaking"), VoiceBool(*root, "talking"),
                ReadVoiceDevices(*root, "inputs"), ReadVoiceDevices(*root, "outputs")};
    }
  }

  EosMenuMailbox mailbox_;
  mutable std::mutex mutex_;
  SocialSnapshot snapshot_;
  std::optional<PlayerMatchAd> overlay_join_;
  unsigned cancelled_ = 1;
  bool overlay_expired_ = false;
  std::map<int, SocialReply> replies_;
  unsigned received_ = 1, sent_ = 1;
  unsigned chat_received_ = 1, chat_sent_ = 1;
  unsigned voice_in_ = 1, voice_out_ = 1;
  VoiceState voice_;
  VoiceSettings voice_settings_;
  LobbyChatHistory chat_;
  std::string chat_status_;
  int seq_ = 0;
  bool seen_ = false;
};

}  // namespace ssf2t::online
