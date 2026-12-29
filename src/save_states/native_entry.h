#pragma once
#include <rex/hook.h>
namespace ssf2t::save_states {
void ClearNativeEntry();
void CaptureNativeEntry(PPCContext& ctx, uint8_t* base);
void PrepareNativeEntry(PPCContext& ctx, uint8_t* base);
}
