#pragma once

#include <filesystem>

#include "updater/update_controller.h"

namespace ssf2t {

// Whether RecompLauncher started this program (and so installs its updates).
bool ManagedByRecompLauncher();
trg::update::UpdateConfig MakeUpdateConfig(const std::filesystem::path& install_dir,
                                           const std::filesystem::path& installed_program = {});

}  // namespace ssf2t
