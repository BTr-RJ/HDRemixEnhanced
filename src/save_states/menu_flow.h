#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ssf2t::save_states {

// Local script queries, never network messages. Stock GetIsReady uses seats;
// Enhanced reserves 64..69 for Tournament/spectators. Keep these separate.
enum class MenuQuery : uint32_t {
  kEnterArcade = 80, kRemix, kClassic, kEasy, kNormal, kHard, kExpert, kReturnToMenu
};
using MenuQueryHandler = bool (*)(MenuQuery, const uint8_t*);
inline std::atomic<MenuQueryHandler> g_menu_query_handler{nullptr};

inline std::optional<bool> QueryMenu(uint32_t query, const uint8_t* base) {
  if (query < uint32_t(MenuQuery::kEnterArcade) || query > uint32_t(MenuQuery::kReturnToMenu)) return {};
  const auto handler = g_menu_query_handler.load(std::memory_order_acquire);
  return handler && handler(MenuQuery(query), base);
}

// Duplicate only verified native transitions, retaining their actions, guards,
// HUD setup and asynchronous waits. Missing/ambiguous anchors reject the whole
// document; ordinary input paths are never removed or rewritten.
std::optional<std::string> PatchSaveStateMenuFlow(std::string_view xml);

}  // namespace ssf2t::save_states
