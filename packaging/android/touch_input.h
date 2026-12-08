#pragma once

#include <memory>

#include <rex/system/interfaces/input.h>

namespace ssf2t {

std::unique_ptr<rex::system::IInputSystem> CreateAndroidInputSystem(bool tool_mode);

}  // namespace ssf2t
