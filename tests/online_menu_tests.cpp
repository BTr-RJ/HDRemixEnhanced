// Online Match menu tests: the UIScreenSet edits (Multiplayer with Local Match, Ranked Match and Player Match, Create
// Player Match with native private slots and capacity, one Ranked ladder in Leaderboard Select), the help-line table, the
// ranked zone of the multiplayer flow, the stats results the Leaderboard screen reads, and the hook wiring for both images.
// Pure logic and source reads, no window or game files.
// Run: ssf2t_online_menu_tests

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>
#include <vector>

#include "guest_memory.h"
#include "online_menu.h"
#include "player_match.h"
#include "player_match_guest.h"

using namespace ssf2t;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                 \
  do {                                                              \
    ++g_checks;                                                     \
    if (!(cond)) {                                                  \
      ++g_failures;                                                 \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
    }                                                               \
  } while (0)

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string ReadSource(const char* name) { return ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "src" / name); }

bool Has(const std::string& text, const std::string& needle) { return text.find(needle) != std::string::npos; }

size_t Count(const std::string& text, const std::string& needle) {
  size_t n = 0;
  for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) ++n;
  return n;
}

std::string Tabs(int n) { return std::string(n, '\t'); }

std::string Row(const std::string& name) {
  return Tabs(3) + "<row>\n" + Tabs(4) + "<name>" + name + "</name>\n" + Tabs(3) + "</row>\n";
}

std::string Text(const std::string& name, const std::string& pos, const std::string& event, const std::string& text_id,
                 bool hidden = false) {
  std::string s = Tabs(5) + "<UIText>\n" + Tabs(6) + "<name>" + name + "</name>\n" + Tabs(6) +
                  "<descName>default_text</descName>\n";
  if (hidden) s += Tabs(6) + "<visible>false</visible>\n";
  s += Tabs(6) + "<pos>" + pos + "</pos>\n" + Tabs(6) + "<animEvent>\n" + Tabs(7) +
       "<anim>turn_transparent_quick</anim>\n" + Tabs(7) + "<event>activate" + event + "</event>\n" + Tabs(6) +
       "</animEvent>\n" + Tabs(6) + "<textID>" + text_id + "</textID>\n" + Tabs(5) + "</UIText>\n";
  return s;
}

std::string Highlight(const std::string& anim, const std::string& event) {
  return Tabs(5) + "<animEvent>\n" + Tabs(6) + "<anim>" + anim + "</anim>\n" + Tabs(6) + "<event>activate" + event +
         "</event>\n" + Tabs(5) + "</animEvent>\n";
}

std::string Script(const std::string& script, const std::string& event) {
  return Tabs(5) + "<scriptEvent>\n" + Tabs(6) + "<script>" + script + "</script>\n" + Tabs(6) + "<event>" + event +
         "</event>\n" + Tabs(5) + "</scriptEvent>\n";
}

std::string Item(const std::string& tag, const std::string& name, const std::string& event,
                 const std::string& accept) {
  return Tabs(4) + "<" + tag + ">\n" + Tabs(5) + "<name>" + name + "</name>\n" +
         Script("GeneralScreenActivateItem", "yinc") + Script("GeneralScreenActivateItem", "ydec") +
         Script("UIEvent_SendToTopScreen(activate" + event + ");", "activate") +
         Script("UIEvent_SendToTopScreen(deactivate" + event + ");", "deactivate") +
         (accept.empty() ? "" : Script(accept, "accept")) + Tabs(4) + "</" + tag + ">\n";
}

std::string Accept(const char* signal) {
  return std::string("GameFlowSignal(") + signal + "); GetUIControllerUsed(); SetControllerMask(result);";
}

// The layout of the game's MultiplayerGame screen (and its PS3 twin, which must stay as authored).
std::string MultiplayerScreen(const std::string& screen) {
  std::string s = Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>" + screen + "</name>\n" + Tabs(2) +
                  "<UIActivationGrid>\n" + Row("multiplayerItem1") + Row("multiplayerItem2") +
                  Row("multiplayerItem3") + Row("multiplayerItem4") + Tabs(2) + "</UIActivationGrid>\n" + Tabs(2) +
                  "<uiElements>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>activefonts</name>\n";
  s += Text("LocalMatch_hilight", "-180 363 10", "LocalMatch", "LOCAL_MATCH_L");
  s += Text("PlayerMatch_hilight", "-120 483 10", "PlayerMatch", "PLAYER_MATCH_L");
  s += Text("RankedMatch_hilight", "-150 423 10", "RankedMatch", "RANKED_MATCH_L");
  s += Text("TournamentMatch_hilight", "-90 543 10", "TournamentMatch", "TOURNAMENT_MATCH_L");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>highlight_move_group</name>\n";
  s += Highlight("Highlight_PositionAnim_L1", "LocalMatch") + Highlight("Highlight_PositionAnim_L2", "RankedMatch") +
       Highlight("Highlight_PositionAnim_L3", "PlayerMatch") +
       Highlight("Highlight_PositionAnim_L4", "TournamentMatch");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>inactivefonts</name>\n";
  s += Text("LocalMatch", "-180 363 16", "LocalMatch", "LOCAL_MATCH_L");
  s += Text("PlayerMatch", "-120 483 16", "PlayerMatch", "PLAYER_MATCH_L");
  s += Text("PlayerMatch_Trial", "-120 483 16", "PlayerMatch", "PLAYER_MATCH_L", true);
  s += Text("RankedMatch", "-150 423 16", "RankedMatch", "RANKED_MATCH_L");
  s += Text("RankedMatch_Trial", "-150 423 16", "RankedMatch", "RANKED_MATCH_L", true);
  s += Text("TournamentMatch", "-90 543 16", "TournamentMatch", "TOURNAMENT_MATCH_L");
  s += Text("TournamentMatch_Trial", "-90 543 16", "TournamentMatch", "TOURNAMENT_MATCH_L", true);
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(3) + "<UIElementGroup>\n" + Tabs(4) + "<name>temp_activate_items</name>\n";
  s += Item("UIGraphic", "multiplayerItem1", "localmatch", Accept("accept_VersusModeSelect"));
  s += Item("UIGraphic", "multiplayerItem2", "rankedmatch", Accept("accept_RankedMatch"));
  s += Item("UIGraphic", "multiplayerItem3", "playermatch", Accept("accept_PlayerMatch"));
  s += Item("UIGraphic", "multiplayerItem4", "TournamentMatch", Accept("accept_TournamentMatch"));
  s += Tabs(3) + "</UIElementGroup>\n" + Tabs(2) + "</uiElements>\n" + Tabs(1) + "</UIScreen>\n";
  return s;
}

// The layout of the game's PlayerMatch screen (Online Match) and its PS3 twin: Quick, Custom and Create Match.
std::string PlayerMatchScreen(const std::string& screen) {
  std::string s = Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>" + screen + "</name>\n" + Tabs(2) +
                  "<UIActivationGrid>\n" + Row("playermatchItem1") + Row("playermatchItem2") +
                  Row("playermatchItem3") + Tabs(2) + "</UIActivationGrid>\n" + Tabs(2) + "<uiElements>\n" + Tabs(4) +
                  "<UIElementGroup>\n" + Tabs(5) + "<name>activefonts</name>\n";
  s += Text("creatematch_hilight", "-120 483 10", "CreateMatch", "CREATE_MATCH_L");
  s += Text("custommatch_hilight", "-150 423 10", "CustomMatch", "CUSTOM_MATCH_L");
  s += Text("quickmatch_hilight", "-180 363 10", "QuickMatch", "QUICK_MATCH_L");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>highlight_move_group</name>\n";
  s += Highlight("Highlight_PositionAnim_L1", "QuickMatch") + Highlight("Highlight_PositionAnim_L2", "CustomMatch") +
       Highlight("Highlight_PositionAnim_L3", "CreateMatch");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>inactivefonts</name>\n";
  s += Text("creatematch", "-120 483 16", "CreateMatch", "CREATE_MATCH_L");
  s += Text("custommatch", "-150 423 16", "CustomMatch", "CUSTOM_MATCH_L");
  s += Text("quickmatch", "-180 363 16", "QuickMatch", "QUICK_MATCH_L");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(3) + "<UIElementGroup>\n" + Tabs(4) + "<name>temp_activate_items</name>\n";
  s += Item("UIGraphic", "playermatchItem1", "quickmatch", "GameflowSignal(accept_QuickMatch);");
  s += Item("UIGraphic", "playermatchItem2", "custommatch", "GameflowSignal(accept_CustomPlayerMatch);");
  s += Item("UIGraphic", "playermatchItem3", "creatematch", "GameflowSignal(accept_CreatePlayerMatch);");
  s += Tabs(3) + "</UIElementGroup>\n" + Tabs(2) + "</uiElements>\n" + Tabs(1) + "</UIScreen>\n";
  return s;
}

std::string CreateMatchScreen() {
  const char* rows[] = {"gamemodes_values",    "timer_values",   "roundstowin_values",
                        "gamespeed_values",    "classicakuma_values", "handicap_values",
                        "numprivateslots_values", "numplayers_values", "voicechat_values"};
  std::string s = Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>CreatePlayerMatch</name>\n" + Tabs(2) +
                  "<UIActivationGrid>\n";
  for (const char* row : rows) s += Row(row);
  s += Tabs(2) + "</UIActivationGrid>\n" + Tabs(2) + "<uiElements>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) +
       "<name>activefonts</name>\n";
  s += Text("PrivateSlots_hilight", "-80 640 11", "PrivateSlots", "PRIVATE_SLOTS_L");
  s += Text("PrivateSlotsvalue_hilight", "520 645 11", "PrivateSlots", "TEMP_VALUE");
  s += Text("NumberofPlayers_hilight", "-60 690 11", "NumberofPlayers", "NO_PLAYERS_L");
  s += Text("NumberofPlayersvalue_hilight", "540 695 11", "NumberofPlayers", "TEMP_VALUE");
  s += Text("ClassicAkuma_hilight", "-120 540 11", "ClassicAkuma", "CLASSIC_AKUMA_L");
  s += Text("classicakumavalue_hilight", "480 545 11", "ClassicAkuma", "TEMP_VALUE");
  s += Text("Handicap_hilight", "-100 590 11", "Handicap", "HANDICAP_L");
  s += Text("handicapvalue_hilight", "500 595 11", "Handicap", "TEMP_VALUE");
  s += Text("VoiceChat_hilight", "-40 740 11", "VoiceChat", "VOICE_CHAT_L");
  s += Text("VoiceChatvalue_hilight", "560 745 11", "VoiceChat", "TEMP_VALUE");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>highlight_move_group</name>\n";
  for (int i = 1; i <= 5; ++i) s += Highlight("Highlight_CreateMatch_L" + std::to_string(i), "Row" + std::to_string(i));
  s += Highlight("Highlight_CreateMatch_L6", "Handicap");
  s += Highlight("Highlight_CreateMatch_L7", "PrivateSlots");
  s += Highlight("Highlight_CreateMatch_L8", "NumberofPlayers") + Highlight("Highlight_CreateMatch_L9", "VoiceChat");
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>inactivefonts</name>\n";
  s += Text("PrivateSlots", "-80 640 14", "PrivateSlots", "PRIVATE_SLOTS_L");
  s += Text("PrivateSlotsvalue", "520 645 14", "PrivateSlots", "TEMP_VALUE");
  s += Text("NumberofPlayers", "-60 690 14", "NumberofPlayers", "NO_PLAYERS_L");
  s += Text("NumberofPlayersvalue", "540 695 14", "NumberofPlayers", "TEMP_VALUE");
  s += Text("ClassicAkuma", "-120 540 14", "ClassicAkuma", "CLASSIC_AKUMA_L");
  s += Text("classicakumavalue", "480 545 14", "ClassicAkuma", "TEMP_VALUE");
  s += Text("Handicap", "-100 590 14", "Handicap", "HANDICAP_L");
  s += Text("handicapvalue", "500 595 14", "Handicap", "TEMP_VALUE");
  s += Text("VoiceChat", "-40 740 14", "VoiceChat", "VOICE_CHAT_L");
  s += Text("VoiceChatvalue", "560 745 14", "VoiceChat", "TEMP_VALUE");
  s += Tabs(4) + "</UIElementGroup>\n";
  s += Item("UIGrid", "numprivateslots_values", "PrivateSlots", "");
  s += Item("UIGrid", "numplayers_values", "NumberofPlayers", "");
  s += Item("UIGrid", "classicakuma_values", "ClassicAkuma", "");
  s += Item("UIGrid", "voicechat_values", "VoiceChat", "");
  s += Tabs(2) + "</uiElements>\n" + Tabs(1) + "</UIScreen>\n";
  return s;
}

std::string LocalLobbyScreen() {
  return Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>LocalMatchLobby</name>\n" + Tabs(2) + "<UIActivationGrid>\n" +
         Row("multiplayerItem2") + Tabs(2) + "</UIActivationGrid>\n" + Tabs(1) + "</UIScreen>\n";
}

struct MenuEntry {
  const char* item;
  const char* hilight;
  const char* plain;
  const char* hidden_twin;  // an invisible copy of the plain text the game's trade-show path switches to
  const char* event;
  const char* signal;
  const char* text_id;
};

struct MenuLayout {
  std::string anim_prefix;
  bool controller_accept;
  int x0, x_step, y0, y_step;
};

const MenuLayout kMainLayout{"Highlight_PositionAnim_R", true, 1350, -30, 323, 60};
const MenuLayout kPauseLayout{"Highlight_PositionAnim_", false, 1300, 0, 276, 60};
const MenuLayout kTrainingLayout{"highlight_pausetrain_", false, 1300, 0, 286, 55};

const std::vector<MenuEntry> kMainEntries = {
    {"mainmenuItem1", "singleplayergame_hilight", "singlePlayerGame", "singlePlayerGame_OpenBeta", "SinglePlayerGame",
     "accept_SinglePlayerGame", "SINGLE_PLAYER_GAME_L"},
    {"mainmenuItem2", "multiplayergame_hilight", "multiplayerGame", nullptr, "MultiplayerGame",
     "accept_MultiplayerGame", "MULTIPLAYER_GAME_L"},
    {"mainmenuItem3", "leaderboards_hilight", "leaderboards", "leaderboards_OpenBeta", "Leaderboards",
     "accept_LeaderboardSelect", "LEADERBOARDS_L"},
    {"mainmenuItem4", "achievements_hilight", "achievements", "achievements_OpenBeta", "Achievements",
     "accept_Achievements", "ACHIEVEMENTS_L"},
    {"mainmenuItem5", "helpandoptions_hilight", "helpAndOptions", nullptr, "HelpAndOptions", "accept_HelpAndOptions",
     "HELPANDOPTIONS_L"},
    {"mainmenuItem6", "returntoarcade_hilight", "returnToArcade", nullptr, "ReturnToArcade", "accept_ReturnToArcade",
     "RETURN_TO_ARCADE_L"},
};

const std::vector<MenuEntry> kPauseEntries = {
    {"pauseItem1", "resumegame_hilight", "resumegame", nullptr, "resumegame", "accept_ResumeGame", "RESUME_GAME_L"},
    {"pauseItem2", "charactermoves_hilight", "charactermoves", nullptr, "charactermoves", "accept_charactermoves",
     "CHARACTER_MOVE_LIST_L"},
    {"pauseItem3", "helpoptions_hilight", "helpoptions", nullptr, "helpoptions", "accept_helpoptions",
     "HELPANDOPTIONS_L"},
    {"pauseItem4", "leaderboard_hilight", "leaderboard", "leaderboard_OpenBeta", "leaderboards", "accept_leaderboards",
     "LEADERBOARDS_L"},
    {"pauseItem5", "achievements__hilight", "achievements_", "achievements__OpenBeta", "achievements",
     "accept_achievements", "ACHIEVEMENTS_L"},
    {"pauseItem6", "exitgame_hilight", "exitgame", nullptr, "exitgame", "accept_ExitGame", "EXIT_GAME_L"},
};

const std::vector<MenuEntry> kTrainingEntries = {
    {"pauseItem1", "resumegame_hilight", "resumegame", nullptr, "resumegame", "accept_ResumeGame", "RESUME_GAME_L"},
    {"pauseItem2", "changecharacter_hilight", "changecharacter", nullptr, "changecharacter", "accept_changecharacter",
     "CHANGE_CHARACTER_L"},
    {"pauseItem3", "charactermoves_hilight", "charactermoves", nullptr, "charactermoves", "accept_charactermoves",
     "CHARACTER_MOVE_LIST_L"},
    {"pauseItem4", "trainingmode_hilight", "trainingmode", nullptr, "trainingmode", "accept_trainingmode",
     "TRAINING_MODE_OPTIONS_L"},
    {"pauseItem5", "helpoptions_hilight", "helpoptions", nullptr, "helpoptions", "accept_helpoptions",
     "HELPANDOPTIONS_L"},
    {"pauseItem6", "leaderboard_hilight", "leaderboards", nullptr, "leaderboards", "accept_leaderboards",
     "LEADERBOARDS_L"},
    {"pauseItem7", "achievements_hilight", "achievements", nullptr, "achievements", "accept_achievements",
     "ACHIEVEMENTS_L"},
    {"pauseItem8", "exitgame_hilight", "exitgame", nullptr, "exitgame", "accept_exitgame", "EXIT_GAME_L"},
};

std::string AcceptFor(const MenuLayout& layout, const std::string& signal) {
  return layout.controller_accept ? "GetUIControllerUsed(); SetControllerMask(result); GameFlowSignal(" + signal + ");"
                                  : "GameFlowSignal(" + signal + ");";
}

std::string PositionOf(const MenuLayout& layout, size_t row, int z) {
  return std::to_string(layout.x0 + int(row) * layout.x_step) + " " + std::to_string(layout.y0 + int(row) * layout.y_step) +
         " " + std::to_string(z);
}

// A menu screen laid out like the game's MainMenu and PauseMenu_* screens: one grid row, one visible text pair, one
// highlight event and one activation item per entry.
std::string MenuScreen(const std::string& screen, const std::vector<MenuEntry>& entries, const MenuLayout& layout) {
  std::string s = Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>" + screen + "</name>\n" + Tabs(2) + "<UIActivationGrid>\n";
  for (const MenuEntry& entry : entries) s += Row(entry.item);
  s += Tabs(2) + "</UIActivationGrid>\n" + Tabs(2) + "<uiElements>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) +
       "<name>activefonts</name>\n";
  for (size_t i = 0; i < entries.size(); ++i) {
    s += Text(entries[i].hilight, PositionOf(layout, i, 10), entries[i].event, entries[i].text_id);
  }
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>highlight_move_group</name>\n";
  for (size_t i = 0; i < entries.size(); ++i) {
    s += Highlight(layout.anim_prefix + std::to_string(i + 1), entries[i].event);
  }
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>inactivefonts</name>\n";
  for (size_t i = 0; i < entries.size(); ++i) {
    s += Text(entries[i].plain, PositionOf(layout, i, 16), entries[i].event, entries[i].text_id);
    if (entries[i].hidden_twin) {
      s += Text(entries[i].hidden_twin, PositionOf(layout, i, 16), entries[i].event, entries[i].text_id, true);
    }
  }
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(3) + "<UIElementGroup>\n" + Tabs(4) + "<name>temp_activate_items</name>\n";
  for (const MenuEntry& entry : entries) {
    s += Item("UIGraphic", entry.item, entry.event, AcceptFor(layout, entry.signal));
  }
  s += Tabs(3) + "</UIElementGroup>\n" + Tabs(2) + "</uiElements>\n" + Tabs(1) + "</UIScreen>\n";
  return s;
}

struct Board {
  const char* name;      // the event and text name suffix
  const char* item;      // the activation item
  const char* anim;      // the highlight animation
  const char* text_id;
  int menu_y, game_y;    // the text slot (the first slot is the Rebalanced Weekly one)
  const char* signal;
};
const std::vector<Board> kBoards = {
    {"ClassicAllTime", "leaderboardselectItem4", "Highlight_PositionAnim_R4", "CLASSIC_ALLTIME", 539, 460, "accept_ClassicAllTimeLeaderboard"},
    {"ClassicTour", "leaderboardselectItem5", "Highlight_PositionAnim_R6", "CLASSIC_TOURNAMENT", 659, 580, "accept_ClassicTourLeaderboard"},
    {"ClassicWeekly", "leaderboardselectItem1", "Highlight_PositionAnim_R3", "CLASSIC_WEEKLY", 479, 400, "accept_ClassicWeeklyLeaderboard"},
    {"RebalAllTime", "leaderboardselectItem2", "Highlight_PositionAnim_R2", "REBAL_ALLTIME", 419, 340, "accept_RebalAllTimeLeaderboard"},
    {"RebalTour", "leaderboardselectItem6", "Highlight_PositionAnim_R5", "REBAL_TOURNAMENT", 599, 520, "accept_RebalTourLeaderboard"},
    {"RebalWeekly", "leaderboardselectItem3", "Highlight_PositionAnim_R1", "REBAL_WEEKLY", 358, 280, "accept_RebalWeeklyLeaderboard"},
};

std::string BoardText(const Board& board, bool hilight, bool in_game) {
  const bool first = std::string(board.name) == "RebalWeekly";
  const int y = in_game ? board.game_y : board.menu_y;
  const std::string x = in_game ? "1300" : std::to_string(board.menu_y == 358 ? 1320 : 1290);
  const std::string color = hilight ? (first ? "1 1 1 1" : "1 1 1 0")
                                    : std::string("0.356863 0.337255 0.474510 ") + (first ? "0" : "1");
  return Tabs(5) + "<UIText>\n" + Tabs(6) + "<name>" + board.name + (hilight ? "_hilight" : "") + "</name>\n" + Tabs(6) +
         "<descName>default_text</descName>\n" + Tabs(6) + "<pos>" + x + " " + std::to_string(y) + (hilight ? " 10" : " 16") +
         "</pos>\n" + Tabs(6) + "<color>" + color + "</color>\n" + Tabs(6) + "<animEvent>\n" + Tabs(7) +
         "<anim>turn_transparent_quick</anim>\n" + Tabs(7) + "<event>activate" + board.name + "</event>\n" + Tabs(6) +
         "</animEvent>\n" + Tabs(6) + "<textID>" + board.text_id + "</textID>\n" + Tabs(5) + "</UIText>\n";
}

// Leaderboard Select (the Main Menu's) and Leaderboard Select_InGame (the Pause Menu's): six boards in a shuffled grid.
std::string LeaderboardSelectScreen(const std::string& screen, bool in_game) {
  std::string s = Tabs(1) + "<UIScreen>\n" + Tabs(2) + "<name>" + screen + "</name>\n" + Tabs(2) + "<UIActivationGrid>\n";
  for (const Board& board : kBoards) s += Row(board.item);
  s += Tabs(2) + "</UIActivationGrid>\n" + Tabs(2) + "<uiElements>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) +
       "<name>activefonts</name>\n";
  for (const Board& board : kBoards) s += BoardText(board, true, in_game);
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>highlight_move_group</name>\n";
  for (const Board& board : kBoards) s += Highlight(board.anim, board.name);
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(4) + "<UIElementGroup>\n" + Tabs(5) + "<name>inactivefonts</name>\n";
  for (const Board& board : kBoards) s += BoardText(board, false, in_game);
  s += Tabs(4) + "</UIElementGroup>\n" + Tabs(3) + "<UIElementGroup>\n" + Tabs(4) + "<name>temp_activate_items</name>\n";
  for (const Board& board : kBoards) s += Item("UIGraphic", board.item, board.name, "GameFlowSignal(" + std::string(board.signal) + ");");
  s += Tabs(3) + "</UIElementGroup>\n" + Tabs(2) + "</uiElements>\n" + Tabs(1) + "</UIScreen>\n";
  return s;
}

std::string ScreenSet() {
  return "<UIScreenSet>\n" + CreateMatchScreen() + LocalLobbyScreen() + MultiplayerScreen("MultiplayerGame") +
         MultiplayerScreen("MultiplayerGame_ps3") + PlayerMatchScreen("PlayerMatch") +
         PlayerMatchScreen("PlayerMatch_ps3") + MenuScreen("MainMenu", kMainEntries, kMainLayout) +
         MenuScreen("MainMenu_ps3", kMainEntries, kMainLayout) + MenuScreen("MainMenuTrial", kMainEntries, kMainLayout) +
         MenuScreen("PauseMenu_Regular", kPauseEntries, kPauseLayout) +
         MenuScreen("PauseMenu_Regular_ps3", kPauseEntries, kPauseLayout) +
         MenuScreen("PauseMenu_Demo", kPauseEntries, kPauseLayout) +
         MenuScreen("PauseMenu_Training", kTrainingEntries, kTrainingLayout) +
         MenuScreen("PauseMenu_Training_ps3", kTrainingEntries, kTrainingLayout) +
         LeaderboardSelectScreen("LeaderboardSelect", false) + LeaderboardSelectScreen("LeaderboardSelect_InGame", true) +
         "</UIScreenSet>\n";
}

// The screen itself, not an element of another screen with the same name (Multiplayer has a PlayerMatch text).
std::string ScreenOf(const std::string& xml, const std::string& name) {
  const std::string name_tag = "<name>" + name + "</name>";
  for (size_t at = xml.find(name_tag); at != std::string::npos; at = xml.find(name_tag, at + 1)) {
    const size_t begin = xml.rfind("<UIScreen>", at);
    if (begin == std::string::npos) continue;
    const std::string between = xml.substr(begin + 10, at - begin - 10);
    if (between.find_first_not_of(" \t\r\n") != std::string::npos) continue;
    return xml.substr(begin, xml.find("</UIScreen>", at) - begin);
  }
  return {};
}

std::vector<std::string> GridRows(const std::string& screen) {
  std::vector<std::string> rows;
  const std::string grid = screen.substr(0, screen.find("</UIActivationGrid>"));
  const std::regex row(R"(<row>\s*<name>(\w+)</name>\s*</row>)");
  for (auto it = std::sregex_iterator(grid.begin(), grid.end(), row); it != std::sregex_iterator(); ++it) {
    rows.push_back((*it)[1]);
  }
  return rows;
}

// The element whose <name> is `name`, from its opening tag to its closing tag.
std::string ElementOf(const std::string& screen, const std::string& tag, const std::string& name) {
  const std::string open = "<" + tag + ">", close = "</" + tag + ">", name_tag = "<name>" + name + "</name>";
  for (size_t at = screen.find(name_tag); at != std::string::npos; at = screen.find(name_tag, at + 1)) {
    const size_t begin = screen.rfind(open, at);
    if (begin == std::string::npos) continue;
    const std::string between = screen.substr(begin + open.size(), at - begin - open.size());
    if (between.find_first_not_of(" \t\r\n") != std::string::npos) continue;
    return screen.substr(begin, screen.find(close, at) + close.size() - begin);
  }
  return {};
}

std::string AcceptScript(const std::string& screen, const std::string& item) {
  const std::string element = ElementOf(screen, "UIGraphic", item);
  const size_t accept = element.find("<event>accept</event>");
  if (accept == std::string::npos) return {};
  const size_t script = element.rfind("<script>", accept);
  return element.substr(script + 8, element.find("</script>", script) - script - 8);
}

void TestMultiplayerKeepsRankedWithoutTournament() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  CHECK(patch && patch->multiplayer && patch->create_match);
  if (!patch) return;
  const std::string before = ScreenOf(original, "MultiplayerGame");
  const std::string screen = ScreenOf(patch->xml, "MultiplayerGame");
  CHECK(GridRows(before).size() == 4);
  const std::vector<std::string> rows = GridRows(screen);
  CHECK((rows == std::vector<std::string>{"multiplayerItem1", "multiplayerItem2", "multiplayerItem3"}));
  // Local, Ranked and Player Match each send their own game-flow signal.
  CHECK(AcceptScript(screen, rows[0]) == Accept("accept_VersusModeSelect"));
  CHECK(AcceptScript(screen, rows[1]) == Accept("accept_RankedMatch"));
  CHECK(AcceptScript(screen, rows[2]) == Accept("accept_PlayerMatch"));
  // The three rows keep the authored items, texts and positions.
  for (const char* item : {"multiplayerItem1", "multiplayerItem2", "multiplayerItem3"}) {
    CHECK(ElementOf(screen, "UIGraphic", item) == ElementOf(before, "UIGraphic", item));
  }
  for (const char* name : {"LocalMatch_hilight", "LocalMatch", "RankedMatch_hilight", "RankedMatch", "RankedMatch_Trial",
                           "PlayerMatch_hilight", "PlayerMatch", "PlayerMatch_Trial"}) {
    CHECK(!ElementOf(screen, "UIText", name).empty() && ElementOf(screen, "UIText", name) == ElementOf(before, "UIText", name));
  }
  CHECK(Has(screen, "<anim>Highlight_PositionAnim_L1</anim>\n\t\t\t\t\t\t<event>activateLocalMatch</event>"));
  CHECK(Has(screen, "<anim>Highlight_PositionAnim_L2</anim>\n\t\t\t\t\t\t<event>activateRankedMatch</event>"));
  CHECK(Has(screen, "<anim>Highlight_PositionAnim_L3</anim>\n\t\t\t\t\t\t<event>activatePlayerMatch</event>"));
  CHECK(!Has(screen, "Highlight_PositionAnim_L4"));
}

void TestTournamentIsGone() {
  const auto patch = PatchScreenSet(ScreenSet());
  if (!patch) {
    CHECK(false);
    return;
  }
  const std::string screen = ScreenOf(patch->xml, "MultiplayerGame");
  for (const char* word : {"Tournament", "multiplayerItem4"}) CHECK(!Has(screen, word));
  // No focus target without a row, and no row without its item: no phantom entries.
  CHECK(Count(screen, "<UIGraphic>") == GridRows(screen).size());
  for (const std::string& row : GridRows(screen)) CHECK(!ElementOf(screen, "UIGraphic", row).empty());
  CHECK(Count(screen, "<visible>false</visible>") == 2);  // RankedMatch_Trial and PlayerMatch_Trial, as authored
}

// Find Match (the game's Quick Match row, renamed), Custom Match with its room list, and Create Match.
void TestOnlineMatchKeepsCustomMatch() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  CHECK(patch && ScreenOf(patch->xml, "PlayerMatch") == ScreenOf(original, "PlayerMatch"));
}

void TestOtherScreensStayAuthored() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  if (!patch) {
    CHECK(false);
    return;
  }
  CHECK(ScreenOf(patch->xml, "MultiplayerGame_ps3") == ScreenOf(original, "MultiplayerGame_ps3"));
  CHECK(ScreenOf(patch->xml, "LocalMatchLobby") == ScreenOf(original, "LocalMatchLobby"));
  CHECK(ScreenOf(patch->xml, "PlayerMatch_ps3") == ScreenOf(original, "PlayerMatch_ps3"));
  CHECK(patch->xml.rfind("<UIScreenSet>", 0) == 0 && Has(patch->xml, "</UIScreenSet>"));
}

void TestCreateMatchHasNoLobbySize() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  if (!patch) {
    CHECK(false);
    return;
  }
  const std::string screen = ScreenOf(patch->xml, "CreatePlayerMatch");
  const std::vector<std::string> rows = GridRows(screen);
  CHECK(rows.size() == 8);
  CHECK(rows.size() == 8 && rows[5] == "numprivateslots_values" && rows[6] == "numplayers_values" &&
        rows.back() == "voicechat_values");
  CHECK(Count(screen, "<UIGrid>") == 4);
  CHECK(std::find(rows.begin(), rows.end(), "classicakuma_values") == rows.end());
  CHECK(Has(screen, "<anim>Highlight_CreateMatch_L5</anim>\n\t\t\t\t\t\t<event>activateHandicap</event>"));
  // The update script still writes those values, so their texts are hidden rather than removed.
  for (const char* name : {"ClassicAkuma_hilight", "classicakumavalue_hilight", "ClassicAkuma",
                           "classicakumavalue"}) {
    const std::string text = ElementOf(screen, "UIText", name);
    CHECK(Has(text, "</descName>\n\t\t\t\t\t\t<visible>false</visible>\n"));
  }
  CHECK(Has(ElementOf(screen, "UIText", "Handicap"), "<pos>-120 540 14</pos>"));
  CHECK(Has(ElementOf(screen, "UIText", "PrivateSlots"), "<pos>-100 590 14</pos>"));
  CHECK(Has(ElementOf(screen, "UIText", "NumberofPlayers"), "<pos>-80 640 14</pos>"));
  CHECK(Has(ElementOf(screen, "UIText", "VoiceChat"), "<pos>-60 690 14</pos>"));
  CHECK(Has(ElementOf(screen, "UIText", "VoiceChatvalue_hilight"), "<pos>540 695 11</pos>"));
  CHECK(Has(screen, "Highlight_CreateMatch_L8") && !Has(screen, "Highlight_CreateMatch_L9"));
}

void TestPatchIsAllOrNothingPerScreen() {
  CHECK(!PatchScreenSet("<scripts><script name=\"x\"/></scripts>"));
  CHECK(!PatchScreenSet(""));
  const auto once = PatchScreenSet(ScreenSet());
  CHECK(once && !PatchScreenSet(once->xml));

  // A Multiplayer screen laid out differently is left whole; Create Player Match is still patched.
  std::string other = ScreenSet();
  const size_t trial = other.find("<name>TournamentMatch_Trial</name>");
  other.replace(trial, 34, "<name>TournamentMatch_Demo_</name>");
  const auto patch = PatchScreenSet(other);
  CHECK(patch && !patch->multiplayer && patch->create_match);
  if (patch) CHECK(ScreenOf(patch->xml, "MultiplayerGame") == ScreenOf(other, "MultiplayerGame"));

  // A duplicated element makes the target ambiguous.
  std::string twice = ScreenSet();
  const std::string row = Row("multiplayerItem4");
  twice.insert(twice.find(row, twice.find("<name>MultiplayerGame</name>")), row);
  const auto ambiguous = PatchScreenSet(twice);
  CHECK(ambiguous && !ambiguous->multiplayer);

  // CRLF documents keep their line endings.
  std::string crlf;
  for (const char c : ScreenSet()) crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
  const auto windows = PatchScreenSet(crlf);
  CHECK(windows && windows->multiplayer && windows->create_match);
  CHECK(windows && windows->leaderboard_select && windows->leaderboard_select_in_game);
  if (windows) {
    CHECK(!Has(std::regex_replace(windows->xml, std::regex("\r\n"), ""), "\n"));
    CHECK(Has(windows->xml, "</descName>\r\n\t\t\t\t\t\t<visible>false</visible>\r\n"));
  }
}

std::pair<int, int> TextPosition(const std::string& screen, const std::string& name) {
  const std::string text = ElementOf(screen, "UIText", name);
  std::smatch m;
  if (!std::regex_search(text, m, std::regex(R"(<pos>(-?\d+) (-?\d+) )"))) return {0, 0};
  return {std::stoi(m[1]), std::stoi(m[2])};
}

// Main Menu and Pause Menus keep their Leaderboards row: it opens the one board.
void TestMenusKeepTheirLeaderboardsRow() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  if (!patch) {
    CHECK(false);
    return;
  }
  for (const char* name : {"MainMenu", "MainMenu_ps3", "MainMenuTrial", "PauseMenu_Regular", "PauseMenu_Regular_ps3",
                           "PauseMenu_Demo", "PauseMenu_Training", "PauseMenu_Training_ps3", "MultiplayerGame_ps3"}) {
    CHECK(!ScreenOf(original, name).empty() && ScreenOf(patch->xml, name) == ScreenOf(original, name));
  }
  CHECK(GridRows(ScreenOf(patch->xml, "MainMenu")).size() == 6 && GridRows(ScreenOf(patch->xml, "PauseMenu_Regular")).size() == 6);
}

void CheckOneLadderBoard(const std::string& original_set, const std::string& patched_set, const std::string& name,
                         bool in_game) {
  const std::string before = ScreenOf(original_set, name);
  const std::string screen = ScreenOf(patched_set, name);
  CHECK(!screen.empty() && screen != before && GridRows(before).size() == 6);
  // Only the Rebalanced All Time board stays: its row, item, texts and highlight, accepting its own signal.
  CHECK((GridRows(screen) == std::vector<std::string>{"leaderboardselectItem2"}));
  CHECK(AcceptScript(screen, "leaderboardselectItem2") == "GameFlowSignal(accept_RebalAllTimeLeaderboard);");
  CHECK(Count(screen, "<UIGraphic>") == 1 && Count(screen, "<UIText>") == 2);
  for (const char* gone : {"ClassicAllTime", "ClassicTour", "ClassicWeekly", "RebalTour", "RebalWeekly", "leaderboardselectItem1",
                           "leaderboardselectItem3", "leaderboardselectItem4", "leaderboardselectItem5", "leaderboardselectItem6"}) {
    CHECK(!Has(screen, gone));
  }
  // The board takes the first slot (and its animation): same place the first row had.
  const std::pair<int, int> slot = in_game ? std::make_pair(1300, 280) : std::make_pair(1320, 358);
  CHECK(TextPosition(screen, "RebalAllTime_hilight") == slot);
  CHECK(TextPosition(screen, "RebalAllTime") == slot);
  CHECK(Has(screen, "<anim>Highlight_PositionAnim_R1</anim>\n\t\t\t\t\t\t<event>activateRebalAllTime</event>"));
  CHECK(Count(screen, "<animEvent>") == 3);  // the highlight text, the plain text and the move
  // It is named after the mode, and starts highlighted as the first slot always did.
  for (const char* text : {"RebalAllTime_hilight", "RebalAllTime"}) {
    CHECK(Has(ElementOf(screen, "UIText", text), "<textID>RANKED_MATCH_L</textID>"));
  }
  CHECK(Has(ElementOf(screen, "UIText", "RebalAllTime_hilight"), "<color>1 1 1 1</color>"));
  CHECK(Has(ElementOf(screen, "UIText", "RebalAllTime"), "<color>0.356863 0.337255 0.474510 0</color>"));
}

void TestLeaderboardSelectKeepsTheRankedLadder() {
  const std::string original = ScreenSet();
  const auto patch = PatchScreenSet(original);
  CHECK(patch && patch->leaderboard_select && patch->leaderboard_select_in_game);
  if (!patch) return;
  CheckOneLadderBoard(original, patch->xml, "LeaderboardSelect", false);
  CheckOneLadderBoard(original, patch->xml, "LeaderboardSelect_InGame", true);
}

// A screen laid out differently is left whole, and the others are still patched.
void TestLeaderboardPatchIsAllOrNothingPerScreen() {
  std::string other = ScreenSet();
  const size_t at = other.find("<name>RebalTour_hilight</name>");
  CHECK(at != std::string::npos);
  other.replace(at, 30, "<name>RebalDemo_hilight</name>");
  const auto patch = PatchScreenSet(other);
  CHECK(patch && !patch->leaderboard_select && patch->leaderboard_select_in_game);
  if (patch) CHECK(ScreenOf(patch->xml, "LeaderboardSelect") == ScreenOf(other, "LeaderboardSelect"));
}

// The strings and screens behind Leaderboards stay: the game's own boards are fed from Epic.
void TestLeaderboardInfrastructureIsKept() {
  const std::string table = ReadSource("localization/pt_br_game_text.cpp");
  for (const char* id : {"LEADERBOARDS_L", "tid_mmLeaderboards", "tid_LeaderboardSelectHelp", "LEADERBOARD_SELECT"}) {
    CHECK(Has(table, id));
  }
  const std::string menu = ReadSource("online_menu.cpp");
  CHECK(!Has(menu, "kMainMenuScreen") && Has(menu, "kLeaderboardSelectScreen") && Has(menu, "RANKED_MATCH_L"));
  const std::string hook = ReadSource("online_menu_hook.cpp");
  CHECK(Has(hook, "leaderboards menu ladder select={} select_in_game={}"));
  CHECK(Has(hook, "leaderboards menu help rows select={} select_in_game={}"));
}

std::vector<uint8_t> HelpTable() {
  std::vector<uint8_t> table(kHelpTextEntries * kHelpTextEntryBytes, 0);
  const auto put = [&](uint32_t index, const char* screen, std::vector<uint32_t> lines) {
    uint8_t* entry = table.data() + index * kHelpTextEntryBytes;
    StoreBE32(entry, 0, ScreenNameHash(screen));
    StoreBE32(entry, 4, uint32_t(lines.size()));
    StoreBE32(entry, 8, 0x8000 + index);
    for (uint32_t i = 0; i < lines.size(); ++i) StoreBE32(entry, 12 + 4 * i, lines[i]);
  };
  put(0, "arcadeModeSelect", {0x11, 0x12});
  put(5, "createPlayerMatch", {0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58});
  put(9, "multiplayerGame", {0x90, 0x91, 0x92, 0x93});
  put(10, "multiplayerGame_ps3", {0xA0, 0xA1, 0xA2, 0xA3});
  put(12, "playerMatch", {0xC0, 0xC1, 0xC2});
  put(13, "playerMatch_ps3", {0xD0, 0xD1, 0xD2, 0xD3});
  put(20, "MainMenu", {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5});
  put(26, "LeaderboardSelect", {0x61, 0x62, 0x63, 0x64, 0x65, 0x66});
  put(27, "LeaderboardSelect_InGame", {0x71, 0x72, 0x73, 0x74, 0x75, 0x76});
  return table;
}

std::vector<uint32_t> HelpLines(const std::vector<uint8_t>& table, uint32_t index) {
  const uint8_t* entry = table.data() + index * kHelpTextEntryBytes;
  std::vector<uint32_t> lines;
  for (uint32_t i = 0; i < LoadBE32(entry, 4); ++i) lines.push_back(LoadBE32(entry, 12 + 4 * i));
  return lines;
}

void TestHelpLinesFollowTheRows() {
  CHECK(ScreenNameHash("MULTIPLAYERGAME") == 0x0CB5DD33u);
  CHECK(ScreenNameHash("multiplayerGame") == ScreenNameHash(kMultiplayerScreen));
  CHECK(ScreenNameHash("createPlayerMatch") == 0xAF13AA95u);
  std::vector<uint8_t> table = HelpTable();
  const HelpTextPatch patch = PatchHelpText(table.data());
  CHECK(patch.multiplayer && patch.create_match);
  CHECK((HelpLines(table, 9) == std::vector<uint32_t>{0x90, 0x91, 0x92}));
  CHECK((HelpLines(table, 12) == std::vector<uint32_t>{0xC0, 0xC1, 0xC2}));
  CHECK((HelpLines(table, 13) == std::vector<uint32_t>{0xD0, 0xD1, 0xD2, 0xD3}));
  CHECK(LoadBE32(table.data() + 9 * kHelpTextEntryBytes, 12 + 4 * 3) == 0);
  CHECK((HelpLines(table, 5) == std::vector<uint32_t>{0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, 0x58}));
  CHECK((HelpLines(table, 10) == std::vector<uint32_t>{0xA0, 0xA1, 0xA2, 0xA3}));
  CHECK((HelpLines(table, 0) == std::vector<uint32_t>{0x11, 0x12}));
  // The one board keeps the help line of its own row (the all-time one); the Main Menu keeps all its lines.
  CHECK(patch.leaderboard_select && patch.leaderboard_select_in_game);
  CHECK((HelpLines(table, 26) == std::vector<uint32_t>{0x62}));
  CHECK((HelpLines(table, 27) == std::vector<uint32_t>{0x72}));
  CHECK((HelpLines(table, 20) == std::vector<uint32_t>{0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}));
  CHECK(HelpTextScreenText(table.data(), kMultiplayerScreen) == 0x8009);
  CHECK(HelpTextScreenText(table.data(), "Unknown") == 0);
  // A table that is already patched (or laid out differently) is left alone.
  const std::vector<uint8_t> once = table;
  const HelpTextPatch again = PatchHelpText(table.data());
  CHECK(!again.multiplayer && !again.create_match && table == once);
  CHECK(!again.leaderboard_select && !again.leaderboard_select_in_game);
}

void TestHooksCoverBothImages() {
  const std::string menu = ReadSource("online_menu_hook.cpp");
  for (const char* hook : {"base013_sub_82416E80", "base013_sub_823D4150", "base013_sub_823D44F8",
                           "tu023_sub_82417548", "tu023_sub_823D4820", "tu023_sub_823D4BC8"}) {
    CHECK(Has(menu, std::string("REX_HOOK_RAW(") + hook + ")") && Has(menu, std::string("REX_EXTERN(__imp__") + hook));
  }
  const size_t guard = menu.find("#if SSF2T_TITLE_UPDATE_IMAGE");
  CHECK(guard != std::string::npos && guard < menu.find("REX_HOOK_RAW(tu023_") && menu.find("base013_") < guard);
  CHECK(Base013PlayerMatch::kXmlDocumentParse == 0x82416E80 && TitleUpdate023PlayerMatch::kXmlDocumentParse == 0x82417548);
  CHECK(Base013PlayerMatch::kHelpTextLoad == 0x823D4150 && TitleUpdate023PlayerMatch::kHelpTextLoad == 0x823D4820);
  CHECK(Base013PlayerMatch::kHelpTextTable == 0x83C28140 && TitleUpdate023PlayerMatch::kHelpTextTable == 0x83C284B8);
  CHECK(Base013PlayerMatch::kErrorLevel == 0x83E37F74 && TitleUpdate023PlayerMatch::kErrorLevel == 0x83E3848C);
  CHECK(Has(menu, "SystemHeapFree(copy)"));
  const std::string cmake = ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "CMakeLists.txt");
  CHECK(Has(cmake, "src/online_menu.cpp") && Has(cmake, "src/online_menu_hook.cpp"));
}

void TestGateHookUsesTheProvenConvention() {
  const std::string hook = ReadSource("player_match_hook.cpp");
  const size_t begin = hook.find("static void RequestOnlineSignIn(");
  const std::string gate = hook.substr(begin, hook.find("static void SetError(", begin) - begin);
  // Authenticated: the guest's own gate runs and decides; its result is never forced.
  CHECK(Has(gate, "original(ctx, base);"));
  CHECK(!Has(gate, "ctx.r3.u64 = 1"));
  CHECK(Has(gate, "ssf2t::SignInAllowed(ctx.r3.u32) ? \"allow\" : \"deny\""));
  // Online play on, service down: ONLINE UNAVAILABLE instead of the Xbox LIVE wording.
  CHECK(Has(gate, "ssf2t::OnlineGate::kServiceUnavailable"));
  CHECK(Has(gate, "ssf2t::kOnlineUnavailableTitle") && Has(gate, "ctx.r3.u64 = 0;"));
  // The LIVE profile is the active user's, not always user 0.
  CHECK(Has(hook, "user == LiveUser<G>(base)"));
  CHECK(!Has(hook, "user == 0 &&") && !Has(hook, "(user == 0 ||"));
  CHECK(!Has(hook, "NotAvailable") && !Has(hook, "82442210") && !Has(hook, "82442940"));
  CHECK(Has(hook, "REX_HOOK_RAW(base013_sub_823EAEE8) { Base::SetError("));
  CHECK(Has(hook, "REX_HOOK_RAW(tu023_sub_823EB5D8) { Update::SetError("));
  // Native TU023 capacity is kept unless the session is a tournament duel.
  CHECK(Has(hook, "G::kCreateMatchSettings + ssf2t::kCreateMatchTournamentOffset)) return;"));
  CHECK(Count(hook, "ApplyDuelSlotLimit<G>(base);") == 3);
  const size_t lobby = hook.find("static void CreateLobby(");
  CHECK(lobby != std::string::npos &&
        hook.find("ApplyDuelSlotLimit<G>(base);", lobby) < hook.find("original(ctx, base);", lobby));
  CHECK(Has(hook, "StoreBE32(base, private_at, 0);"));
  CHECK(Has(hook, "REX_HOOK_RAW(base013_sub_823BD588) { Base::CreateLobby(") &&
        Has(hook, "REX_HOOK_RAW(tu023_sub_823BD540) { Update::CreateLobby("));
  const std::string net = ReadSource("player_match_net_hook.cpp");
  CHECK(Has(net, "user == ssf2t::LiveUserIndex(LoadBE32(base, G::kUserIndex))"));
}

void TestTelemetryNamesTheGate() {
  const std::string hook = ReadSource("player_match_hook.cpp");
  const std::string menu = ReadSource("online_menu_hook.cpp");
  for (const char* line : {"online_match selected", "online_match gate begin",
                           "online sign-in request begin argument=",
                           "online sign-in request original_result=",
                           "online sign-in request override_result=",
                           "online sign-in request caller=", "online sign-in request branch=",
                           "online sign-in request popup=", "connection_required popup source=",
                           "online_match enter player_match_fsm"}) {
    CHECK(Has(hook, line));
  }
  CHECK(Has(menu, "multiplayer menu enter"));
  CHECK(Has(menu, "online_match menu items find=1 custom=1 create=1"));
  CHECK(Has(menu, "multiplayer menu items local=1 ranked=1 online=1 tournament={}"));
  CHECK(Has(menu, "if (in_multiplayer && !g_in_multiplayer)"));
}

// The Game Lobby's scripts as the game ships them (unrelated statements trimmed), with the Leaderboard's own gamer card
// lookup that must stay.
std::string LobbyScripts(bool gamer_card_call = true) {
  return "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<scripts>\n"
         "\t<script name=\"GameLobbyUpdateHelpText\">\n"
         "      if( IsSpectator() )\n      {        \n"
         "        UIText_SetString_TextID(screenHelpText, tid_GameLobbyHelp_spectator);\n      }\n"
         "      else\n      {\n        UIText_SetString_TextID(screenHelpText, tid_GameLobbyHelp);\n      }\n"
         "      if( IsPS3() )\n      {\n        UIText_SetString_TextID(selectionHelpText, tid_blank);\n      }\n"
         "      else\n      {\n        UIText_SetString_TextID(selectionHelpText, tid_glGamertagSlot01);\n      }\n"
         "\t</script>\n"
         "\t<script name=\"GameLobbyUpdate\">\n"
         "\t    if (IsNewlyPressedPF(BUTTON3, 0))\n\t    {\n"
         "\t\t    /* X button. Invite only for player/friendly matches. */\n"
         "\t\t    if ( GameFlowIsOnStack(player_match_fsm) )\n\t\t    {\n"
         "          GeneralScreenAccept();\n  \t      InviteToGame();  \n\t\t    }\n\t    }\n"
         "\t    else if (IsNewlyPressedPF(BUTTON4, 0))\n\t    {\n"
         "\t\t    /* Y button */\n        /* DO NOT ALLOW LOOKUP IN RANKED MATCH */\n"
         "        if( GetGameType() ne 1 )\n        {\n          if( not IsPS3() )\n          {\n"
         "            GeneralScreenAccept();\n\t\t        UIActivationGrid_GetCurrentIndex();\n" +
         std::string(gamer_card_call ? "\t\t        ViewGamercard(result);\n" : "\t\t        PlayerReview(result);\n") +
         "          }\n        }\n\t    }\n"
         "\t    else if (IsNewlyPressedPF(BUTTON2, 0))\n\t    {\n"
         "\t\t    /* B button */\n\t\t    GameFlowSignal(go_back);\n\t    }     \n"
         "\t    else if (IsNewlyPressedPF(BUTTON1, 0))\n\t    {\n"
         "\t\t    /* A button */\n        if( not IsSpectator() )\n        {\n"
         "\t\t      ToggleReady();\n          GeneralScreenAccept();\n        }\n\t    }     \n"
         "\t    else if (IsNewlyPressedPF(LEFT_TRIGGER, 0))\n\t    {\n"
         "\t\t    /* LB button */\n        if( not IsPS3() )\n        {\n"
         "          GeneralScreenAccept();\n\t\t      ShowPlayersUI();\n        }\n\t    }\n"
         "      /* Feature Removed\n      else if (IsNewlyPressedPF(RIGHT_TRIGGER, 0))\n\t    {\n"
         "        GeneralScreenAccept();\n      } \n      */\n"
         "\t    GameLobbySetDefaultState();\n"
         "\t</script>\n"
         "\t<script name=\"LeaderboardUpdate\">\n"
         "\t    if (IsNewlyPressedPF(BUTTON4, 0))\n\t    {\n\t\t    ViewGamercard(result);\n\t    }\n"
         "\t</script>\n</scripts>\n";
}

std::string ScriptBody(const std::string& xml, const std::string& name) {
  const size_t begin = xml.find("<script name=\"" + name + "\">");
  return begin == std::string::npos ? std::string() : xml.substr(begin, xml.find("</script>", begin) - begin);
}

// The Guide's gamer card and players list are ReXGlue stubs: their buttons go, Invite Player, Start Match (ready) and
// Leave Lobby stay.
void TestGameLobbyKeepsOnlyWorkingActions() {
  const auto checked = PatchLobbyScripts(LobbyScripts(), true);
  CHECK(checked && Count(checked->xml, "if (GetIsReady(69)) { ToggleReady(); }") == 1);
  CHECK(checked && Count(checked->xml, "ToggleReady();") == 1);
  const auto patch = PatchLobbyScripts(LobbyScripts());
  CHECK(patch && !Has(patch->xml, "GetIsReady(69)"));
  CHECK(patch && patch->gamer_card && patch->players_list && patch->slot_help);
  if (!patch) return;
  const std::string update = ScriptBody(patch->xml, "GameLobbyUpdate");
  CHECK(!Has(update, "ViewGamercard(") && !Has(update, "BUTTON4"));
  CHECK(!Has(update, "ShowPlayersUI(") && !Has(update, "LEFT_TRIGGER"));
  CHECK(Has(update, "if (IsNewlyPressedPF(BUTTON3, 0))") && Has(update, "InviteToGame();"));
  CHECK(Has(update, "else if (IsNewlyPressedPF(BUTTON1, 0))") && Has(update, "ToggleReady();"));
  CHECK(Has(update, "else if (IsNewlyPressedPF(BUTTON2, 0))") && Has(update, "GameFlowSignal(go_back);"));
  CHECK(Has(update, "/* Feature Removed") && Has(update, "GameLobbySetDefaultState();"));
  CHECK(Count(update, "{") == Count(update, "}"));
  const std::string help = ScriptBody(patch->xml, "GameLobbyUpdateHelpText");
  CHECK(!Has(help, "tid_glGamertagSlot01") && Count(help, "UIText_SetString_TextID(selectionHelpText, tid_blank);") == 2);
  CHECK(Has(help, "UIText_SetString_TextID(screenHelpText, tid_GameLobbyHelp);"));
  // Other screens keep their own gamer card.
  CHECK(Has(ScriptBody(patch->xml, "LeaderboardUpdate"), "ViewGamercard(result);"));
  CHECK(!PatchLobbyScripts(patch->xml));
}

void TestGameLobbyEditsApplyOnlyToTheShippedLayout() {
  const auto other = PatchLobbyScripts(LobbyScripts(false));
  CHECK(other && !other->gamer_card && other->players_list && other->slot_help);
  if (other) CHECK(Has(ScriptBody(other->xml, "GameLobbyUpdate"), "else if (IsNewlyPressedPF(BUTTON4, 0))"));
  CHECK(!PatchLobbyScripts("<?xml version=\"1.0\"?>\n<scripts>\n\t<script name=\"Other\">\n\t</script>\n</scripts>\n"));
  CHECK(!PatchScreenSet(LobbyScripts()));
}

void TestGameLobbyScriptsHookAndTelemetry() {
  const std::string menu = ReadSource("online_menu_hook.cpp");
  CHECK(Has(menu, "StartsLikeScripts(guest_text)") && Has(menu, "ssf2t::PatchLobbyScripts(guest_text, std::string_view(G::kName) == \"tu023\")"));
  CHECK(Has(menu, "game_lobby actions removed gamer_card={} players_list={} slot_help={}"));
  CHECK(Has(menu, "post_fight game_lobby {}"));
  CHECK(Has(menu, "ssf2t::kGameLobbyScreen"));
  CHECK(ScreenNameHash(kGameLobbyScreen) == ScreenNameHash("GAMELOBBY"));
}


// The ranked zone: Ranked Match enters the online zone as 2, Player Match as 1; the game's flow is otherwise untouched.
void TestMultiplayerFlowSeparatesRankedFromPlayerMatch() {
  const std::string flow =
      "<?xml version=\"1.0\"?>\n<FSM name=\"multiplayer_game_fsm\">\n<state name=\"ranked\">\n"
      "  SetInOnlineZone(1);\n  GameFlowPush(ranked_match_fsm);\n</state>\n<state name=\"player\">\n"
      "  SetInOnlineZone(1);\n  GameFlowPush(player_match_fsm);\n</state>\n</FSM>\n";
  const auto patched = PatchMultiplayerFlow(flow);
  CHECK(patched.has_value());
  if (!patched) return;
  CHECK(Has(*patched, "SetInOnlineZone(2);\n  GameFlowPush(ranked_match_fsm);"));
  CHECK(Has(*patched, "SetInOnlineZone(1);\n  GameFlowPush(player_match_fsm);"));
  CHECK(Count(*patched, "SetInOnlineZone(") == 2 && patched->size() == flow.size());
  CHECK(!PatchMultiplayerFlow(*patched));                         // patched once
  CHECK(!PatchMultiplayerFlow("<scripts></scripts>"));            // other documents
  CHECK(!PatchMultiplayerFlow("<FSM name=\"other_fsm\">GameFlowPush(ranked_match_fsm);</FSM>"));
}

void TestLadderReplyAndRequests() {
  CHECK(LadderRequestFrom(1, 8) == "top 1 8" && LadderRequestFrom(5, 500) == "top 5 100");
  CHECK(LadderRequestAround(8) == "around 8" && LadderRequestSelf() == "self");
  const auto page = ParseLadderReply("42|1 1530 20 5 0 Alice|2 1500 12 12 1 Bob Two|9 990 1 30 0 Zed");
  CHECK(page && page->total == 42 && page->rows.size() == 3);
  if (!page) return;
  CHECK(page->rows[0].rank == 1 && page->rows[0].rating == 1530 && page->rows[0].wins == 20 && page->rows[0].losses == 5);
  CHECK(!page->rows[0].me && page->rows[1].me && page->rows[1].name == "Bob Two" && page->rows[2].rank == 9);
  const auto empty = ParseLadderReply("0");
  CHECK(empty && empty->total == 0 && empty->rows.empty());
  for (const char* bad : {"", "error", "x|1 2 3 4 0 A", "5|1 2 3 4 A", "5|0 2 3 4 0 A", "5|1 2 3 4 2 A", "5|1 2 3 4 0 ", "5|1 2 3"}) {
    CHECK(!ParseLadderReply(bad));
  }
  CHECK(ParseLadderReply("3|1 1500 0 0 0 A very long name indeed")->rows[0].name == "A very long nam");
}

std::vector<uint8_t> SpecBytes(const std::vector<StatsSpec>& specs) {
  std::vector<uint8_t> bytes(specs.size() * kStatsSpecBytes, 0);
  for (size_t i = 0; i < specs.size(); ++i) {
    uint8_t* spec = bytes.data() + i * kStatsSpecBytes;
    StoreBE32(spec, 0, specs[i].view);
    StoreBE32(spec, 4, uint32_t(specs[i].columns.size()));
    for (size_t c = 0; c < specs[i].columns.size(); ++c) StoreBE16(spec, 8 + uint32_t(c) * 2, specs[i].columns[c]);
  }
  return bytes;
}

// What the Leaderboard screen reads: one view per spec, a row per player, a column per requested stat.
void TestStatsResultsLayout() {
  const std::vector<StatsSpec> specs = {{kStatsViewRebalAllTime, {kStatsColumnWins, kStatsColumnLosses}}, {6, {1}}};
  const std::vector<uint8_t> raw = SpecBytes(specs);
  const auto read = ReadStatsSpecs(raw.data(), 2);
  CHECK(read && read->size() == 2 && (*read)[0].view == 4 && (*read)[0].columns.size() == 2 && (*read)[1].columns.size() == 1);
  CHECK(!ReadStatsSpecs(raw.data(), 0) && !ReadStatsSpecs(raw.data(), 17));
  std::vector<uint8_t> wide(kStatsSpecBytes, 0);
  StoreBE32(wide.data(), 4, 65);
  CHECK(!ReadStatsSpecs(wide.data(), 1));
  CHECK(LadderView(2) && LadderView(4) && !LadderView(1) && !LadderView(6));

  LadderPage page;
  page.total = 77;
  page.rows = {{0, 3, 1480, 10, 4, "Alice", false}, {0, 4, 1470, 7, 7, "Bob", true}};
  const std::vector<StatsView> views = {{specs[0], page}, {specs[1], {}}};
  const uint32_t address = 0x70001000;
  CHECK(PackedStatsBytes(views) < StatsResultsBytes(specs, 2));
  CHECK(StatsResultsBytes(specs, 2) == 8 + 2 * 16 + 2 * (48 + 2 * 24) + 2 * (48 + 24));
  std::vector<uint8_t> out(StatsResultsBytes(specs, 2), 0xCC);
  PackStatsResults(out.data(), address, views);
  CHECK(LoadBE32(out.data(), 0) == 2 && LoadBE32(out.data(), 4) == address + 8);
  const uint8_t* first = out.data() + 8;
  CHECK(LoadBE32(first, 0) == 4 && LoadBE32(first, 4) == 77 && LoadBE32(first, 8) == 2);
  const uint32_t rows_at = LoadBE32(first, 12) - address;
  CHECK(rows_at == 8 + 2 * 16);
  const uint8_t* row = out.data() + rows_at;
  CHECK(LoadBE32(row, 8) == 3 && LoadBE64(row, 16) == 1480 && std::memcmp(row + 24, "Alice", 6) == 0);
  CHECK(LoadBE32(row, 40) == 2);
  const uint8_t* wins = out.data() + (LoadBE32(row, 44) - address);
  CHECK(LoadBE16(wins, 0) == kStatsColumnWins && wins[8] == 2 && LoadBE64(wins, 16) == 10);
  CHECK(LoadBE16(wins + 24, 0) == kStatsColumnLosses && LoadBE64(wins + 24, 16) == 4);
  const uint8_t* second_row = out.data() + rows_at + 48;
  CHECK(LoadBE32(second_row, 8) == 4 && std::memcmp(second_row + 24, "Bob", 4) == 0);
  CHECK(LoadBE64(out.data() + (LoadBE32(second_row, 44) - address), 16) == 7);
  // A view of a board without ladder data holds no rows and no pointer.
  const uint8_t* none = out.data() + 8 + 16;
  CHECK(LoadBE32(none, 0) == 6 && LoadBE32(none, 8) == 0 && LoadBE32(none, 12) == 0);
}

// The ladder itself reads the game's own stats calls; the hooks cover both images and answer from the bridge only when
// the player is signed in to Epic.
void TestStatsHooksAndSessionCalls() {
  const std::string menu = ReadSource("online_menu_hook.cpp");
  for (const char* hook : {"base013_sub_839C3570", "base013_sub_839C3650", "base013_sub_839C36B0", "tu023_sub_839C3CD0",
                           "tu023_sub_839C3DB0", "tu023_sub_839C3E10"}) {
    CHECK(Has(menu, std::string("REX_HOOK_RAW(") + hook + ")") && Has(menu, std::string("REX_EXTERN(__imp__") + hook));
  }
  CHECK(Has(menu, "!player.signed_in") && Has(menu, "\"leaderboard-ask\"") && Has(menu, "\"leaderboard-data\""));
  CHECK(Has(menu, "ssf2t::PatchMultiplayerFlow(guest_text, TournamentMenu())"));
  const std::string hook = ReadSource("player_match_hook.cpp");
  CHECK(Has(hook, "ranked = ctx.r3.u32 == ssf2t::kRankedZone") && !Has(hook, "if (entering && std::string_view(G::kName) == \"base013\")"));
  CHECK(Has(hook, "static void SessionArbitration(") && Has(hook, "static void SessionWriteStats("));
  // The fight's result reaches the bridge for a Ranked lobby chosen from the menu, not only with the test switch.
  CHECK(Has(ReadSource("netplay_hook.cpp"), "!tournament_fight_ && ((ranked && *ranked == '1') || ssf2t::EosRankedMenuDirectory())"));
}

// A closer rating always lists first, whatever the ping: the tier travels in the room's advertisement.
void TestRankedOrderKeepsTheSkillTier() {
  const std::string protocol = ReadSource("online/protocol.cpp");
  CHECK(Has(protocol, "if (a.tier != b.tier) return a.tier < b.tier;"));
  CHECK(Has(protocol, "ad.tier = std::max("));
  CHECK(Has(ReadSource("online/protocol.h"), "int tier = 0;"));
  const std::string bridge = ReadFile(std::filesystem::path(SSF2T_SOURCE_DIR) / "tools" / "eos-p2p-bridge.cpp");
  CHECK(Has(bridge, "\\\"tier\\\":") && Has(bridge, "RatingTier(LobbyElo(r.details))"));
}

void TestNativeSpectatorTransitions() {
  const std::string xml = R"xml(<FSM name="player_match_fsm">
<State name="player_match_fsm_GameLobby_control_i000">
<Transition dst="player_match_fsm_GameLobby_outro_i000"><signal>if (GetGameStarted()) { return 1; } return 0;</signal><action>LeaveScreen();</action></Transition>
</State>
<State name="player_match_fsm_in_game_i000">
<Transition dst="player_match_fsm_GameStarted_i000"><signal>game_finished_error</signal><action>ExitScreen();</action></Transition>
</State>
</FSM>)xml";
  const auto patched = PatchPlayerMatchSpectatorFlow(xml);
  CHECK(patched);
  if (!patched) return;
  CHECK(Has(*patched, "GetIsReady(67);</signal><action>LeaveScreen();"));
  CHECK(Has(*patched, "GetIsReady(68);</signal><action>ExitScreen();"));
  CHECK(Has(*patched, "if (GetGameStarted()) { if (GetIsReady(69)) { return 1; } } return 0;"));
  CHECK(Has(*patched, "game_finished_error"));
  CHECK(!Has(*patched, "_Viewer"));
  CHECK(!PatchPlayerMatchSpectatorFlow(*patched));
  CHECK(!PatchPlayerMatchSpectatorFlow(xml.substr(0, xml.find("game_finished_error"))));
}

}  // namespace

int main() {
  TestNativeSpectatorTransitions();
  TestMultiplayerKeepsRankedWithoutTournament();
  TestTournamentIsGone();
  TestOnlineMatchKeepsCustomMatch();
  TestOtherScreensStayAuthored();
  TestCreateMatchHasNoLobbySize();
  TestPatchIsAllOrNothingPerScreen();
  TestMenusKeepTheirLeaderboardsRow();
  TestLeaderboardSelectKeepsTheRankedLadder();
  TestLeaderboardPatchIsAllOrNothingPerScreen();
  TestLeaderboardInfrastructureIsKept();
  TestHelpLinesFollowTheRows();
  TestHooksCoverBothImages();
  TestGateHookUsesTheProvenConvention();
  TestTelemetryNamesTheGate();
  TestGameLobbyKeepsOnlyWorkingActions();
  TestGameLobbyEditsApplyOnlyToTheShippedLayout();
  TestGameLobbyScriptsHookAndTelemetry();
  TestMultiplayerFlowSeparatesRankedFromPlayerMatch();
  TestLadderReplyAndRequests();
  TestStatsResultsLayout();
  TestStatsHooksAndSessionCalls();
  TestRankedOrderKeepsTheSkillTier();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
