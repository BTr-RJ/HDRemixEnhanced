#pragma once
#include <rex/hook.h>
#include "save_states/archive.h"
namespace ssf2t::save_states {
void PrepareNativeEntry(PPCContext& ctx, uint8_t* base);
bool BeginDirectMatch(PPCContext& ctx, uint8_t* base, const Archive& archive);
}
