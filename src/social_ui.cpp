#include "social_ui.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include <trg/platform.h>

#include <rex/ui/imgui_dialog.h>
#include <rex/ui/virtual_key.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include "infinite_time.h"
#include "launcher.h"
#include "localization/ui_text.h"
#include "modal_dialog.h"
#include "online/casual_room_ui.h"
#include "online/desktop_eos.h"
#include "online/social_client.h"
#include "online/tournament_wire.h"
#include "online_runtime.h"
#include "player_match_invite.h"

namespace ssf2t {
namespace {

constexpr ImGuiWindowFlags kWindowFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                          ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar;
constexpr double kPollSeconds = 0.1;
constexpr size_t kInputZOrder = 1000;

rex::ui::ImGuiDrawer* g_drawer = nullptr;
std::function<void(std::function<void()>)> g_post;
std::unique_ptr<online::SocialClient> g_client;  // UI thread only
std::unique_ptr<online::CasualRoomUi> g_casual_room;
std::set<std::string> g_prompted;                // invitations already shown
std::string g_status;                            // the last result, shown in the Friends list
double g_status_until = 0;
std::unique_ptr<rex::ui::WindowInputListener> g_key;
rex::ui::Window* g_key_window = nullptr;
std::atomic<bool> g_lobby_visible = false;
std::atomic<bool> g_match_playing = false;
std::atomic<bool> g_spectating = false;
bool UnsafeToSwitch() {
  return g_match_playing.load() || g_spectating.load() || Online().OfflineOperationActive();
}
#if defined(_WIN32)
std::atomic<uint16_t> g_menu_pad_buttons{0};
#endif
bool g_ptt_held = false;  // UI thread only.
bool g_casual_ptt_held = false;
tournament::View g_tournament;
std::atomic_bool g_tournament_menu = false;
std::atomic_bool g_show_tournament = false;
std::atomic_int g_tournament_action = 0;
unsigned g_tournament_sent = 1;
unsigned g_tournament_received = 1;
bool g_tournament_dialog = false;
bool g_tournament_pending = false;
std::optional<online::PlayerMatchAd> g_deferred_tournament_join;

enum class SocialPanel { kNone, kFriends, kVoice, kInvite };
SocialPanel g_requested_panel = SocialPanel::kNone;
SocialPanel g_visible_panel = SocialPanel::kNone;
ModalDialog* g_social_panel = nullptr;

bool InLobby() {
  return g_lobby_visible.load() && !g_match_playing.load();
}

bool CanOpenChat() {
  return g_client->Active() && (InLobby() || (g_casual_room && g_casual_room->InRoom()));
}

void RequestSocialPanel(SocialPanel panel) {
  if (online::DesktopEosInputCaptured() || (ModalDialog::AnyOpen() && !g_social_panel)) return;
  if (g_visible_panel == panel) return;
  g_requested_panel = panel;
  if (g_social_panel) g_social_panel->RequestClose();
}

class SocialPanelDialog : public ModalDialog {
 protected:
  SocialPanelDialog(rex::ui::ImGuiDrawer* drawer, SocialPanel panel) : ModalDialog(drawer) {
    g_social_panel = this;
    g_visible_panel = panel;
  }

  ~SocialPanelDialog() override {
    g_social_panel = nullptr;
    g_visible_panel = SocialPanel::kNone;
  }
};

// What to do with the answer of a request that opens a room: hand it to the game as an accepted invitation.
struct PendingJoin {
  int seq = 0;
  InputSource source = InputSource::kMouse;
};
std::vector<PendingJoin> g_joins;
std::map<int, std::string> g_notices;  // request -> what to say when it is answered

void Say(const std::string& text) {
  g_status = text;
  g_status_until = ImGui::GetTime() + 6.0;
}

std::string Describe(const std::string& code) {
  if (code == "ok") return Tr("Done.");
  if (code == "not_found") return Tr("Nobody found with that name.");
  if (code == "self") return Tr("That is you.");
  if (code == "player_found") return Tr("Epic player found.");
  if (code == "lookup_busy") return Tr("Wait a moment before searching again.");
  if (code == "lookup_failed") return Tr("Epic player search is unavailable.");
  if (code == "no_lobby") return Tr("Create an Online Match room first.");
  if (code == "expired") return Tr("That room is no longer open.");
  if (code == "unavailable") return Tr("Not available right now.");
  if (code == "no_scope") return Tr("Friend requests are managed in the Epic Games launcher.");
  return Tr("Epic could not do that.");
}

constexpr ImVec4 kPanelText{0.98f, 0.92f, 0.86f, 1.0f};
constexpr ImVec4 kPanelMuted{0.80f, 0.74f, 0.80f, 1.0f};
constexpr ImVec4 kPanelLine{0.36f, 0.29f, 0.38f, 1.0f};
constexpr ImVec4 kPanelAccent{1.0f, 0.70f, 0.40f, 1.0f};
constexpr ImVec4 kPanelFocus{0.49f, 0.78f, 1.0f, 1.0f};
constexpr ImVec4 kPanelFill{0.09f, 0.07f, 0.11f, 0.98f};

enum class PanelPlacement { kMenu, kFriends, kLobby, kLobbyActions, kPrompt };

float SocialPanelFont(const ImGuiIO& io, float size_at_1080p) {
  return std::clamp(size_at_1080p * io.DisplaySize.y / 1080.0f, 18.0f, 52.0f);
}

bool BeginOnlinePanel(const char* id, const char* title, const ImGuiIO& io, bool* focused, float width_in_fonts,
                      PanelPlacement placement, const char* shortcut = nullptr, float base_font_size = 0.0f) {
  ImGui::PushFont(LauncherRegularFont(), base_font_size);
  const float font = ImGui::GetFontSize();
  const bool wide = io.DisplaySize.x >= io.DisplaySize.y * 1.55f;
  const float width_limit = io.DisplaySize.x * (wide ? 0.69f : 0.88f);
  const float width = std::min(width_in_fonts * font, width_limit);
  const bool friends = placement == PanelPlacement::kFriends;
  const bool menu = friends || placement == PanelPlacement::kMenu;
  const bool lobby = placement == PanelPlacement::kLobby;
  const bool lobby_actions = placement == PanelPlacement::kLobbyActions;
  const float center_y = menu ? 0.53f : lobby ? 0.63f : lobby_actions ? 0.56f : 0.48f;
  const float menu_left = std::min(io.DisplaySize.x * 0.065f, (io.DisplaySize.x - width) * 0.5f);
  ImGui::SetNextWindowPos({menu ? menu_left : io.DisplaySize.x * 0.5f, io.DisplaySize.y * center_y},
                          ImGuiCond_Always, {menu ? 0.0f : 0.5f, 0.5f});
  const float height_fraction = friends ? 0.62f : lobby || lobby_actions ? 0.54f : 0.82f;
  const float max_height = io.DisplaySize.y * height_fraction;
  ImGui::SetNextWindowSizeConstraints({width, 0}, {width, max_height});
  if (!*focused) {
    *focused = true;
    ImGui::SetNextWindowFocus();
  }
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {font, font * 0.75f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {font * 0.62f, font * 0.34f});
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {font * 0.64f, font * 0.4f});
  ImGui::PushStyleColor(ImGuiCol_WindowBg, kPanelFill);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.07f, 0.055f, 0.09f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, kPanelText);
  ImGui::PushStyleColor(ImGuiCol_TextDisabled, kPanelMuted);
  ImGui::PushStyleColor(ImGuiCol_Border, kPanelLine);
  ImGui::PushStyleColor(ImGuiCol_Separator, kPanelLine);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.23f, 0.17f, 0.25f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.12f, 0.31f, 0.49f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.10f, 0.37f, 0.60f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.13f, 0.27f, 0.42f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.18f, 0.38f, 0.56f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.14f, 0.33f, 0.53f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.17f, 0.13f, 0.21f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.17f, 0.28f, 0.41f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.18f, 0.33f, 0.50f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_CheckMark, kPanelFocus);
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, kPanelFocus);
  ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, kPanelFill);
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, kPanelLine);
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, kPanelMuted);
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, kPanelFocus);
  ImGui::PushStyleColor(ImGuiCol_NavHighlight, kPanelFocus);
  if (!ImGui::Begin(id, nullptr, kWindowFlags)) return false;

  auto* draw = ImGui::GetWindowDrawList();
  const auto window = ImGui::GetWindowPos();
  const auto window_size = ImGui::GetWindowSize();
  draw->PushClipRect(window, {window.x + window_size.x, window.y + window_size.y});
  draw->AddLine({window.x + 1.0f, window.y + 1.0f},
                {window.x + window_size.x - 1.0f, window.y + 1.0f}, ImGui::GetColorU32(kPanelAccent), 2.0f);
  draw->PopClipRect();

  const auto pos = ImGui::GetCursorScreenPos();
  const float available = ImGui::GetContentRegionAvail().x;
  ImFont* heading_font = LauncherSemiboldFont();
  if (!heading_font) heading_font = ImGui::GetFont();
  const float shortcut_width = shortcut ? ImGui::CalcTextSize(shortcut).x + font : 0.0f;
  const float heading_width = heading_font->CalcTextSizeA(font, available, 0.0f, title).x;
  const float heading = std::min(font * 1.82f, font * std::max(available - shortcut_width - font * 0.4f, font) /
                                                 std::max(heading_width, 1.0f));
  draw->PushClipRect(pos, {pos.x + available - shortcut_width, pos.y + font * 2.05f}, true);
  const int begin = draw->VtxBuffer.Size;
  draw->AddText(heading_font, heading, pos, ImGui::GetColorU32(kPanelAccent), title);
  for (int i = begin; i < draw->VtxBuffer.Size; ++i)
    draw->VtxBuffer[i].pos.x += (pos.y + heading - draw->VtxBuffer[i].pos.y) * 0.16f;
  draw->PopClipRect();
  if (shortcut) {
    draw->AddText({pos.x + available - shortcut_width + font, pos.y + font * 0.62f},
                  ImGui::GetColorU32(kPanelMuted), shortcut);
  }
  ImGui::Dummy({0, font * 2.02f});
  ImGui::Separator();
  return true;
}

void EndOnlinePanel() {
  ImGui::End();
  ImGui::PopStyleColor(22);
  ImGui::PopStyleVar(6);
  ImGui::PopFont();
}

void DrawOnlineNotice(std::string_view text, bool voice_during_fight, int slot = 0, float requested_font_size = 0.0f) {
  const auto area = ImGui::GetIO().DisplaySize;
  const float font_size = requested_font_size > 0.0f ? requested_font_size : ImGui::GetFontSize();
  ImFont* font = LauncherRegularFont();
  if (!font) font = ImGui::GetFont();
  const float height = font_size * 1.65f;
  const float inset = font_size * 0.52f;
  const float right = area.x * 0.95f;
  const float width = std::min(font->CalcTextSizeA(font_size, area.x, 0, text.data(), text.data() + text.size()).x +
                                   2.0f * inset,
                               area.x * (voice_during_fight ? 0.35f : 0.54f));
  const float x = voice_during_fight ? (area.x - width) * 0.5f : right - width;
  const float y = voice_during_fight ? area.y * 0.95f - height - (slot - 2) * (height + 3.0f)
                                     : area.y * 0.84f - height - slot * (height + 4.0f);
  auto* draw = ImGui::GetForegroundDrawList();
  draw->AddRectFilled({x, y}, {x + width, y + height}, ImGui::GetColorU32(kPanelFill));
  draw->AddRect({x, y}, {x + width, y + height}, ImGui::GetColorU32(kPanelLine));
  draw->AddLine({x, y}, {x + width, y}, ImGui::GetColorU32(voice_during_fight ? kPanelFocus : kPanelAccent));
  draw->PushClipRect({x + inset, y}, {x + width - inset, y + height}, true);
  draw->AddText(font, font_size, {x + inset, y + (height - font_size) * 0.5f}, ImGui::GetColorU32(kPanelText),
                text.data(), text.data() + text.size());
  draw->PopClipRect();
}

// The key that activates a button is still down on the frame it does; a mouse click is a release.
InputSource ActivationSource() {
  if (ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown)) return InputSource::kController;
  if (ImGui::IsKeyDown(ImGuiKey_Enter) || ImGui::IsKeyDown(ImGuiKey_KeypadEnter) || ImGui::IsKeyDown(ImGuiKey_Space))
    return InputSource::kKeyboard;
  return InputSource::kMouse;
}

void Hint(const char* text) {
  ImGui::Spacing();
  ImGui::TextDisabled("%s", text);
}

// A request whose answer is a room: the game joins it as it joins an accepted invitation.
struct RoomSwitch {
  online::PlayerMatchAd ad;
  InputSource source;
  bool overlay;
  double expires;
  bool confirmed = false;
};
std::optional<RoomSwitch> g_switch;
double g_invite_error_until = 0;

void CancelSwitch(bool error) {
  if (g_switch && g_switch->overlay) g_client->CancelOverlay(g_switch->ad.session);
  g_switch.reset();
  if (error) g_invite_error_until = ImGui::GetTime() + 5;
}

class ConfirmSwitch final : public ModalDialog {
 public:
  explicit ConfirmSwitch(rex::ui::ImGuiDrawer* drawer) : ModalDialog(drawer) {}
  ~ConfirmSwitch() override {
    if (!deferred_ && g_switch && !g_switch->confirmed) CancelSwitch(false);
  }

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (!g_switch || UnsafeToSwitch()) {
      deferred_ = true;
      RequestClose();
      return;
    }
    if (BeginOnlinePanel("##switch_room", Tr("Online Match invite"), io, &focused_, 32.0f, PanelPlacement::kPrompt)) {
      ImGui::TextWrapped("%s", Tr("Leave this lobby? If you host it, the other players will be disconnected."));
      if (ImGui::Button(Tr("Leave and join"))) {
        g_switch->confirmed = true;
        RequestClose();
      }
      ImGui::SameLine();
      if (ImGui::Button(Tr("Cancel"))) RequestClose();
    }
    EndOnlinePanel();
  }

 private:
  bool focused_ = false, deferred_ = false;
};

// Both accept paths use the same gate. Only the bridge can confirm completion
// of DestroyLobby/LeaveLobby. Never block the simulation waiting on EOS.
void PumpRoomSwitch() {
  using Result = online::OnlineService::SwitchResult;
  if (UnsafeToSwitch() || !g_switch) return;
  auto& next = *g_switch;
  const auto result = Online().PrepareRoomSwitch(next.confirmed);
  if (result == Result::kWaiting) return;
  if (result == Result::kUnavailable) return CancelSwitch(true);
  if (result == Result::kConfirm) {
    g_post([] {
      if (g_switch && !UnsafeToSwitch() && !ModalDialog::AnyOpen() && !online::DesktopEosInputCaptured())
        new ConfirmSwitch(g_drawer);
    });
    return;
  }
  const auto generation = Online().AcceptedInviteGeneration();
  Online().AddKnownRoom(next.ad);
  if (generation == Online().AcceptedInviteGeneration()) return CancelSwitch(true);
  DeliverAcceptedInvite(next.ad, next.source, true);
  g_switch.reset();
}

void RequestRoom(const char* op, const std::string& id, InputSource source) {
  if (g_switch || !g_joins.empty() || UnsafeToSwitch()) return;
  if (!Online().ReserveExternalSession(online::OnlineService::ExternalSession::kInvitation)) return;
  const int seq = g_client->Send(op, id);
  if (seq) g_joins.push_back({seq, source});
  else Say(Describe("error"));
}

void SendSimple(const char* op, const std::string& id, const std::string& name = {}) {
  const int seq = g_client->Send(op, id, name);
  if (seq) g_notices[seq] = op;
  else Say(Describe("error"));
}

class InvitePicker final : public SocialPanelDialog {
 public:
  explicit InvitePicker(rex::ui::ImGuiDrawer* drawer) : SocialPanelDialog(drawer, SocialPanel::kInvite) {}

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (BeginOnlinePanel("##invite_picker", Tr("Invite a friend"), io, &focused_, 31.0f, PanelPlacement::kLobbyActions,
                         "X", std::min(SocialPanelFont(io, 28.0f), 36.0f))) {
      const auto choices = online::InviteChoices(g_client->Snapshot());
      if (choices.empty()) ImGui::TextWrapped("%s", Tr("No friends yet. Add them from the Friends list (F6)."));
      for (const online::InviteChoice& choice : choices) {
        ImGui::PushID(choice.id.c_str());
        const std::string row = choice.name + "    " + choice.status;
        if (ImGui::Selectable(row.c_str(), false, choice.selectable ? 0 : ImGuiSelectableFlags_Disabled) && choice.selectable) {
          SendSimple("invite.send", choice.id);
          RequestClose();
        }
        ImGui::PopID();
      }
      Hint(Tr("A  Invite     B  Back"));
    }
    EndOnlinePanel();
  }

 private:
  bool focused_ = false;
};

std::string InviteText(const online::SocialInvite& invite) {
  return invite.name + Tr(invite.tournament ? " invited you to a tournament." : " invited you to an Online Match.");
}

class InvitePrompt final : public ModalDialog {
 public:
  InvitePrompt(rex::ui::ImGuiDrawer* drawer, online::SocialInvite invite) : ModalDialog(drawer), invite_(std::move(invite)) {}

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (UnsafeToSwitch() || !g_client->HasInvite(invite_.id)) {
      if (UnsafeToSwitch()) g_prompted.erase(invite_.id);
      RequestClose();
      return;
    }
    if (BeginOnlinePanel("##invite_prompt", Tr(invite_.tournament ? "Tournament invite" : "Online Match invite"),
                         io, &focused_, 32.0f, PanelPlacement::kPrompt)) {
      ImGui::TextWrapped("%s", InviteText(invite_).c_str());
      ImGui::Spacing();
      if (ImGui::Button(Tr("Accept"))) {
        RequestRoom("invite.accept", invite_.id, ActivationSource());
        RequestClose();
      }
      ImGui::SameLine();
      if (ImGui::Button(Tr("Decline"))) {
        SendSimple("invite.decline", invite_.id);
        RequestClose();
      }
      Hint(Tr("A  Choose     B  Later"));
    }
    EndOnlinePanel();
  }

 private:
  online::SocialInvite invite_;
  bool focused_ = false;
};

bool TournamentCommand(std::string_view command) {
  if (!Online().ReserveExternalSession(online::OnlineService::ExternalSession::kTournament)) return false;
  g_tournament_pending = true;
  const char* folder = EosTournamentMenuDirectory();
  if (!folder || !online::EosMenuMailbox(folder).Send("tournament-request", command, g_tournament_sent)) {
    g_tournament_pending = false;
    Say(Tr("Epic could not do that."));
    return false;
  }
  return true;
}

class TournamentDialog final : public ModalDialog {
 public:
  explicit TournamentDialog(rex::ui::ImGuiDrawer* drawer) : ModalDialog(drawer) { g_tournament_dialog = true; }
  ~TournamentDialog() override { g_tournament_dialog = false; }

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (g_deferred_tournament_join || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) RequestClose();
    const float panel_width = g_tournament.bracket ? 49.0f : 28.0f;
    if (BeginOnlinePanel("##tournament", Tr("Tournament"), io, &focused_, panel_width, PanelPlacement::kMenu)) {
      const auto& state = g_tournament;
      if (!Online().Capabilities().tournament) {
        ImGui::TextWrapped("%s", Tr("Tournament requires an Epic sign-in."));
      } else if (state.room.empty()) {
        ImGui::TextUnformatted(Tr("Single elimination · First to 2 wins"));
        if (!state.busy) {
          if (ImGui::Button(Tr("Create 4-player tournament"))) TournamentCommand("create 4");
          if (ImGui::Button(Tr("Create 8-player tournament"))) TournamentCommand("create 8");
        } else {
          Hint(Tr("Connecting to Epic…"));
        }
      } else {
        if (!state.bracket) Registration();
        else DrawBracket();
        if (ImGui::Button(Tr("Leave tournament"))) TournamentCommand("leave");
      }
      if (!state.notice.empty()) {
        const char* message = state.notice == "need_players" ? "The lobby must be full to start." :
                              state.notice == "withdraw_before_leave" ? "Withdraw before leaving an active tournament." :
                              state.notice == "update_retry" ? "Waiting to update the bracket." :
                              state.notice == "player_still_connected" ? "That player is still connected." :
                              state.notice == "lobby_closed" ? "Tournament lobby closed." : "Epic could not do that.";
        Hint(Tr(message));
      }
      if (ImGui::Button(Tr("Back"))) RequestClose();
    }
    EndOnlinePanel();
  }

 private:
  std::string Name(int seat) const {
    if (seat < 0 || seat >= int(g_tournament.names.size())) return "—";
    const auto& name = g_tournament.names[seat];
    return name.empty() ? std::string(Tr("Player")) + " " + std::to_string(seat + 1) : name;
  }

  void Registration() {
    ImGui::Text("%s %zu/%d", Tr("Players"), g_tournament.names.size(), g_tournament.capacity);
    for (int i = 0; i < int(g_tournament.names.size()); ++i) ImGui::BulletText("%s", Name(i).c_str());
    if (!g_tournament.coordinator) return;
    if (int(g_tournament.names.size()) == g_tournament.capacity && ImGui::Button(Tr("Start tournament")))
      TournamentCommand("start");
    InviteFriends();
  }

  void InviteFriends() {
    if (online::DesktopEosOverlayAvailable() && ImGui::Button(Tr("Epic Social Overlay")))
      online::ShowDesktopEosFriends();
    if (ImGui::TreeNode(Tr("Invite friends"))) {
      for (const auto& friend_info : g_client->Snapshot().friends) {
        if (friend_info.state == online::SocialState::kOffline) continue;
        ImGui::PushID(friend_info.id.c_str());
        ImGui::TextUnformatted(friend_info.name.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Invite"))) SendSimple("invite.send", friend_info.id);
        ImGui::PopID();
      }
      if (ImGui::GetTime() < g_status_until) Hint(g_status.c_str());
      ImGui::TreePop();
    }
  }

  void DrawBracketGrid(const tournament::Bracket& bracket) const {
    const int rounds = std::bit_width(unsigned(bracket.rules().seats)) - 1;
    const int first_round = bracket.rules().seats / 2;
    const auto origin = ImGui::GetCursorScreenPos();
    const float available = ImGui::GetContentRegionAvail().x;
    const float font = ImGui::GetFontSize();
    const float row_height = font * 1.35f;
    const float pair_height = 2.0f * row_height;
    const float pitch = pair_height + font * 0.45f;
    const float gap = rounds > 1 ? std::min(font * 1.42f, available * 0.05f) : 0.0f;
    const float column = (available - gap * float(rounds - 1)) / float(rounds);
    const float list_y = origin.y + font * 1.35f;
    const int local_series = bracket.NextFor(g_tournament.local_seat);
    const auto line = ImGui::GetColorU32(kPanelLine);
    const int seats = bracket.rules().seats;
    auto* draw = ImGui::GetWindowDrawList();

    int first_match = 0;
    for (int round = 0; round < rounds; ++round) {
      const int branches = first_round >> round;
      const float x = origin.x + float(round) * (column + gap);
      const float stride = float(1 << round) * pitch;
      const char* round_label = Tr(branches == 1 ? "Final" : branches == 2 ? "Semifinals" :
                                  branches == 4 ? "Quarterfinals" : "Tournament");
      draw->PushClipRect({x, origin.y}, {x + column, list_y}, true);
      draw->AddText({x, origin.y}, ImGui::GetColorU32(kPanelMuted), round_label);
      draw->PopClipRect();

      for (int row = 0; row < branches; ++row) {
        const int index = first_match + row;
        const auto& series = bracket.matches()[index];
        const float cy = list_y + (float(row) + 0.5f) * stride;
        const float y = cy - pair_height * 0.5f;
        const auto edge = index == local_series ? ImGui::GetColorU32(kPanelFocus) : line;
        draw->AddRectFilled({x, y}, {x + column, y + pair_height}, ImGui::GetColorU32(kPanelFill));
        draw->AddRect({x, y}, {x + column, y + pair_height}, edge);
        draw->AddLine({x, cy}, {x + column, cy}, line);
        if (branches > 1) {
          const float middle_x = x + column + gap * 0.5f;
          const float target_y = cy + (row % 2 ? -0.5f : 0.5f) * stride;
          draw->AddLine({x + column, cy}, {middle_x, cy}, line);
          draw->AddLine({middle_x, cy}, {middle_x, target_y}, line);
          if (row % 2 == 0) draw->AddLine({middle_x, target_y}, {x + column + gap, target_y}, line);
        }
        for (int side = 0; side < 2; ++side) {
          const int seat = series.seats[side];
          const std::string name = Name(seat);
          const auto color = ImGui::GetColorU32(seat >= 0 && seat == series.winner ? kPanelAccent : kPanelText);
          const float label_y = y + float(side) * row_height + (row_height - font) * 0.5f;
          const auto score = seat >= 0 && seat < seats ? std::to_string(series.score[side]) : std::string{};
          const float score_x = x + column - font * 0.5f - ImGui::CalcTextSize(score.c_str()).x;
          draw->PushClipRect({x + font * 0.48f, label_y}, {std::max(x + font * 0.48f, score_x - font * 0.4f),
                             label_y + row_height}, true);
          draw->AddText({x + font * 0.48f, label_y}, color, name.c_str());
          draw->PopClipRect();
          draw->AddText({score_x, label_y}, color, score.c_str());
        }
      }
      first_match += branches;
    }
    ImGui::Dummy({available, font * 1.35f + float(first_round) * pitch});
  }

  void DrawBracket() {
    using tournament::Phase;
    const auto& bracket = *g_tournament.bracket;
    DrawBracketGrid(bracket);
    for (int i = 0; i < int(bracket.matches().size()); ++i) {
      const auto& m = bracket.matches()[i];
      ImGui::PushID(i);
      if (m.phase == Phase::kDisputed || m.phase == Phase::kInterrupted) {
        ImGui::TextWrapped("%s / %s", Name(m.seats[0]).c_str(), Name(m.seats[1]).c_str());
        Hint(Tr(m.phase == Phase::kDisputed ? "Conflicting results" : "Confrontation interrupted"));
        if (g_tournament.coordinator) {
          if (ImGui::SmallButton(Tr("Retry"))) TournamentCommand("retry " + std::to_string(i));
          for (int seat : m.seats) {
            ImGui::SameLine();
            ImGui::PushID(seat);
            if (ImGui::SmallButton((std::string(Tr("Forfeit")) + " " + Name(seat) + "##forfeit").c_str()))
              TournamentCommand("forfeit " + std::to_string(seat));
            ImGui::PopID();
          }
        }
      }
      ImGui::PopID();
    }
    if (bracket.champion() >= 0) {
      ImGui::Text("%s %s", Tr("Champion"), Name(bracket.champion()).c_str());
      return;
    }
    if (g_tournament.coordinator && std::any_of(bracket.matches().begin(), bracket.matches().end(),
        [](const tournament::Series& match) { return match.phase == Phase::kInterrupted; })) InviteFriends();
    const int series = bracket.NextFor(g_tournament.local_seat);
    if (series < 0) return;
    if (bracket.matches()[series].phase == Phase::kReady && !g_tournament.busy) {
      if (ImGui::Button(Tr("Ready for confrontation"))) TournamentCommand("ready");
      if (g_tournament.can_host) {
        if (g_tournament_menu.load() && ImGui::Button(Tr("Play confrontation"))) {
          g_tournament_action.store(tournament::kOpenFightSettings);
          RequestClose();
        } else if (!g_tournament_menu.load()) {
          Hint(Tr("Open Multiplayer > Tournament to start your confrontation."));
        }
      }
    }
    if (ImGui::Button(Tr("Withdraw"))) TournamentCommand("withdraw");
  }

  bool focused_ = false;
};

void PumpTournamentUi() {
  const char* folder = EosTournamentMenuDirectory();
  if (!folder) return;
  std::string wire;
  const online::EosMenuMailbox mailbox(folder);
  for (int n = 0; n < 8 && mailbox.Take("tournament-event", wire, g_tournament_received); ++n) {
    const auto view = tournament::DecodeView(wire);
    if (!view) continue;
    if (!g_tournament_dialog && !view->room.empty() &&
        (view->room != g_tournament.room || (g_tournament.busy && !view->busy)))
      g_show_tournament.store(true);
    g_tournament = *view;
    g_tournament_pending = false;
  }
  if (g_tournament.return_to_bracket) {
    if (const auto peer = Online().Peer(); peer && peer->tournament && !g_match_playing.load()) {
      int no_action = 0;
      g_tournament_action.compare_exchange_strong(no_action, tournament::kReturnToBracket);
    }
  } else {
    int returning = tournament::kReturnToBracket;
    g_tournament_action.compare_exchange_strong(returning, 0);
  }
  if (ModalDialog::AnyOpen() || g_match_playing.load() || online::DesktopEosInputCaptured()) return;
  if (g_show_tournament.exchange(false)) g_post([] {
    if (!ModalDialog::AnyOpen() && !g_match_playing.load()) new TournamentDialog(g_drawer);
    else g_show_tournament.store(true);
  });
}

class FriendsList final : public SocialPanelDialog {
 public:
  explicit FriendsList(rex::ui::ImGuiDrawer* drawer, SocialPanel panel)
      : SocialPanelDialog(drawer, panel), in_lobby_(g_lobby_visible.load()) {}

 protected:
  void DrawContent(ImGuiIO& io) override {
    const float size = in_lobby_ ? std::min(SocialPanelFont(io, 28.0f), 36.0f)
                                 : std::min(SocialPanelFont(io, 25.0f), 34.0f);
    if (BeginOnlinePanel("##friends", Tr("Friends"), io, &focused_, in_lobby_ ? 31.0f : 28.0f,
                         in_lobby_ ? PanelPlacement::kLobbyActions : PanelPlacement::kFriends, "F6", size)) {
      const online::SocialSnapshot s = g_client->Snapshot();
      if (!g_client->Active()) {
        ImGui::TextWrapped("%s", Tr("Friends are available with Online play on and an Epic account that shares its friends list."));
      } else {
        ImGui::TextDisabled("%s", s.self_name.c_str());
        if (online::DesktopEosOverlayAvailable() && ImGui::SmallButton(Tr("Epic Social Overlay")) &&
            online::ShowDesktopEosFriends()) RequestClose();
        for (const auto& invite : s.invites) {
          ImGui::PushID(invite.id.c_str());
          ImGui::TextWrapped("%s", InviteText(invite).c_str());
          if (ImGui::SmallButton(Tr("Accept"))) {
            RequestRoom("invite.accept", invite.id, ActivationSource());
            RequestClose();
          }
          ImGui::SameLine();
          if (ImGui::SmallButton(Tr("Decline"))) SendSimple("invite.decline", invite.id);
          ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::SmallButton(Tr("Refresh"))) SendSimple("refresh", {});
        if (s.friends.empty()) ImGui::TextWrapped("%s", Tr("No friends yet."));
        for (const online::SocialFriend& f : s.friends) {
          ImGui::PushID(f.id.c_str());
          ImGui::BeginGroup();
          ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x * 0.57f);
          ImGui::TextWrapped("%s", f.name.c_str());
          ImGui::TextDisabled("%s", online::FriendStatusLine(f).c_str());
          ImGui::PopTextWrapPos();
          ImGui::EndGroup();
          if (f.joinable) {
            ImGui::SameLine();
            if (ImGui::SmallButton(Tr("Join"))) {
              RequestRoom("join.friend", f.id, ActivationSource());
              RequestClose();
            }
          }
          if (f.state != online::SocialState::kOffline && (in_lobby_ || !f.joinable)) {
            ImGui::SameLine();
            if (ImGui::SmallButton(Tr("Invite"))) SendSimple("invite.send", f.id);
          }
          ImGui::PopID();
        }
        ImGui::Separator();
        if (!in_lobby_) {
          const bool search = ImGui::InputTextWithHint("##epic_name", Tr("Exact Epic display name"), name_, sizeof(name_),
                                                       ImGuiInputTextFlags_EnterReturnsTrue);
          if ((ImGui::SmallButton(Tr("Search")) || search) && name_[0]) SendSimple("player.lookup", {}, name_);
          ImGui::SameLine();
          if (ImGui::SmallButton(Tr("Epic friendship help"))) trg::OpenUrl(online::kEpicFriendshipHelpUrl);
          ImGui::TextWrapped("%s", Tr("Manage friendships and pending requests in the Epic Games Mobile App or the Epic Games Launcher on Windows."));
        }
      }
      if (!g_status.empty() && ImGui::GetTime() < g_status_until) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", g_status.c_str());
      }
      Hint(Tr("B  Close"));
    }
    EndOnlinePanel();
  }

 private:
  char name_[65]{};
  const bool in_lobby_;
  bool focused_ = false;
};

class LobbyChat final : public ModalDialog {
 public:
  explicit LobbyChat(rex::ui::ImGuiDrawer* drawer) : ModalDialog(drawer) {}

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (!CanOpenChat()) {
      RequestClose();
      return;
    }

    if (BeginOnlinePanel("##lobby_chat", Tr("Lobby chat"), io, &focused_, 43.0f, PanelPlacement::kLobby, "F7")) {
      if (g_casual_room && g_casual_room->InRoom()) {
        g_casual_room->DrawChat();
        Hint(Tr("B  Close"));
        EndOnlinePanel();
        return;
      }
      auto& chat = g_client->Chat();
      chat.MarkRead();
      if (chat.Room().empty()) {
        ImGui::TextUnformatted(Tr("Waiting for an opponent."));
      } else {
        const auto peer = Online().Peer();
        const std::string peer_name = peer && !peer->peer_name.empty() ? peer->peer_name : Tr("Opponent");
        const std::string self = g_client->Snapshot().self_name;
        bool muted = chat.Muted();
        if (ImGui::Checkbox(Tr("Mute opponent"), &muted)) chat.SetMuted(muted);
        const float history_height = std::min(io.DisplaySize.y * 0.23f, ImGui::GetTextLineHeightWithSpacing() * 7.0f);
        if (ImGui::BeginChild("##chat_lines", ImVec2(0.0f, history_height))) {
          const bool at_bottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;
          for (const auto& line : chat.Lines()) {
            ImGui::TextColored(kPanelFocus, "%s", (line.local ? self : peer_name).c_str());
            if (ImGui::GetItemRectSize().x < ImGui::GetWindowWidth() * 0.35f) ImGui::SameLine();
            ImGui::TextWrapped("%s", line.text.c_str());
          }
          if (at_bottom) ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();
        const float send_width = ImGui::CalcTextSize(Tr("Send")).x + ImGui::GetStyle().FramePadding.x * 2.0f;
        const float field = ImGui::GetContentRegionAvail().x - send_width - ImGui::GetStyle().ItemSpacing.x;
        ImGui::SetNextItemWidth(std::max(ImGui::GetFontSize() * 4.0f, field));
        const bool enter = ImGui::InputText("##chat_text", draft_, sizeof(draft_), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if ((ImGui::Button(Tr("Send")) || enter) && g_client->SendChat(draft_)) draft_[0] = '\0';
        const auto& status = g_client->ChatStatus();
        if (status == "slow_down") Hint(Tr("Wait a moment before sending another message."));
        else if (status == "invalid") Hint(Tr("Enter a single line of text."));
        else if (!status.empty()) Hint(Tr("Message could not be sent."));
      }
      Hint(Tr("B  Close"));
    }
    EndOnlinePanel();
  }

 private:
  bool focused_ = false;
  char draft_[online::kLobbyChatTextBytes + 1] = {};
};

class LobbyVoice final : public SocialPanelDialog {
 public:
  explicit LobbyVoice(rex::ui::ImGuiDrawer* drawer) : SocialPanelDialog(drawer, SocialPanel::kVoice) {}

 protected:
  void DrawContent(ImGuiIO& io) override {
    if (!InLobby()) {
      RequestClose();
      return;
    }

    if (BeginOnlinePanel("##lobby_voice", Tr("Lobby voice"), io, &focused_, 31.0f, PanelPlacement::kLobbyActions, "F9 / Y",
                         std::min(SocialPanelFont(io, 28.0f), 36.0f))) {
      if (g_casual_room && g_casual_room->InRoom()) {
        g_casual_room->DrawVoice();
        Hint(Tr("B  Close"));
        EndOnlinePanel();
        return;
      }
      const auto& voice = g_client->Voice();
      if (voice.status.empty() || voice.status == "unavailable") {
        Hint(Tr("Voice is unavailable in this lobby."));
      } else {
        auto settings = g_client->VoicePreferences();
        bool changed = ImGui::Checkbox(Tr("Enable voice"), &settings.enabled);
        if (settings.enabled) {
          if (voice.status == "joining") Hint(Tr("Connecting to voice..."));
          if (voice.status == "failed") Hint(Tr("Voice connection failed. Turn voice off and on to retry."));
          if (voice.status == "ready") Hint(Tr("Hold F8 to talk."));
          const auto peer = Online().Peer();
          const std::string name = peer && !peer->peer_name.empty() ? peer->peer_name : Tr("Opponent");
          const std::string mute = std::string(Tr("Mute")) + ' ' + name + "##mute_voice";
          changed |= ImGui::Checkbox(mute.c_str(), &settings.muted);
          changed |= ImGui::SliderInt(Tr("Voice volume"), &settings.volume, 0, 100);
          changed |= online::PickLobbyVoiceDevice(Tr("Microphone"), voice.inputs, settings.input);
          changed |= online::PickLobbyVoiceDevice(Tr("Audio output"), voice.outputs, settings.output);
        }
        if (changed) {
          if (!settings.enabled) g_ptt_held = false;
          g_client->SetVoicePreferences(settings);
        }
      }
      Hint(Tr("B  Close"));
    }
    EndOnlinePanel();
  }

 private:
  bool focused_ = false;
};

void OpenRequestedSocialPanel() {
  if (ModalDialog::AnyOpen() || g_requested_panel == SocialPanel::kNone || !g_key_window ||
      online::DesktopEosInputCaptured()) return;
  g_post([] {
    if (ModalDialog::AnyOpen() || !g_key_window || online::DesktopEosInputCaptured()) return;
    switch (std::exchange(g_requested_panel, SocialPanel::kNone)) {
      case SocialPanel::kVoice:
        if (InLobby()) new LobbyVoice(g_drawer);
        break;
      case SocialPanel::kFriends:
        new FriendsList(g_drawer, SocialPanel::kFriends);
        break;
      case SocialPanel::kInvite:
        if (!InLobby()) break;
#if defined(_WIN32)
        if (!online::ShowDesktopEosFriends()) new InvitePicker(g_drawer);
#else
        new FriendsList(g_drawer, SocialPanel::kInvite);
#endif
        break;
      case SocialPanel::kNone: break;
    }
  });
}

#if defined(_WIN32)
void PostOverlayKey(WPARAM key) {
  if (!g_key_window || !online::DesktopEosFriendsCaptured()) return;
  const auto window = static_cast<HWND>(g_key_window->GetNativeWindowHandle());
  if (!window || window != GetForegroundWindow()) return;
  // The PC overlay consumes keyboard messages from the game window during exclusive input.
  const UINT scan = MapVirtualKeyW(UINT(key), MAPVK_VK_TO_VSC_EX);
  const LPARAM down = 1 | ((scan & 0xff) << 16) | (scan & 0xff00 ? 1u << 24 : 0);
  PostMessageW(window, WM_KEYDOWN, key, down);
  PostMessageW(window, WM_KEYUP, key, down | 0xc0000000u);
}
#endif

// UI-thread observations complement the service's own session/queue state.
// Publish on every return, including modal and overlay early exits.
struct PublishSocialSession {
  ~PublishSocialSession() {
    using Source = online::OnlineService::ExternalSession;
    Online().ObserveExternalSession(Source::kSocialRoom,
        (g_casual_room && g_casual_room->InRoom()) || !g_client->Voice().lobby.empty() ||
        g_lobby_visible.load() || g_match_playing.load() || g_spectating.load());
    Online().ObserveExternalSession(Source::kInvitation,
        !g_joins.empty() || g_switch.has_value() || g_deferred_tournament_join.has_value());
    Online().ObserveExternalSession(Source::kTournament,
        g_tournament_menu.load() || g_tournament_pending || !g_tournament.room.empty() || g_tournament.busy);
  }
};

// Polls the bridge, answers the requests that open rooms and opens the prompt once per invitation.
class SocialWatcher final : public rex::ui::ImGuiDialog {
 public:
  explicit SocialWatcher(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnDraw(ImGuiIO&) override {
    const PublishSocialSession publish;
#if defined(_WIN32)
    const bool overlay_captured = online::DesktopEosInputCaptured();
    if (overlay_captured) PumpOverlayGamepad();
    else overlay_buttons_.reset();
#else
    constexpr bool overlay_captured = false;
#endif
    if (!overlay_captured && g_key_window && g_key_window->HasFocus()
#if !defined(_WIN32)
        && InLobby()
#endif
    ) {
      const auto buttons = shortcuts_.ReadSocialButtons();
#if defined(_WIN32)
      if (ModalDialog::AnyOpen()) {
        menu_pad_ready_ = false;
        g_menu_pad_buttons.store(0);
      } else {
        if (!buttons.lobby_buttons) menu_pad_ready_ = true;
        g_menu_pad_buttons.store(menu_pad_ready_ ? buttons.lobby_buttons : 0);
      }
#endif
      if (InLobby()) {
        if (buttons.voice && !held_.voice) RequestSocialPanel(SocialPanel::kVoice);
        // A controller can open the invite panel even when the native menu has no active invite item.
        if (buttons.invite && !held_.invite) RequestSocialPanel(SocialPanel::kInvite);
      }
      if (buttons.back && !held_.back) RequestSocialPanel(SocialPanel::kFriends);
      held_ = buttons;
    } else {
#if defined(_WIN32)
      menu_pad_ready_ = false;
      g_menu_pad_buttons.store(0);
#endif
      held_ = {true, true, true};
    }
    OpenRequestedSocialPanel();
    const bool can_transmit = !overlay_captured && g_key_window && g_key_window->HasFocus();
    if (!can_transmit || !g_casual_room || !g_casual_room->VoiceReady()) g_casual_ptt_held = false;
    if (g_casual_room) g_casual_room->TickVoice(g_casual_ptt_held, can_transmit);
    if (!UnsafeToSwitch() && !ModalDialog::AnyOpen() && ImGui::GetTime() < g_invite_error_until)
      DrawOnlineNotice(Tr("Invitation expired or lobby unavailable."), false);
    else if (CanOpenChat() && !ModalDialog::AnyOpen() && g_client->Chat().Unread())
      DrawOnlineNotice(Tr("New lobby message - F7"), false);
    const auto& voice = g_client->Voice();
    // Chat remains available to the room through fights and spectator playback.
    // The shortcut belongs to the visible lobby only.
    if (voice.status == "off" && g_client->Active() && InLobby() && !ModalDialog::AnyOpen())
      DrawOnlineNotice(std::string(Tr("Voice settings - F9")) + " / Y", false, 1,
                       SocialPanelFont(ImGui::GetIO(), 25.0f));
    if (g_client->VoicePreferences().enabled && voice.status == "ready") {
      if (voice.speaking) {
        const auto peer = Online().Peer();
        const auto name = peer && !peer->peer_name.empty() ? peer->peer_name : Tr("Opponent");
        const std::string status = name + " " + Tr("is speaking");
        DrawOnlineNotice(status, g_match_playing.load(), 2);
      }
      if (voice.talking) DrawOnlineNotice(Tr("Microphone on"), g_match_playing.load(), voice.speaking ? 3 : 2);
    }
    const double now = ImGui::GetTime();
    if (now < next_) return;
    next_ = now + kPollSeconds;
    const std::string previous_lobby = voice.lobby;
    if (g_casual_room) g_casual_room->Poll();
    g_client->Poll();
    if (online::DesktopEosInputCaptured() || !g_key_window || !g_key_window->HasFocus() || voice.lobby != previous_lobby ||
        !g_client->VoicePreferences().enabled || voice.status != "ready") {
      g_ptt_held = false;
    }
    if (g_ptt_held || talk_sent_) g_client->VoiceTalk(g_ptt_held);
    talk_sent_ = g_ptt_held;
    for (auto it = g_notices.begin(); it != g_notices.end();) {
      if (const auto reply = g_client->TakeReply(it->first)) {
        Say(Describe(reply->code));
        it = g_notices.erase(it);
      } else {
        ++it;
      }
    }
    for (auto it = g_joins.begin(); it != g_joins.end();) {
      const auto reply = g_client->TakeReply(it->seq);
      if (!reply) {
        ++it;
        continue;
      }
      if (reply->ad) {
        g_switch = RoomSwitch{*reply->ad, it->source, false, now + 600};
      } else {
        if (reply->code != "ok") g_invite_error_until = now + 5;
        Say(Describe(reply->code));
      }
      it = g_joins.erase(it);
    }
    PumpTournamentUi();
    if (g_tournament_dialog && !g_deferred_tournament_join) g_deferred_tournament_join = g_client->TakeOverlayJoin();
    if (g_client->OverlayExpired()) {
      g_deferred_tournament_join.reset();
      if (g_switch && g_switch->overlay) g_switch.reset();
      g_invite_error_until = now + 5;
    }
    if (g_switch && now >= g_switch->expires) CancelSwitch(true);
    if (UnsafeToSwitch() || ModalDialog::AnyOpen() || online::DesktopEosInputCaptured() || !g_joins.empty()) return;
    if (!g_switch) {
      auto offered = std::exchange(g_deferred_tournament_join, {});
      if (!offered) offered = g_client->TakeOverlayJoin();
      if (offered) g_switch = RoomSwitch{*offered, InputSource::kMouse, true, now + 600};
    }
    if (g_switch) return PumpRoomSwitch();
    std::erase_if(g_prompted, [](const auto& id) { return !g_client->HasInvite(id); });
    for (const online::SocialInvite& invite : g_client->Snapshot().invites) {
      if (g_prompted.count(invite.id)) continue;
      g_post([invite]() {
        if (UnsafeToSwitch() || ModalDialog::AnyOpen() || online::DesktopEosInputCaptured() ||
            !g_client->HasInvite(invite.id) || !g_prompted.insert(invite.id).second) return;
        new InvitePrompt(g_drawer, invite);
      });
      return;
    }
  }

 private:
#if defined(_WIN32)
  void PumpOverlayGamepad() {
    if (!online::DesktopEosFriendsCaptured() || !g_key_window || !g_key_window->HasFocus()) {
      overlay_buttons_.reset();
      return;
    }
    const auto buttons = shortcuts_.ReadOverlayButtons();
    if (!overlay_buttons_) {
      overlay_buttons_ = buttons;
      overlay_cancel_armed_ = !buttons.cancel;
      overlay_repeat_at_ = ImGui::GetTime() + 0.4;
      return;
    }
    const auto previous = *std::exchange(overlay_buttons_, buttons);
    if (!buttons.cancel && previous.cancel && overlay_cancel_armed_) {
      online::HideDesktopEosFriends();
      return;
    }
    if (!buttons.cancel) overlay_cancel_armed_ = true;
    if (buttons.cancel) return;
    if (buttons.confirm && !previous.confirm) {
      PostOverlayKey(VK_RETURN);
      return;
    }
    using Direction = ImGuiGamepad::OverlayDirection;
    if (buttons.direction == Direction::kNone) return;
    const double now = ImGui::GetTime();
    const bool moved = buttons.direction != previous.direction;
    if (moved || now >= overlay_repeat_at_) {
      switch (buttons.direction) {
        case Direction::kUp: PostOverlayKey(VK_UP); break;
        case Direction::kDown: PostOverlayKey(VK_DOWN); break;
        case Direction::kLeft: PostOverlayKey(VK_LEFT); break;
        case Direction::kRight: PostOverlayKey(VK_RIGHT); break;
        case Direction::kNone: break;
      }
      overlay_repeat_at_ = now + (moved ? 0.4 : 0.12);
    }
  }

  std::optional<ImGuiGamepad::OverlayButtons> overlay_buttons_;
  bool menu_pad_ready_ = false;
  bool overlay_cancel_armed_ = false;
  double overlay_repeat_at_ = 0;
#endif
  ImGuiGamepad shortcuts_;
  ImGuiGamepad::SocialButtons held_{true, true, true};
  double next_ = 0;
  bool talk_sent_ = false;
};

class FriendsKey final : public rex::ui::WindowInputListener {
 public:
  explicit FriendsKey(rex::ui::Window* window) : window_(window) {}

  void OnKeyDown(rex::ui::KeyEvent& e) override {
    if (online::DesktopEosInputCaptured() || e.target() != window_ || !window_->HasFocus()) return;
    if (e.virtual_key() == rex::ui::VirtualKey::kBack && g_social_panel && !g_drawer->GetIO().WantTextInput) {
      e.set_handled(true);
      if (IsFreshKeyPress(e.prev_state())) {
        g_requested_panel = SocialPanel::kNone;
        g_social_panel->RequestClose();
      }
      return;
    }
    if (e.virtual_key() == rex::ui::VirtualKey::kF8 && g_casual_room && g_casual_room->InRoom()) {
      if (IsFreshKeyPress(e.prev_state()) && g_casual_room->VoiceReady()) g_casual_ptt_held = true;
      e.set_handled(true);
      return;
    }
    if (e.virtual_key() == rex::ui::VirtualKey::kF8 && g_client->VoicePreferences().enabled) {
      if (IsFreshKeyPress(e.prev_state()) && g_client->Voice().status == "ready") g_ptt_held = true;
      e.set_handled(true);
      return;
    }
    if (!IsFreshKeyPress(e.prev_state())) return;
    if (e.virtual_key() == rex::ui::VirtualKey::kF9 && InLobby()) {
      e.set_handled(true);
      RequestSocialPanel(SocialPanel::kVoice);
      return;
    }
    if (e.virtual_key() == rex::ui::VirtualKey::kF7 && CanOpenChat()) {
      e.set_handled(true);
      g_post([] {
        if (!ModalDialog::AnyOpen() && CanOpenChat()) new LobbyChat(g_drawer);
      });
      return;
    }
    if (e.virtual_key() != rex::ui::VirtualKey::kF6) return;
    e.set_handled(true);
    RequestSocialPanel(SocialPanel::kFriends);
  }

  void OnKeyUp(rex::ui::KeyEvent& e) override {
    if (e.target() != window_ || e.virtual_key() != rex::ui::VirtualKey::kF8) return;
    g_ptt_held = false;
    g_casual_ptt_held = false;
    if (g_casual_room && g_casual_room->InRoom()) {
      e.set_handled(true);
      return;
    }
    if (g_client->VoicePreferences().enabled) {
      g_client->VoiceTalk(false);
      e.set_handled(true);
    }
  }

 private:
  rex::ui::Window* window_;
};

}  // namespace

void SetSocialLobbyVisible(bool visible) { g_lobby_visible.store(visible); }

#if defined(_WIN32)
bool SocialLobbyIsVisible() { return InLobby(); }

uint16_t SocialMenuPadButtons() {
  if (online::DesktopEosInputCaptured()) return 0;
  return g_menu_pad_buttons.load();
}
#endif

void SetTournamentMenuActive(bool active) {
  g_tournament_menu.store(active);
  if (active) g_show_tournament.store(true);
  else {
    int open = tournament::kOpenFightSettings;
    if (!g_tournament_action.compare_exchange_strong(open, 0)) {
      int create = tournament::kCreateFight;
      g_tournament_action.compare_exchange_strong(create, 0);
    }
  }
}

bool TakeTournamentMenuAction(int action) {
  const int next = action == tournament::kOpenFightSettings ? tournament::kCreateFight : 0;
  return g_tournament_action.compare_exchange_strong(action, next);
}

void SetSocialSpectating(bool playing) { g_spectating.store(playing); }

void SetSocialMatchPlaying(bool playing) {
  if (playing) g_lobby_visible.store(false);
  g_match_playing.store(playing);
}

void CreateSocialUi(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window, std::function<void(std::function<void()>)> post) {
  const auto control = online::SocialClient::ControlFolder();
  if (control.empty()) return;  // no bridge: no social layer
  g_drawer = drawer;
  g_post = std::move(post);
  g_client = std::make_unique<online::SocialClient>(control);
  g_casual_room = std::make_unique<online::CasualRoomUi>(control);
  new SocialWatcher(drawer);  // retained by the drawer for the session
  SetInvitePickerOpener([] {
    g_post([] { RequestSocialPanel(SocialPanel::kInvite); });
  });
  if (window) {
    g_key = std::make_unique<FriendsKey>(window);
    g_key_window = window;
    window->AddInputListener(g_key.get(), kInputZOrder);
  }
}

void DetachSocialUi() {
  if (!g_key) return;
  if (g_ptt_held) g_client->VoiceTalk(false);
  g_ptt_held = false;
  g_requested_panel = SocialPanel::kNone;
  SetInvitePickerOpener({});
  g_key_window->RemoveInputListener(g_key.get());
  g_key.reset();
  g_key_window = nullptr;
}

}  // namespace ssf2t
