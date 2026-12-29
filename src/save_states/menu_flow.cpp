#include "save_states/menu_flow.h"

namespace ssf2t::save_states {
namespace {
constexpr auto missing = std::string::npos;
bool Duplicate(std::string& xml, std::string_view state, std::string_view signal, MenuQuery query,
               bool choose_local_controller = false) {
  const auto marker = "<State name=\"" + std::string(state) + "\">";
  const auto begin = xml.find(marker);
  if (begin == missing || xml.find(marker, begin + marker.size()) != missing) return false;
  const auto end = xml.find("</State>", begin);
  const auto at = xml.find(signal, begin);
  if (end == missing || at == missing || at >= end || xml.find(signal, at + signal.size()) < end) return false;
  const auto transition = xml.rfind("<Transition ", at);
  const auto close = xml.find("</Transition>", at);
  if (transition == missing || transition < begin || close == missing || close >= end) return false;
  const auto signal_begin = xml.find("<signal>", transition), signal_end = xml.find("</signal>", transition);
  if (signal_begin == missing || signal_end == missing || signal_begin >= at || signal_end <= at) return false;
  std::string copy = xml.substr(transition, close + std::string_view("</Transition>").size() - transition);
  copy.replace(at - transition, signal.size(), "GetIsReady(" + std::to_string(uint32_t(query)) + ");");
  if (choose_local_controller) {
    const auto guard = copy.find("<guard>");
    if (guard == missing || copy.find("<guard>", guard + 1) != missing) return false;
    // Loading from keyboard/touch need not generate a native menu A press.
    // Preserve an existing owner; otherwise select the default local pad before
    // running the unchanged full-version/sign-in guard.
    copy.insert(guard + std::string_view("<guard>").size(),
        "if (GetActiveControllerIndex() eq -1) { SetControllerMask(1); } ");
  }
  xml.insert(xml.find("<Transition ", begin), copy + "\n");
  return true;
}
}

std::optional<std::string> PatchSaveStateMenuFlow(std::string_view xml) {
  if (xml.size() > 1024 * 1024 || xml.find("<!-- Enhanced save-state navigation -->") != missing) return {};
  const bool main = xml.substr(0, 256).find("<FSM name=\"gameflow_fsm\">") != missing;
  const bool single = xml.substr(0, 256).find("<FSM name=\"single_player_game_fsm\">") != missing;
  if (!main && !single) return {};
  std::string out(xml);
  if (main) {
    if (!Duplicate(out, "gameflow_fsm_Main_Menu_control_i000", "accept_SinglePlayerGame", MenuQuery::kEnterArcade, true)) return {};
  } else {
    if (!Duplicate(out, "single_player_game_fsm_SinglePlayerGame_control_i000", "accept_ArcadeModeSelect", MenuQuery::kEnterArcade) ||
        !Duplicate(out, "single_player_game_fsm_ArcadeModeSelect_control_i000", "accept_arcademode1", MenuQuery::kRemix) ||
        !Duplicate(out, "single_player_game_fsm_ArcadeModeSelect_control_i000", "accept_arcademode2", MenuQuery::kClassic) ||
        !Duplicate(out, "single_player_game_fsm_DifficultySelect_control_i000", "accept_easy", MenuQuery::kEasy) ||
        !Duplicate(out, "single_player_game_fsm_DifficultySelect_control_i000", "accept_medium", MenuQuery::kNormal) ||
        !Duplicate(out, "single_player_game_fsm_DifficultySelect_control_i000", "accept_hard", MenuQuery::kHard) ||
        !Duplicate(out, "single_player_game_fsm_DifficultySelect_control_i000", "accept_expert", MenuQuery::kExpert)) return {};
    const auto anchor = out.find("<GlobalTransition dst=\"single_player_game_fsm_exit_i001\">");
    if (anchor == missing || out.find("single_player_game_fsm_exit_i001\"", anchor + 1) == missing) return {};
    // The native exit unwinds the current game through its existing global
    // transition. The coordinator retains the reservation until the main menu.
    out.insert(anchor,
        "<GlobalTransition dst=\"single_player_game_fsm_exit_i001\"><signal>GetIsReady(87);</signal>"
        "<action>ExitToMainMenu(true); UIEvent_SendToAllScreens(exit_ingame); "
        "SetHelperBarVisible(1);</action></GlobalTransition>\n");
  }
  const auto close = out.rfind("</FSM>");
  if (close == missing) return {};
  out.insert(close, "<!-- Enhanced save-state navigation -->\n");
  return out;
}
}  // namespace ssf2t::save_states
