#include <algorithm>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xenumerator.h>
#include <rex/system/xtypes.h>

#include "character/character_moves.h"
#include "character/evil_ryu_results.h"
#include "character/ultra_ending.h"
#include "character/ultra_fighters.h"
#include "character/versus_cpu.h"
#include "guest_memory.h"
#include "online/eos_menu_link.h"
#include "online_menu.h"
#include "online_runtime.h"
#include "player_match.h"
#include "player_match_guest.h"
#include "settings.h"
#include "skip_intro.h"
#include "title_update_image.h"

namespace {

using rex::X_RESULT;  // the X_ERROR_* macros name it unqualified
using ssf2t::LoadBE32;
using ssf2t::LoadBE64;
using ssf2t::StoreBE32;

uint8_t* GuestPtr(uint8_t* base, uint32_t address) { return const_cast<uint8_t*>(ssf2t::GuestHost(base, address)); }

// The ranked ladder lives in Epic. The EOS bridge answers one request at a time through the menu mailbox
// ("leaderboard-ask-N" / "leaderboard-data-N"; the reply starts with the number of the request it answers).
class LadderClient {
 public:
  static constexpr auto kTimeout = std::chrono::seconds(25);

  // Nothing is returned when the bridge reports an error or does not answer.
  static std::optional<ssf2t::LadderPage> Ask(const std::string& request) {
    const char* directory = ssf2t::EosRankedMenuDirectory();
    if (!directory) return std::nullopt;
    static std::mutex mutex;
    static unsigned asked = 1, answered = 1;
    std::lock_guard<std::mutex> lock(mutex);
    const ssf2t::online::EosMenuMailbox mailbox(directory);
    const unsigned mine = asked;
    if (!mailbox.Send("leaderboard-ask", request, asked)) return std::nullopt;
    const auto deadline = std::chrono::steady_clock::now() + kTimeout;
    std::string reply;
    while (std::chrono::steady_clock::now() < deadline) {
      if (!mailbox.Take("leaderboard-data", reply, answered)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        continue;
      }
      const std::string prefix = std::to_string(mine) + ":";
      if (reply.compare(0, prefix.size(), prefix) != 0) continue;  // the late answer to an earlier request
      auto page = ssf2t::ParseLadderReply(std::string_view(reply).substr(prefix.size()));
      REXLOG_INFO("ranked leaderboard request='{}' total={} rows={}", request, page ? page->total : 0,
                  page ? page->rows.size() : 0);
      return page;
    }
    REXLOG_WARN("ranked leaderboard request='{}' timed out", request);
    return std::nullopt;
  }
};

struct LocalPlayer {
  bool signed_in = false;
  uint64_t xuid = 0;
};

LocalPlayer CurrentPlayer() {
  LocalPlayer player;
  const ssf2t::online::OnlineProfile profile = ssf2t::Online().Profile();
  player.signed_in = ssf2t::LiveAvailable(true, profile.signed_in) && !profile.friend_code.empty();
  if (player.signed_in) player.xuid = ssf2t::VirtualXuid(profile.friend_code);
  return player;
}

// One XUser stats request, answered from the ladder: `views` holds a page per requested view (a view that is not the
// all-time ranked board is an empty one).
std::optional<std::vector<ssf2t::StatsView>> LadderViews(const std::vector<ssf2t::StatsSpec>& specs,
                                                         const std::string& request, uint64_t local_xuid) {
  std::optional<ssf2t::LadderPage> page;
  std::vector<ssf2t::StatsView> views;
  for (const ssf2t::StatsSpec& spec : specs) {
    ssf2t::StatsView view;
    view.spec = spec;
    if (ssf2t::LadderView(spec.view) && !request.empty()) {
      if (!page && !(page = LadderClient::Ask(request))) return std::nullopt;
      view.page = *page;
      for (ssf2t::LadderRow& row : view.page.rows) {
        row.xuid = row.me ? local_xuid : ssf2t::VirtualXuid("EOS-RANKED-" + row.name + "-" + std::to_string(row.rank));
      }
    }
    views.push_back(std::move(view));
  }
  return views;
}

// The enumerator the game reads a Leaderboard page from: the same handle, XamEnumerate and results layout the Xbox
// service used. The page is fetched when the game asks for it, off the game's thread.
class LadderEnumerator final : public rex::system::XEnumerator {
 public:
  LadderEnumerator(rex::system::KernelState* state, std::vector<ssf2t::StatsSpec> specs, std::string request,
                   uint64_t local_xuid, uint32_t bytes)
      : XEnumerator(state, 1, bytes), specs_(std::move(specs)), request_(std::move(request)), local_xuid_(local_xuid) {}

  uint32_t WriteItems(uint32_t address, uint8_t* data, uint32_t* written) override {
    if (written) *written = 0;
    if (done_) return X_ERROR_NO_MORE_FILES;
    done_ = true;
    const auto views = LadderViews(specs_, request_, local_xuid_);
    if (!views) return X_ERROR_FUNCTION_FAILED;
    ssf2t::PackStatsResults(data, address, *views);
    if (written) *written = 1;
    return X_ERROR_SUCCESS;
  }

 private:
  std::vector<ssf2t::StatsSpec> specs_;
  std::string request_;
  uint64_t local_xuid_;
  bool done_ = false;
};

bool g_multiplayer_patched = false;
bool g_in_multiplayer = false;
bool g_in_game_lobby = false;

bool StartsLikeScreenSet(const char* text) {
  for (int i = 0; i < 8 && text[i]; ++i) {
    if (text[i] == '<') return std::strncmp(text + i, "<UIScreenSet>", 13) == 0;
  }
  return false;
}

// The multiplayer flow opens with the XML declaration, then <FSM name="multiplayer_game_fsm">.
bool StartsLikeFlow(const char* text) {
  constexpr size_t kHead = 160;
  const void* end = std::memchr(text, '\0', kHead);
  const size_t size = end ? size_t(static_cast<const char*>(end) - text) : kHead;
  return std::string_view(text, size).find("<FSM name=\"multiplayer_game_fsm\">") != std::string_view::npos;
}

// A script document opens with the XML declaration, then <scripts>.
bool StartsLikeScripts(const char* text) {
  constexpr size_t kHead = 128;
  const void* end = std::memchr(text, '\0', kHead);
  const size_t size = end ? size_t(static_cast<const char*>(end) - text) : kHead;
  return std::string_view(text, size).find("<scripts>") != std::string_view::npos;
}

bool StartsLikeGameflowFsm(const char* text) {
  const void* end = std::memchr(text, '\0', ssf2t::kGameflowHead);
  const size_t size = end ? size_t(static_cast<const char*>(end) - text) : ssf2t::kGameflowHead;
  return ssf2t::IsGameflowFsmHead(std::string_view(text, size));
}

bool StartsLikePlayerMatchFlow(const char* text) {
  const void* end = std::memchr(text, '\0', ssf2t::kGameflowHead);
  const size_t size = end ? size_t(static_cast<const char*>(end) - text) : ssf2t::kGameflowHead;
  return std::string_view(text, size).find("<FSM name=\"player_match_fsm\">") != std::string_view::npos;
}

bool StartsLikeDescriptors(const char* text) {
  constexpr std::string_view kOpen = "<UIElementDescriptors>";
  return std::strncmp(text, kOpen.data(), kOpen.size()) == 0;
}

void LogMultiplayerItems(const char* guest) {
  const int removed = g_multiplayer_patched ? 0 : 1;
  REXLOG_INFO("multiplayer menu items local=1 ranked=1 online=1 tournament={} guest={}", removed, guest);
}

template <typename G>
struct OnlineMenuHooks {
  static bool TournamentMenu() {
    return std::string_view(G::kName) == "tu023" && ssf2t::EosTournamentMenuDirectory();
  }

  // TiXmlDocument::Parse(this, text, location, encoding). The loader frees `text` right after parsing, so the
  // document holds no pointer into it and a patched copy can be parsed instead. The returned text position is mapped
  // back onto the guest's buffer.
  static void ParseXml(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
    const uint32_t text = ctx.r4.u32;
    const char* guest_text = text ? reinterpret_cast<const char*>(GuestPtr(base, text)) : nullptr;
    if (guest_text && StartsLikeScreenSet(guest_text)) {
      const auto patch = ssf2t::PatchScreenSet(guest_text, TournamentMenu());
      std::string moves_xml = patch ? patch->xml : std::string(guest_text);
      const bool ultra = ssf2t::character::UltraFightersEnabled();
      const bool moves = ultra && ssf2t::character::PatchCharacterMovesScreen(moves_xml);
      const bool results = ultra && ssf2t::character::PatchResultsScreen(moves_xml);
      const bool ending = ultra && ssf2t::character::PatchEndingScreen(moves_xml);
      if (moves || results || ending) {
        REXLOG_INFO("ultra fighter screens patched moves={} results={} ending={} guest={}", moves, results, ending,
                    G::kName);
      }
      if ((!patch && !moves && !results && !ending) || !ParsePatched(ctx, base, original, moves_xml)) {
        REXLOG_INFO("multiplayer menu layout original guest={}", G::kName);
        original(ctx, base);
        return;
      }
      if (!patch) return;
      g_multiplayer_patched = patch->multiplayer;
      LogMultiplayerItems(G::kName);
      REXLOG_INFO("online_match menu items find=1 custom=1 create=1 guest={}", G::kName);
      REXLOG_INFO("create_player_match players control removed={} guest={}", patch->create_match,
                  G::kName);
      REXLOG_INFO("leaderboards menu ladder select={} select_in_game={} guest={}", patch->leaderboard_select,
                  patch->leaderboard_select_in_game, G::kName);
      return;
    }
    if (guest_text && StartsLikeFlow(guest_text)) {
      auto flow = ssf2t::PatchMultiplayerFlow(guest_text, TournamentMenu());
      if (std::string_view(G::kName) == "tu023" && std::getenv("SSF2T_EOS_CASUAL_ROOM_TEST")) {
        if (!flow) flow = std::string(guest_text);
        const auto state = flow->find("<State name=\"multiplayer_game_fsm_MultiplayerGame_control_i000\">");
        const auto at = flow->find("<Transition ", state);
        if (at != std::string::npos && at < flow->find("</State>", state)) {
          // Use the native InGame HUD without entering a third player into
          // the guest multiplayer lobby. Slot 68 only observes completion.
          flow->insert(at, R"xml(<Transition dst="multiplayer_game_fsm_Viewer">
<signal>GetIsReady(67);</signal>
<action>UIEvent_SendToAllScreens(multiplayergame_outro); SetHelperBarVisible(0);</action>
</Transition>
)xml");
          flow->insert(flow->find("</State>", at) + 8, R"xml(
<State name="multiplayer_game_fsm_Viewer">
<entry>SetWorldRender(0); UIScreen_Push(InGame); InitHUD(); UIEvent_SendToAllScreens(enter_ingame);</entry>
<exit>UIEvent_SendToAllScreens(exit_ingame); UIScreen_Pop(); SetHelperBarVisible(1);</exit>
<Transition dst="multiplayer_game_fsm_MultiplayerGame_control_i000"><signal>GetIsReady(68);</signal></Transition>
<Transition dst="multiplayer_game_fsm_Viewer"><signal>UpdateHUD();</signal><guard>return 0;</guard></Transition>
</State>
)xml");
        }
      }
      if (flow && ParsePatched(ctx, base, original, *flow)) {
        REXLOG_INFO("multiplayer flow ranked zone patched guest={}", G::kName);
        return;
      }
    }
    if (guest_text && TournamentMenu() && StartsLikePlayerMatchFlow(guest_text)) {
      if (const auto flow = ssf2t::PatchTournamentFightFlow(guest_text); flow && ParsePatched(ctx, base, original, *flow)) {
        REXLOG_INFO("tournament fight flow patched guest={}", G::kName);
        return;
      }
    }
    if (guest_text && StartsLikeScripts(guest_text)) {
      const auto patch = ssf2t::PatchLobbyScripts(guest_text);
      std::string scripts = patch ? patch->xml : std::string(guest_text);
      const bool ultra = ssf2t::character::UltraFightersEnabled();
      const bool moves = ultra && ssf2t::character::PatchCharacterMovesScripts(scripts);
      const bool results = ultra && ssf2t::character::PatchResultsScripts(scripts);
      const bool lobby_input = ssf2t::character::PatchLobbyCpuScript(scripts);
      const bool lobby_footer = ssf2t::character::PatchLobbyFooterScript(scripts);
      const bool versus_cpu = lobby_input || lobby_footer;
      if ((patch || moves || results || versus_cpu) && ParsePatched(ctx, base, original, scripts)) {
        if (patch) {
          REXLOG_INFO("game_lobby actions removed gamer_card={} players_list={} slot_help={} guest={}",
                      patch->gamer_card, patch->players_list, patch->slot_help, G::kName);
        }
        REXLOG_INFO("scripts patched moves={} results={} versus_cpu={} guest={}", moves, results, versus_cpu,
                    G::kName);
        return;
      }
    }
    if (guest_text && ssf2t::character::UltraFightersEnabled() && StartsLikeDescriptors(guest_text)) {
      std::string descriptors = guest_text;
      const bool grid = ssf2t::character::PatchResultsGrid(descriptors);
      const bool animations = ssf2t::character::PatchResultsAnimations(descriptors);
      const bool ending = ssf2t::character::PatchEndingAnimations(descriptors);
      if ((grid || animations || ending) && ParsePatched(ctx, base, original, descriptors)) {
        REXLOG_INFO("ultra fighter descriptors patched grid={} animations={} ending={} guest={}", grid, animations,
                    ending, G::kName);
        return;
      }
    }
    if (guest_text && REXCVAR_GET(ssf2t_skip_intro) && StartsLikeGameflowFsm(guest_text)) {
      const auto patched = ssf2t::PatchGameflowIntro(guest_text);
      if (patched && ParsePatched(ctx, base, original, *patched)) {
        return;
      }
    }
    original(ctx, base);
  }

  // Parses `xml` in place of the guest's text; the returned text position is mapped back onto the guest's buffer.
  static bool ParsePatched(PPCContext& ctx, uint8_t* base, PPCFunc* original, const std::string& xml) {
    const uint32_t text = ctx.r4.u32;
    const uint32_t original_size = uint32_t(std::strlen(reinterpret_cast<const char*>(GuestPtr(base, text))));
    const uint32_t size = uint32_t(xml.size() + 1);
    const uint32_t copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(size);
    if (!copy) return false;
    std::memcpy(GuestPtr(base, copy), xml.c_str(), size);
    ctx.r4.u64 = copy;
    original(ctx, base);
    const uint32_t end = ctx.r3.u32;
    if (end >= copy && end < copy + size) {
      const uint32_t left = std::min<uint32_t>(copy + size - 1 - end, original_size);
      ctx.r3.u64 = text + original_size - left;
    }
    REX_KERNEL_MEMORY()->SystemHeapFree(copy);
    return true;
  }

  static void LoadHelpText(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
    original(ctx, base);
    const ssf2t::HelpTextPatch patch = ssf2t::PatchHelpText(base + G::kHelpTextTable, TournamentMenu());
    REXLOG_INFO("multiplayer menu help rows multiplayer={} create_player_match={} guest={}", patch.multiplayer,
                patch.create_match, G::kName);
    REXLOG_INFO("leaderboards menu help rows select={} select_in_game={} guest={}", patch.leaderboard_select,
                patch.leaderboard_select_in_game, G::kName);
  }

  // Runs on each help-bar refresh; logs only when the Multiplayer or Game Lobby screen becomes the current one.
  static void ScreenMainText(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
    original(ctx, base);
    const uint32_t multiplayer = ssf2t::HelpTextScreenText(base + G::kHelpTextTable, ssf2t::kMultiplayerScreen);
    const bool in_multiplayer = multiplayer && ctx.r3.u32 == multiplayer;
    if (in_multiplayer && !g_in_multiplayer) {
      REXLOG_INFO("multiplayer menu enter guest={}", G::kName);
      LogMultiplayerItems(G::kName);
    }
    g_in_multiplayer = in_multiplayer;
    const uint32_t lobby = ssf2t::HelpTextScreenText(base + G::kHelpTextTable, ssf2t::kGameLobbyScreen);
    const bool in_lobby = lobby && ctx.r3.u32 == lobby;
    if (in_lobby != g_in_game_lobby) {
      REXLOG_INFO("post_fight game_lobby {} guest={}", in_lobby ? "entered" : "left", G::kName);
    }
    g_in_game_lobby = in_lobby;
  }

  // XUserCreateStatsEnumeratorByRank / ByXuid (title, first rank or pivot XUID, rows, specs count, specs, &bytes,
  // &handle): the same Leaderboard screen as on Xbox LIVE, read from the ranked ladder. Without the Epic sign-in the
  // game's own call runs and fails as it always did here.
  static void StatsEnumerator(PPCContext& ctx, uint8_t* base, PPCFunc* original, bool by_xuid) {
    const LocalPlayer player = CurrentPlayer();
    if (!ssf2t::EosRankedMenuDirectory() || !player.signed_in) {
      original(ctx, base);
      return;
    }
    const uint64_t pivot = ctx.r4.u64;
    const uint32_t rows = ctx.r5.u32, count = ctx.r6.u32, specs_at = ctx.r7.u32, size_at = ctx.r8.u32,
                   handle_at = ctx.r9.u32;
    const auto specs = specs_at ? ssf2t::ReadStatsSpecs(GuestPtr(base, specs_at), count) : std::nullopt;
    if (!specs || !rows || rows > ssf2t::kStatsMaxRows || !size_at || !handle_at) {
      ctx.r3.u64 = 87;  // ERROR_INVALID_PARAMETER
      return;
    }
    // Rows from a rank, or the rows around the player; around anyone else the ladder knows nothing.
    const std::string request = by_xuid ? (pivot == player.xuid ? ssf2t::LadderRequestAround(rows) : std::string())
                                        : ssf2t::LadderRequestFrom(uint32_t(pivot), rows);
    const uint32_t bytes = ssf2t::StatsResultsBytes(*specs, rows);
    auto enumerator = rex::system::object_ref<LadderEnumerator>(
        new LadderEnumerator(REX_KERNEL_STATE(), *specs, request, player.xuid, bytes));
    if (XFAILED(enumerator->Initialize(0, 0xFB, 0xB0023, 0xB0024, 0))) {
      ctx.r3.u64 = X_ERROR_FUNCTION_FAILED;
      return;
    }
    StoreBE32(GuestPtr(base, size_at), 0, bytes);
    StoreBE32(GuestPtr(base, handle_at), 0, enumerator->handle());
    REXLOG_INFO("ranked leaderboard enumerator by_{} pivot={} rows={} views={} bytes={} guest={}",
                by_xuid ? "xuid" : "rank", pivot, rows, specs->size(), bytes, G::kName);
    ctx.r3.u64 = 0;
  }

  // XUserReadStats (title, XUID count, XUIDs, specs count, specs, &bytes, results, overlapped): the player's own row, or
  // the size the results need. Other players' rows are not known by XUID here.
  static void ReadStats(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
    const LocalPlayer player = CurrentPlayer();
    if (!ssf2t::EosRankedMenuDirectory() || !player.signed_in) {
      original(ctx, base);
      return;
    }
    const uint32_t users = ctx.r4.u32, users_at = ctx.r5.u32, count = ctx.r6.u32, specs_at = ctx.r7.u32,
                   size_at = ctx.r8.u32, results_at = ctx.r9.u32, overlapped = ctx.r10.u32;
    const auto specs = specs_at ? ssf2t::ReadStatsSpecs(GuestPtr(base, specs_at), count) : std::nullopt;
    if (!specs || !users || users > ssf2t::kStatsMaxRows || !users_at || !size_at) {
      ctx.r3.u64 = 87;
      return;
    }
    const uint32_t needed = ssf2t::StatsResultsBytes(*specs, users);
    if (!results_at || LoadBE32(GuestPtr(base, size_at), 0) < needed) {
      StoreBE32(GuestPtr(base, size_at), 0, needed);
      ctx.r3.u64 = X_ERROR_INSUFFICIENT_BUFFER;
      return;
    }
    bool me = false;
    for (uint32_t i = 0; i < users; ++i) me = me || LoadBE64(GuestPtr(base, users_at), i * 8) == player.xuid;
    const auto fill = [base, specs = *specs, results_at, me, xuid = player.xuid]() -> uint32_t {
      std::vector<ssf2t::StatsView> views;
      if (me) {
        const auto found = LadderViews(specs, ssf2t::LadderRequestSelf(), xuid);
        if (!found) return X_ERROR_FUNCTION_FAILED;
        views = *found;
      } else {
        for (const ssf2t::StatsSpec& spec : specs) views.push_back({spec, {}});
      }
      ssf2t::PackStatsResults(GuestPtr(base, results_at), results_at, views);
      return X_ERROR_SUCCESS;
    };
    if (overlapped) {
      REX_KERNEL_STATE()->CompleteOverlappedDeferred(fill, overlapped);
      ctx.r3.u64 = X_ERROR_IO_PENDING;
    } else {
      ctx.r3.u64 = fill();
    }
  }
};

static_assert(ssf2t::Base013SkipIntro::kXmlDocumentParse == ssf2t::Base013PlayerMatch::kXmlDocumentParse);
static_assert(ssf2t::TitleUpdate023SkipIntro::kXmlDocumentParse == ssf2t::TitleUpdate023PlayerMatch::kXmlDocumentParse);

using Base = OnlineMenuHooks<ssf2t::Base013PlayerMatch>;
using Update = OnlineMenuHooks<ssf2t::TitleUpdate023PlayerMatch>;

}  // namespace

REX_EXTERN(__imp__base013_sub_82416E80);
REX_EXTERN(__imp__base013_sub_823D4150);
REX_EXTERN(__imp__base013_sub_823D44F8);
REX_EXTERN(__imp__base013_sub_839C3570);
REX_EXTERN(__imp__base013_sub_839C3650);
REX_EXTERN(__imp__base013_sub_839C36B0);
REX_HOOK_RAW(base013_sub_82416E80) { Base::ParseXml(ctx, base, __imp__base013_sub_82416E80); }
REX_HOOK_RAW(base013_sub_823D4150) { Base::LoadHelpText(ctx, base, __imp__base013_sub_823D4150); }
REX_HOOK_RAW(base013_sub_823D44F8) { Base::ScreenMainText(ctx, base, __imp__base013_sub_823D44F8); }
REX_HOOK_RAW(base013_sub_839C3570) { Base::ReadStats(ctx, base, __imp__base013_sub_839C3570); }
REX_HOOK_RAW(base013_sub_839C3650) { Base::StatsEnumerator(ctx, base, __imp__base013_sub_839C3650, false); }
REX_HOOK_RAW(base013_sub_839C36B0) { Base::StatsEnumerator(ctx, base, __imp__base013_sub_839C36B0, true); }

#if SSF2T_TITLE_UPDATE_IMAGE
REX_EXTERN(__imp__tu023_sub_82417548);
REX_EXTERN(__imp__tu023_sub_823D4820);
REX_EXTERN(__imp__tu023_sub_823D4BC8);
REX_EXTERN(__imp__tu023_sub_839C3CD0);
REX_EXTERN(__imp__tu023_sub_839C3DB0);
REX_EXTERN(__imp__tu023_sub_839C3E10);
REX_HOOK_RAW(tu023_sub_82417548) { Update::ParseXml(ctx, base, __imp__tu023_sub_82417548); }
REX_HOOK_RAW(tu023_sub_823D4820) { Update::LoadHelpText(ctx, base, __imp__tu023_sub_823D4820); }
REX_HOOK_RAW(tu023_sub_823D4BC8) { Update::ScreenMainText(ctx, base, __imp__tu023_sub_823D4BC8); }
REX_HOOK_RAW(tu023_sub_839C3CD0) { Update::ReadStats(ctx, base, __imp__tu023_sub_839C3CD0); }
REX_HOOK_RAW(tu023_sub_839C3DB0) { Update::StatsEnumerator(ctx, base, __imp__tu023_sub_839C3DB0, false); }
REX_HOOK_RAW(tu023_sub_839C3E10) { Update::StatsEnumerator(ctx, base, __imp__tu023_sub_839C3E10, true); }
#endif
