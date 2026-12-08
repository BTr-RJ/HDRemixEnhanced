#pragma once

#include <filesystem>

namespace ssf2t::character {

// The native renderer submits the cursor from a sprite draw scoped to the guest render thread.
extern thread_local float g_roster_cursor_scale;

void SetRosterCellDirectories(const std::filesystem::path& packages, const std::filesystem::path& game);

}  // namespace ssf2t::character
