#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssf2t {

struct ScreenSetPatch {
  std::string xml;
  bool multiplayer = false;   // Multiplayer lists Local Match, Ranked Match and Player Match (no Tournament row)
  bool create_match = false;  // Create Player Match has no Private Slots or Number of Players row
  bool leaderboard_select = false;          // Leaderboard Select offers the one Ranked ladder
  bool leaderboard_select_in_game = false;  // the same from the Pause Menu
};

// Edits the UIScreenSet document before the guest parses it. A screen whose layout differs from the one these edits
// were made for is left whole. Nothing is returned when `xml` is not the screen set or neither screen changed.
std::optional<ScreenSetPatch> PatchScreenSet(std::string_view xml, bool tournament = false);

struct LobbyScriptsPatch {
  std::string xml;
  bool gamer_card = false;    // Y no longer opens the Guide gamer card (XamShowGamerCardUIForXUID)
  bool players_list = false;  // LB no longer opens the Guide players list (XamShowPlayersUI)
  bool slot_help = false;     // no "Select Slot / View Gamer Card" line: a selected slot has nothing left to do
};

// Edits the Game Lobby's script document. Nothing is returned when `xml` holds no GameLobbyUpdate script or no edit
// applied; each edit applies only to the layout it was made for.
std::optional<LobbyScriptsPatch> PatchLobbyScripts(std::string_view xml, bool verify_seats = false);

// The guest's helperTextIDs table: per screen, the help line of each activation-grid row, as big-endian words
// {screen hash, rows, screen text, row text[20]}.
inline constexpr uint32_t kHelpTextEntries = 100;
inline constexpr uint32_t kHelpTextEntryBytes = 92;
inline constexpr uint32_t kHelpTextRows = 20;

// The guest's screen key: CRC-32 of the upper-case name.
uint32_t ScreenNameHash(std::string_view name);

struct HelpTextPatch {
  bool multiplayer = false;
  bool create_match = false;
  bool leaderboard_select = false;
  bool leaderboard_select_in_game = false;
};

// Drops the help lines of the rows PatchScreenSet removes, so each remaining row keeps its own line.
HelpTextPatch PatchHelpText(uint8_t* table, bool tournament = false);

// The help line the guest shows for a whole screen, 0 when the screen has no entry.
uint32_t HelpTextScreenText(const uint8_t* table, std::string_view screen);

inline constexpr char kMultiplayerScreen[] = "MultiplayerGame";
inline constexpr char kPlayerMatchScreen[] = "PlayerMatch";
inline constexpr char kCreatePlayerMatchScreen[] = "CreatePlayerMatch";
inline constexpr char kGameLobbyScreen[] = "gameLobby";
inline constexpr char kLeaderboardSelectScreen[] = "LeaderboardSelect";
inline constexpr char kLeaderboardSelectInGameScreen[] = "LeaderboardSelect_InGame";

// The multiplayer flow's script: Ranked Match enters the online zone as 2, Player Match stays 1, so the game's zone hook
// can tell the two apart (the screens and the matchmaking behind them are the game's own). Nothing is returned when the
// text is not that flow or already patched.
std::optional<std::string> PatchMultiplayerFlow(std::string_view xml, bool tournament = false);
std::optional<std::string> PatchPlayerMatchSpectatorFlow(std::string_view xml);
std::optional<std::string> PatchTournamentFightFlow(std::string_view xml);
inline constexpr uint32_t kRankedZone = 2;
inline constexpr uint32_t kTournamentZone = 3;

// ---- Ranked leaderboard: the game's own Leaderboard screen, fed from Epic ----

// The all-time boards (Classic and Rebalanced) both show the ranked ladder; weekly and Tournament boards have no data.
inline constexpr uint32_t kStatsViewClassicAllTime = 2;
inline constexpr uint32_t kStatsViewRebalAllTime = 4;
constexpr bool LadderView(uint32_t view) { return view == kStatsViewClassicAllTime || view == kStatsViewRebalAllTime; }
inline constexpr uint16_t kStatsColumnWins = 1;
inline constexpr uint16_t kStatsColumnLosses = 2;

// XUSER_STATS_SPEC: view id, column count, 64 column ids; big-endian in guest memory.
inline constexpr uint32_t kStatsSpecBytes = 136;
inline constexpr uint32_t kStatsSpecMaxColumns = 64;
inline constexpr uint32_t kStatsMaxSpecs = 16;
inline constexpr uint32_t kStatsMaxRows = 100;

struct StatsSpec {
  uint32_t view = 0;
  std::vector<uint16_t> columns;
};
std::optional<std::vector<StatsSpec>> ReadStatsSpecs(const uint8_t* specs, uint32_t count);

struct LadderRow {
  uint64_t xuid = 0;
  uint32_t rank = 0;  // 1 is the best
  int64_t rating = 0;
  int64_t wins = 0;
  int64_t losses = 0;
  std::string name;
  bool me = false;  // the signed-in player
};
struct LadderPage {
  uint32_t total = 0;  // players on the ladder
  std::vector<LadderRow> rows;
};

// What the bridge answers a leaderboard request with: "total|rank elo wins losses me name|..." (me is 0 or 1); nothing for
// "error" or anything malformed.
std::optional<LadderPage> ParseLadderReply(std::string_view reply);

// The request the bridge understands: rows from rank `first` (1 based), the rows around the player, or the player's own.
std::string LadderRequestFrom(uint32_t first, uint32_t count);
std::string LadderRequestAround(uint32_t count);
std::string LadderRequestSelf();

struct StatsView {
  StatsSpec spec;
  LadderPage page;
};
// XUSER_STATS_READ_RESULTS with its views, rows and columns, as the game reads it: `address` is where the buffer lives in
// guest memory. `StatsResultsBytes` is the size for `rows` rows in each of `specs`; `PackStatsResults` needs no more.
uint32_t StatsResultsBytes(const std::vector<StatsSpec>& specs, uint32_t rows);
uint32_t PackedStatsBytes(const std::vector<StatsView>& views);
void PackStatsResults(uint8_t* out, uint32_t address, const std::vector<StatsView>& views);

}  // namespace ssf2t
