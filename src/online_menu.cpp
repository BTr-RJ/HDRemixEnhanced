#include "online_menu.h"

#include "online/tournament.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "guest_memory.h"

namespace ssf2t {
namespace {

constexpr size_t npos = std::string::npos;

struct Span {
  size_t begin = 0;
  size_t end = 0;
};

bool Blank(std::string_view text) { return text.find_first_not_of(" \t\r\n") == std::string_view::npos; }

std::string Open(std::string_view tag) { return "<" + std::string(tag) + ">"; }
std::string Close(std::string_view tag) { return "</" + std::string(tag) + ">"; }
std::string NameTag(std::string_view name) { return "<name>" + std::string(name) + "</name>"; }

// The one `tag` element whose first child is <name>`name`</name> and that holds no other `tag`.
std::optional<Span> Element(std::string_view text, std::string_view tag, std::string_view name) {
  const std::string open = Open(tag), close = Close(tag), name_tag = NameTag(name);
  std::optional<Span> found;
  for (size_t at = text.find(name_tag); at != npos; at = text.find(name_tag, at + 1)) {
    const size_t begin = text.rfind(open, at);
    if (begin == npos || !Blank(text.substr(begin + open.size(), at - begin - open.size()))) continue;
    const size_t end = text.find(close, at);
    if (end == npos || text.find(open, at) < end || found) return std::nullopt;
    found = Span{begin, end + close.size()};
  }
  return found;
}

size_t LineStart(const std::string& text, size_t at) {
  while (at > 0 && (text[at - 1] == ' ' || text[at - 1] == '\t')) --at;
  return at;
}

void EraseLines(std::string& text, Span span) {
  const size_t begin = LineStart(text, span.begin);
  size_t end = span.end;
  while (end < text.size() && (text[end] == ' ' || text[end] == '\t' || text[end] == '\r')) ++end;
  if (end < text.size() && text[end] == '\n') ++end;
  text.erase(begin, end - begin);
}

bool Erase(std::string& text, std::string_view tag, std::string_view name) {
  const std::optional<Span> span = Element(text, tag, name);
  if (!span) return false;
  EraseLines(text, *span);
  return true;
}

// Kept rather than erased where a screen script still writes to the element.
bool Hide(std::string& text, std::string_view tag, std::string_view name) {
  const std::optional<Span> span = Element(text, tag, name);
  if (!span) return false;
  const std::string_view element = std::string_view(text).substr(span->begin, span->end - span->begin);
  if (element.find("<visible>") != npos) return false;
  const size_t name_at = text.find(NameTag(name), span->begin);
  size_t after = name_at + NameTag(name).size();
  if (const size_t desc = element.find("</descName>"); desc != npos) after = span->begin + desc + 11;
  const std::string indent = text.substr(LineStart(text, name_at), name_at - LineStart(text, name_at));
  const std::string newline = text.find("\r\n") != npos ? "\r\n" : "\n";
  text.insert(after, newline + indent + "<visible>false</visible>");
  return true;
}

bool ReplaceIn(std::string& text, Span span, std::string_view from, std::string_view to) {
  const size_t at = text.find(from, span.begin);
  if (at == npos || at + from.size() > span.end) return false;
  if (const size_t again = text.find(from, at + 1); again != npos && again + from.size() <= span.end) return false;
  text.replace(at, from.size(), to);
  return true;
}

bool Move(std::string& text, std::string_view tag, std::string_view name, std::string_view from, std::string_view to) {
  const std::optional<Span> span = Element(text, tag, name);
  return span && ReplaceIn(text, *span, from, to);
}

bool ReplaceOnce(std::string& text, std::string_view from, std::string_view to) {
  return ReplaceIn(text, Span{0, text.size()}, from, to);
}

bool EraseAnimEvent(std::string& text, std::string_view anim) {
  const std::string anim_tag = "<anim>" + std::string(anim) + "</anim>";
  const size_t at = text.find(anim_tag);
  if (at == npos || text.find(anim_tag, at + 1) != npos) return false;
  const size_t begin = text.rfind("<animEvent>", at);
  const size_t end = text.find("</animEvent>", at);
  if (begin == npos || end == npos || text.find("</animEvent>", begin) < at) return false;
  EraseLines(text, Span{begin, end + std::string_view("</animEvent>").size()});
  return true;
}

// Omit Tournament when the TU023 bridge is unavailable.
bool PatchMultiplayer(std::string& s) {
  constexpr const char* kRemovedTexts[] = {"TournamentMatch_hilight", "TournamentMatch", "TournamentMatch_Trial"};
  bool ok = Erase(s, "row", "multiplayerItem4") && Erase(s, "UIGraphic", "multiplayerItem4");
  for (const char* name : kRemovedTexts) ok = ok && Erase(s, "UIText", name);
  return ok && EraseAnimEvent(s, "Highlight_PositionAnim_L4");
}

// Only the old Classic Akuma switch is superseded by roster negotiation.
// Keep TU023's own grids, value callbacks, help text and focus order.
bool PatchCreateMatch(std::string& s) {
  if (!Erase(s, "row", "classicakuma_values") || !EraseAnimEvent(s, "Highlight_CreateMatch_L5")) return false;
  for (const char* name : {"ClassicAkuma_hilight", "classicakumavalue_hilight", "ClassicAkuma", "classicakumavalue"})
    if (!Hide(s, "UIText", name)) return false;
  struct Row { const char* label; const char* value; int x; int y; };
  constexpr Row rows[] = {{"Handicap", "handicapvalue", -100, 590}, {"PrivateSlots", "PrivateSlotsvalue", -80, 640},
                          {"NumberofPlayers", "NumberofPlayersvalue", -60, 690}, {"VoiceChat", "VoiceChatvalue", -40, 740}};
  const auto pos = [](int x, int y) { return "<pos>" + std::to_string(x) + " " + std::to_string(y) + " "; };
  int line = 5;
  for (const auto& [label, value, x, y] : rows) {
    for (const char* suffix : {"", "_hilight"}) {
      if (!Move(s, "UIText", std::string(label) + suffix, pos(x, y), pos(x - 20, y - 50)) ||
          !Move(s, "UIText", std::string(value) + suffix, pos(x + 600, y + 5), pos(x + 580, y - 45))) return false;
    }
    const auto anim = [](int n) { return "<anim>Highlight_CreateMatch_L" + std::to_string(n) + "</anim>"; };
    if (!ReplaceOnce(s, anim(line + 1), anim(line))) return false;
    ++line;
  }
  return true;
}

bool PatchCustomMatch(std::string& s) {
  bool ok = Erase(s, "row", "customplayerakuma_grid") && Hide(s, "UIText", "classicakumatext") &&
            Hide(s, "UIText", "akuma_value") && EraseAnimEvent(s, "customplayer_highlight_position4");
  ok = ok && Move(s, "UIText", "handicaptext", "<pos>560 545 ", "<pos>560 490 ") &&
       Move(s, "UIText", "handicap_value", "<pos>1185 545 ", "<pos>1185 490 ") &&
       Move(s, "UIText", "gamespeedtext", "<pos>560 600 ", "<pos>560 545 ") &&
       Move(s, "UIText", "gamespeed_value", "<pos>1185 600 ", "<pos>1185 545 ") &&
       Move(s, "UIText", "voicechat_text", "<pos>560 655 ", "<pos>560 600 ") &&
       Move(s, "UIText", "voice_value", "<pos>1185 655 ", "<pos>1185 600 ") &&
       Move(s, "UIText", "voice_any_value", "<pos>1185 655 ", "<pos>1185 600 ");
  return ok && ReplaceOnce(s, "<anim>customplayer_highlight_position5</anim>", "<anim>customplayer_highlight_position4</anim>") &&
         ReplaceOnce(s, "<anim>customplayer_highlight_position6</anim>", "<anim>customplayer_highlight_position5</anim>") &&
         ReplaceOnce(s, "<anim>customplayer_highlight_position7</anim>", "<anim>customplayer_highlight_position6</anim>");
}

bool PatchNetOptions(std::string& s) {
  return Erase(s, "row", "netoptionsItem5") && Erase(s, "UIGraphic", "netoptionsItem5") &&
         Erase(s, "UIText", "ClassicAkuma_hilight") && Erase(s, "UIText", "ClassicAkuma") &&
         Hide(s, "UIText", "akuma_allowed") && Hide(s, "UIText", "akuma_notallowed") &&
         Move(s, "UIText", "Handicap_hilight", "<pos>0 663 ", "<pos>-30 603 ") &&
         Move(s, "UIText", "Handicap", "<pos>0 663 ", "<pos>-30 603 ") &&
         Move(s, "UIText", "handicap_off", "<pos>600 675 ", "<pos>600 615 ") &&
         Move(s, "UIText", "handicap_on", "<pos>600 675 ", "<pos>600 615 ") &&
         EraseAnimEvent(s, "Highlight_PositionAnim_L5") &&
         ReplaceOnce(s, "<anim>Highlight_PositionAnim_L6</anim>", "<anim>Highlight_PositionAnim_L5</anim>");
}

// Network Smoothing only changed the original network input delay. GGPO uses the negotiated connection profile.
bool PatchGameSettings(std::string& s) {
  return Erase(s, "row", "inputDelay_values") && EraseAnimEvent(s, "Highlight_PositionAnim_R7") &&
         Erase(s, "UIText", "inputDelay_highlight") && Erase(s, "UIText", "inputdelay_text_highlight") &&
         Hide(s, "UIText", "inputDelay") && Hide(s, "UIText", "inputdelay_text_1") &&
         Move(s, "UIText", "inputDelay_Trial", "<textID>Smoothing_L</textID>", "<textID>tid_blank</textID>") &&
         Move(s, "UIText", "inputdelay_text_Trial", "<textID>MED_L</textID>", "<textID>tid_blank</textID>");
}

// The item (activation-grid row) of a Leaderboard Select screen that accepts `signal`.
std::optional<std::string> ItemOfAccept(const std::string& s, std::string_view signal) {
  const std::string call = "GameFlowSignal(" + std::string(signal) + ");";
  const size_t at = s.find(call);
  if (at == npos || s.find(call, at + 1) != npos) return std::nullopt;
  const size_t graphic = s.rfind("<UIGraphic>", at);
  if (graphic == npos) return std::nullopt;
  const size_t open = s.find("<name>", graphic);
  const size_t close = open == npos ? npos : s.find("</name>", open);
  if (close == npos || close > at) return std::nullopt;
  return s.substr(open + 6, close - open - 6);
}

// The animation the highlight group plays for `event`: the texts bind the same event to their own fade animations.
std::optional<std::string> AnimOfEvent(const std::string& s, std::string_view event) {
  constexpr std::string_view kHighlight = "Highlight_PositionAnim_";
  const std::string tag = "<event>" + std::string(event) + "</event>";
  std::optional<std::string> found;
  for (size_t at = s.find(tag); at != npos; at = s.find(tag, at + 1)) {
    const size_t anim = s.rfind("<anim>", at);
    const size_t anim_end = anim == npos ? npos : s.find("</anim>", anim);
    if (anim_end == npos || anim_end > at || s.rfind("<animEvent>", at) > anim) continue;
    std::string name = s.substr(anim + 6, anim_end - anim - 6);
    if (name.compare(0, kHighlight.size(), kHighlight) != 0) continue;
    if (found) return std::nullopt;
    found = std::move(name);
  }
  return found;
}

bool EraseAnimEventOf(std::string& s, std::string_view event) {
  const auto anim = AnimOfEvent(s, event);
  return anim && EraseAnimEvent(s, *anim);
}

// Rows: Rebalanced Weekly, Rebalanced All Time, Classic Weekly, Classic All Time, two Tournament boards. Ranked keeps one
// ladder that every ranked fight feeds, so only one all-time board has data: it keeps its row, moves up to the first
// slot and is named after the mode. Weekly boards need periods Epic does not repeat by itself, and Tournament has no
// implementation yet.
bool PatchLeaderboardSelect(std::string& s, std::string_view first_slot_from, std::string_view first_slot_to) {
  constexpr const char* kDropped[] = {"ClassicWeekly", "ClassicAllTime", "ClassicTour", "RebalWeekly", "RebalTour"};
  const auto slot = AnimOfEvent(s, "activateRebalWeekly");
  const auto kept = AnimOfEvent(s, "activateRebalAllTime");
  if (!slot || !kept) return false;
  bool ok = true;
  for (const char* board : kDropped) {
    const auto item = ItemOfAccept(s, std::string("accept_") + board + "Leaderboard");
    ok = ok && item && Erase(s, "row", *item) && Erase(s, "UIGraphic", *item);
  }
  for (const char* board : kDropped) {
    ok = ok && Erase(s, "UIText", std::string(board) + "_hilight") && Erase(s, "UIText", board);
  }
  for (const char* board : kDropped) ok = ok && EraseAnimEventOf(s, std::string("activate") + board);
  ok = ok && ReplaceOnce(s, "<anim>" + *kept + "</anim>", "<anim>" + *slot + "</anim>");
  for (const char* name : {"RebalAllTime_hilight", "RebalAllTime"}) {
    ok = ok && Move(s, "UIText", name, first_slot_from, first_slot_to) &&
         Move(s, "UIText", name, "<textID>REBAL_ALLTIME</textID>", "<textID>RANKED_MATCH_L</textID>");
  }
  // The first slot starts highlighted (the highlight text opaque, the plain one transparent), as the board it replaces did.
  return ok && Move(s, "UIText", "RebalAllTime_hilight", "<color>1 1 1 0</color>", "<color>1 1 1 1</color>") &&
         Move(s, "UIText", "RebalAllTime", "<color>0.356863 0.337255 0.474510 1</color>",
              "<color>0.356863 0.337255 0.474510 0</color>");
}

bool PatchLeaderboardSelectMenu(std::string& s) { return PatchLeaderboardSelect(s, "<pos>1290 419 ", "<pos>1320 358 "); }
bool PatchLeaderboardSelectInGame(std::string& s) { return PatchLeaderboardSelect(s, "<pos>1300 340 ", "<pos>1300 280 "); }

std::optional<Span> Screen(std::string_view xml, std::string_view screen) {
  constexpr std::string_view kOpen = "<UIScreen>";
  const std::string name_tag = NameTag(screen);
  std::optional<Span> found;
  for (size_t at = xml.find(name_tag); at != npos; at = xml.find(name_tag, at + 1)) {
    const size_t begin = xml.rfind(kOpen, at);
    if (begin == npos || !Blank(xml.substr(begin + kOpen.size(), at - begin - kOpen.size()))) continue;
    const size_t end = xml.find("</UIScreen>", at);
    if (end == npos || found) return std::nullopt;
    found = Span{begin, end};
  }
  return found;
}

bool PatchScreen(std::string& xml, std::string_view screen, bool (*patch)(std::string&)) {
  const std::optional<Span> span = Screen(xml, screen);
  if (!span) return false;
  std::string text = xml.substr(span->begin, span->end - span->begin);
  if (!patch(text)) return false;
  xml.replace(span->begin, span->end - span->begin, text);
  return true;
}

std::optional<Span> ScriptElement(std::string_view xml, std::string_view name) {
  const std::string open = "<script name=\"" + std::string(name) + "\">";
  const size_t begin = xml.find(open);
  if (begin == npos || xml.find(open, begin + 1) != npos) return std::nullopt;
  const size_t end = xml.find("</script>", begin);
  if (end == npos) return std::nullopt;
  return Span{begin, end};
}

// The closing brace matching the one at `open`, skipping /* */ comments.
size_t MatchingBrace(std::string_view text, size_t open, size_t limit) {
  int depth = 0;
  for (size_t at = open; at < limit; ++at) {
    if (text.compare(at, 2, "/*") == 0) {
      const size_t close = text.find("*/", at + 2);
      if (close == npos || close >= limit) return npos;
      at = close + 1;
    } else if (text[at] == '{') {
      ++depth;
    } else if (text[at] == '}' && --depth == 0) {
      return at;
    }
  }
  return npos;
}

// Erases the one `else if (<condition>) { ... }` branch of `script` whose block calls `call`.
bool EraseBranch(std::string& xml, std::string_view script, std::string_view condition, std::string_view call) {
  const std::optional<Span> span = ScriptElement(xml, script);
  if (!span) return false;
  const std::string head = "else if (" + std::string(condition) + ")";
  const size_t at = xml.find(head, span->begin);
  if (at == npos || at > span->end || xml.find(head, at + 1) < span->end) return false;
  const size_t open = xml.find('{', at);
  if (open == npos || !Blank(std::string_view(xml).substr(at + head.size(), open - at - head.size()))) return false;
  const size_t close = MatchingBrace(xml, open, span->end);
  if (close == npos || xml.substr(open, close - open).find(call) == npos) return false;
  EraseLines(xml, Span{at, close + 1});
  return true;
}

bool ReplaceInScript(std::string& xml, std::string_view script, std::string_view from, std::string_view to) {
  const std::optional<Span> span = ScriptElement(xml, script);
  return span && ReplaceIn(xml, *span, from, to);
}

uint8_t* HelpEntry(uint8_t* table, std::string_view screen) {
  const uint32_t hash = ScreenNameHash(screen);
  for (uint32_t i = 0; i < kHelpTextEntries; ++i) {
    uint8_t* entry = table + i * kHelpTextEntryBytes;
    if (LoadBE32(entry, 0) == hash) return entry;
  }
  return nullptr;
}

bool RemoveHelpRow(uint8_t* entry, uint32_t row) {
  const uint32_t rows = LoadBE32(entry, 4);
  if (row >= rows || rows > kHelpTextRows) return false;
  for (uint32_t i = row; i + 1 < rows; ++i) StoreBE32(entry, 12 + 4 * i, LoadBE32(entry, 12 + 4 * (i + 1)));
  StoreBE32(entry, 12 + 4 * (rows - 1), 0);
  StoreBE32(entry, 4, rows - 1);
  return true;
}

}  // namespace

std::optional<ScreenSetPatch> PatchScreenSet(std::string_view xml, bool tournament) {
  const size_t first = xml.find('<');
  if (first == npos || first > 8 || xml.substr(first, 13) != "<UIScreenSet>") return std::nullopt;
  ScreenSetPatch patch;
  patch.xml = std::string(xml);
  patch.multiplayer = !tournament && PatchScreen(patch.xml, kMultiplayerScreen, PatchMultiplayer);
  patch.create_match = PatchScreen(patch.xml, kCreatePlayerMatchScreen, PatchCreateMatch);
  const bool custom_match = PatchScreen(patch.xml, "CustomPlayerMatch", PatchCustomMatch);
  const bool net_options = PatchScreen(patch.xml, "NetOptions", PatchNetOptions);
  const bool game_settings = PatchScreen(patch.xml, "GameSettings", PatchGameSettings);
  patch.leaderboard_select = PatchScreen(patch.xml, kLeaderboardSelectScreen, PatchLeaderboardSelectMenu);
  patch.leaderboard_select_in_game = PatchScreen(patch.xml, kLeaderboardSelectInGameScreen, PatchLeaderboardSelectInGame);
  if (!patch.multiplayer && !patch.create_match && !custom_match && !net_options && !game_settings &&
      !patch.leaderboard_select && !patch.leaderboard_select_in_game) {
    return std::nullopt;
  }
  return patch;
}

std::optional<LobbyScriptsPatch> PatchLobbyScripts(std::string_view xml, bool verify_seats) {
  if (!ScriptElement(xml, "GameLobbyUpdate")) return std::nullopt;
  LobbyScriptsPatch patch;
  patch.xml = std::string(xml);
  patch.gamer_card = EraseBranch(patch.xml, "GameLobbyUpdate", "IsNewlyPressedPF(BUTTON4, 0)", "ViewGamercard(");
  patch.players_list =
      EraseBranch(patch.xml, "GameLobbyUpdate", "IsNewlyPressedPF(LEFT_TRIGGER, 0)", "ShowPlayersUI(");
  patch.slot_help = ReplaceInScript(patch.xml, "GameLobbyUpdateHelpText",
                                    "UIText_SetString_TextID(selectionHelpText, tid_glGamertagSlot01);",
                                    "UIText_SetString_TextID(selectionHelpText, tid_blank);");
  if (!patch.gamer_card && !patch.players_list && !patch.slot_help) return std::nullopt;
  // ToggleReady sends a native start packet immediately, before the FSM
  // evaluates GetGameStarted. Check the new pair before sending that packet.
  if (verify_seats)
    ReplaceInScript(patch.xml, "GameLobbyUpdate", "ToggleReady();", "if (GetIsReady(69)) { ToggleReady(); }");
  return patch;
}

std::optional<std::string> PatchMultiplayerFlow(std::string_view xml, bool tournament) {
  const size_t first = xml.find('<');
  if (first == npos || first > 80 || xml.find("<FSM name=\"multiplayer_game_fsm\">") == npos) return std::nullopt;
  const std::string push = "GameFlowPush(ranked_match_fsm);";
  const size_t at = xml.find(push);
  if (at == npos || xml.find(push, at + 1) != npos) return std::nullopt;
  const std::string zone = "SetInOnlineZone(1);";
  const size_t zone_at = xml.rfind(zone, at);
  if (zone_at == npos || at - zone_at > 80) return std::nullopt;
  std::string out(xml);
  out.replace(zone_at, zone.size(), "SetInOnlineZone(" + std::to_string(kRankedZone) + ");");
  if (tournament) {
    const std::string tournament_push = "GameFlowPush(tournament_match_fsm);";
    const size_t match = out.find(tournament_push);
    if (match == npos || out.find(tournament_push, match + 1) != npos) return std::nullopt;
    const size_t zone_before_tournament = out.rfind(zone, match);
    if (zone_before_tournament == npos || match - zone_before_tournament > 80) return std::nullopt;
    out.replace(match, tournament_push.size(), "GameFlowPush(player_match_fsm);");
    out.replace(zone_before_tournament, zone.size(), "SetInOnlineZone(" + std::to_string(kTournamentZone) + ");");
  }
  return out;
}

// Keep the authored outro, InGame HUD, and the normal return via GameStarted.
// Only the replay owner can raise either signal. No extra screen or state.
std::optional<std::string> PatchPlayerMatchSpectatorFlow(std::string_view xml) {
  if (xml.find("<FSM name=\"player_match_fsm\">") == npos ||
      xml.find("GetIsReady(67)") != npos || xml.find("GetIsReady(68)") != npos) return {};
  std::string result(xml);
  const auto duplicate = [&](const char* from, const char* to, const char* signal, const char* replacement) {
    const auto state = result.find("<State name=\"player_match_fsm_" + std::string(from) + "_i000\">");
    if (state == npos) return false;
    const auto end = result.find("</State>", state);
    const auto at = result.find("<Transition dst=\"player_match_fsm_" + std::string(to) + "_i000\">", state);
    if (end == npos || at >= end) return false;
    const auto close = result.find("</Transition>", at);
    if (close >= end) return false;
    auto transition = result.substr(at, close - at + sizeof("</Transition>") - 1);
    const auto pos = transition.find(signal);
    if (pos == npos || pos >= transition.find("</signal>") || transition.find("<signal>") >= pos) return false;
    transition.replace(pos, std::string_view(signal).size(), replacement);
    result.insert(result.find("<Transition ", state), transition + "\n");
    return true;
  };
  if (!duplicate("GameLobby_control", "GameLobby_outro", "if (GetGameStarted()) { return 1; } return 0;", "GetIsReady(67);") ||
      !duplicate("in_game", "GameStarted", "game_finished_error", "GetIsReady(68);")) return {};
  // A second press on leaving Results may start the next match while
  // the previous peer is still active or the new Relay is being probed.
  // Keep pumping the native lobby until the real seats match its display.
  const auto lobby = result.find("<State name=\"player_match_fsm_GameLobby_control_i000\">");
  constexpr std::string_view start = "if (GetGameStarted()) { return 1; } return 0;";
  const auto signal = result.find(start, lobby);
  if (signal == npos || signal >= result.find("</State>", lobby)) return {};
  result.replace(signal, start.size(), "if (GetGameStarted()) { if (GetIsReady(69)) { return 1; } } return 0;");
  return result;
}

std::optional<std::string> PatchTournamentFightFlow(std::string_view xml) {
  const size_t first = xml.find('<');
  if (first == npos || first > 80 || xml.find("<FSM name=\"player_match_fsm\">") == npos) return {};
  std::string result(xml);
  const auto insert = [&](const char* state, const char* destination, int selector, const char* action) {
    const std::string start = "<State name=\"" + std::string(state) + "\">";
    const auto at = result.find(start);
    if (at == npos || result.find(start, at + 1) != npos) return false;
    const auto next = result.find("<Transition ", at);
    const auto end = result.find("</State>", at);
    if (next == npos || end == npos || next >= end) return false;
    result.insert(next, "<Transition dst=\"" + std::string(destination) + "\"><signal>GetIsReady(" +
                         std::to_string(selector) + ");</signal><action>" + action + "</action></Transition>\n\t\t");
    return true;
  };
  if (!insert("player_match_fsm_PlayerMatch_control_i000", "player_match_fsm_Create_Player_Match_i000",
              tournament::kOpenFightSettings, "GeneralScreenAccept();") ||
      !insert("player_match_fsm_CreatePlayerMatch_control_i000", "player_match_fsm_CreatingGame_i000",
              tournament::kCreateFight, "CreateLobby(false); GeneralScreenAccept(); UIEvent_SendToAllScreens(CreatePlayerMatch_outro);") ||
      !insert("player_match_fsm_GameLobby_control_i000", "player_match_fsm_In_Lobby_Check_i000",
              tournament::kReturnToBracket, "UIEvent_SendToAllScreens(exit_ingame); SetHelperBarVisible(1); UIActivationGrid_SetEnabled(1); LeaveLobby();"))
    return {};
  return result;
}

std::optional<std::vector<StatsSpec>> ReadStatsSpecs(const uint8_t* specs, uint32_t count) {
  if (!specs || !count || count > kStatsMaxSpecs) return std::nullopt;
  std::vector<StatsSpec> out;
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t* spec = specs + i * kStatsSpecBytes;
    StatsSpec read;
    read.view = LoadBE32(spec, 0);
    const uint32_t columns = LoadBE32(spec, 4);
    if (columns > kStatsSpecMaxColumns) return std::nullopt;
    for (uint32_t c = 0; c < columns; ++c) read.columns.push_back(LoadBE16(spec, 8 + c * 2));
    out.push_back(std::move(read));
  }
  return out;
}

std::optional<LadderPage> ParseLadderReply(std::string_view reply) {
  LadderPage page;
  size_t at = reply.find('|');
  const std::string_view total = reply.substr(0, at);
  if (total.empty() || total.find_first_not_of("0123456789") != npos || total.size() > 9) return std::nullopt;
  page.total = uint32_t(std::stoul(std::string(total)));
  while (at != npos) {
    const size_t begin = at + 1;
    at = reply.find('|', begin);
    std::string_view line = reply.substr(begin, at == npos ? npos : at - begin);
    uint64_t numbers[5] = {};
    for (uint64_t& number : numbers) {
      const size_t space = line.find(' ');
      const std::string_view word = line.substr(0, space);
      if (space == npos || word.empty() || word.size() > 12 || word.find_first_not_of("0123456789") != npos) {
        return std::nullopt;
      }
      number = std::stoull(std::string(word));
      line.remove_prefix(space + 1);
    }
    if (numbers[0] == 0 || numbers[4] > 1 || line.empty()) return std::nullopt;
    LadderRow row;
    row.rank = uint32_t(numbers[0]);
    row.rating = int64_t(numbers[1]);
    row.wins = int64_t(numbers[2]);
    row.losses = int64_t(numbers[3]);
    row.me = numbers[4] == 1;
    row.name = std::string(line.substr(0, 15));
    page.rows.push_back(std::move(row));
  }
  return page;
}

std::string LadderRequestFrom(uint32_t first, uint32_t count) {
  return "top " + std::to_string(first) + " " + std::to_string(std::min(count, kStatsMaxRows));
}
std::string LadderRequestAround(uint32_t count) { return "around " + std::to_string(std::min(count, kStatsMaxRows)); }
std::string LadderRequestSelf() { return "self"; }

namespace {
constexpr uint32_t kStatsResultsHeader = 8, kStatsViewBytes = 16, kStatsRowBytes = 48, kStatsColumnBytes = 24;
}  // namespace

uint32_t StatsResultsBytes(const std::vector<StatsSpec>& specs, uint32_t rows) {
  uint32_t bytes = kStatsResultsHeader + uint32_t(specs.size()) * kStatsViewBytes;
  for (const StatsSpec& spec : specs) bytes += rows * (kStatsRowBytes + uint32_t(spec.columns.size()) * kStatsColumnBytes);
  return bytes;
}

uint32_t PackedStatsBytes(const std::vector<StatsView>& views) {
  uint32_t bytes = kStatsResultsHeader + uint32_t(views.size()) * kStatsViewBytes;
  for (const StatsView& view : views) {
    bytes += uint32_t(view.page.rows.size()) * (kStatsRowBytes + uint32_t(view.spec.columns.size()) * kStatsColumnBytes);
  }
  return bytes;
}

void PackStatsResults(uint8_t* out, uint32_t address, const std::vector<StatsView>& views) {
  std::memset(out, 0, PackedStatsBytes(views));
  StoreBE32(out, 0, uint32_t(views.size()));
  StoreBE32(out, 4, views.empty() ? 0 : address + kStatsResultsHeader);
  uint32_t at = kStatsResultsHeader + uint32_t(views.size()) * kStatsViewBytes;
  for (size_t v = 0; v < views.size(); ++v) {
    const StatsView& view = views[v];
    uint8_t* header = out + kStatsResultsHeader + v * kStatsViewBytes;
    const uint32_t rows_at = at;
    StoreBE32(header, 0, view.spec.view);
    StoreBE32(header, 4, view.page.total);
    StoreBE32(header, 8, uint32_t(view.page.rows.size()));
    StoreBE32(header, 12, view.page.rows.empty() ? 0 : address + rows_at);
    at += uint32_t(view.page.rows.size()) * kStatsRowBytes;
    for (size_t r = 0; r < view.page.rows.size(); ++r) {
      const LadderRow& row = view.page.rows[r];
      uint8_t* entry = out + rows_at + r * kStatsRowBytes;
      StoreBE64(entry, 0, row.xuid);
      StoreBE32(entry, 8, row.rank);
      StoreBE64(entry, 16, uint64_t(row.rating));
      std::memcpy(entry + 24, row.name.data(), std::min<size_t>(row.name.size(), 15));
      StoreBE32(entry, 40, uint32_t(view.spec.columns.size()));
      StoreBE32(entry, 44, view.spec.columns.empty() ? 0 : address + at);
      for (const uint16_t id : view.spec.columns) {
        uint8_t* column = out + at;
        at += kStatsColumnBytes;
        StoreBE16(column, 0, id);
        column[8] = 2;  // XUSER_DATA_TYPE_INT64
        const int64_t value = id == kStatsColumnWins ? row.wins : id == kStatsColumnLosses ? row.losses : 0;
        StoreBE64(column, 16, uint64_t(value));
      }
    }
  }
}

uint32_t ScreenNameHash(std::string_view name) {
  uint32_t crc = 0xFFFFFFFFu;
  for (const char c : name) {
    crc ^= static_cast<uint8_t>(std::toupper(static_cast<unsigned char>(c)));
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

// Keeps only row 1 (the all-time board) of a Leaderboard Select help entry: the table holds the game's own text handles,
// so the row keeps its own.
bool KeepLadderHelpRow(uint8_t* entry) {
  if (!entry || LoadBE32(entry, 4) != 6) return false;
  for (const uint32_t row : {5u, 4u, 3u, 2u, 0u}) {
    if (!RemoveHelpRow(entry, row)) return false;
  }
  return true;
}

HelpTextPatch PatchHelpText(uint8_t* table, bool tournament) {
  HelpTextPatch patch;
  if (uint8_t* entry = HelpEntry(table, kMultiplayerScreen); !tournament && entry && LoadBE32(entry, 4) == 4) {
    patch.multiplayer = RemoveHelpRow(entry, 3);
  }
  if (uint8_t* entry = HelpEntry(table, kCreatePlayerMatchScreen); entry && LoadBE32(entry, 4) == 9) {
    patch.create_match = RemoveHelpRow(entry, 4);
  }
  if (uint8_t* entry = HelpEntry(table, "CustomPlayerMatch"); entry && LoadBE32(entry, 4) == 7)
    RemoveHelpRow(entry, 3);
  if (uint8_t* entry = HelpEntry(table, "NetOptions"); entry && LoadBE32(entry, 4) == 6)
    RemoveHelpRow(entry, 4);
  if (uint8_t* entry = HelpEntry(table, "GameSettings"); entry && LoadBE32(entry, 4) == 7)
    RemoveHelpRow(entry, 6);
  patch.leaderboard_select = KeepLadderHelpRow(HelpEntry(table, kLeaderboardSelectScreen));
  patch.leaderboard_select_in_game = KeepLadderHelpRow(HelpEntry(table, kLeaderboardSelectInGameScreen));
  return patch;
}

uint32_t HelpTextScreenText(const uint8_t* table, std::string_view screen) {
  const uint8_t* entry = HelpEntry(const_cast<uint8_t*>(table), screen);
  return entry ? LoadBE32(entry, 8) : 0;
}

}  // namespace ssf2t
