#pragma once

// Included by the EOS bridge, after the EOS headers. Ranked keeps its record in Epic's Stats and Leaderboards and nowhere
// else; the rules, the match id and the ledger are in online/ranked.h (docs/ranked.md).
#include <chrono>
#include <string>

#include "online/ranked.h"

namespace rk = ssf2t::online::ranked;

inline std::string PuidText(EOS_ProductUserId user) {
  char value[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
  int32_t size = sizeof(value);
  return EOS_ProductUserId_ToString(user, value, &size) == EOS_EResult::EOS_Success ? value : "";
}

inline int64_t UnixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
