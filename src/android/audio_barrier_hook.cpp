// TU023 XACT worker rendezvous. Keep the translated flag protocol and PPC
// register effects intact; only replace the empty db16cyc spin hint on Android.
// A bounded host sleep prevents two runnable mixer workers from monopolizing
// the same CPU until its scheduler quantum expires. No guest clock changes.
#include <chrono>
#include <rex/hook.h>
#include <rex/thread.h>
#include "title_update_image.h"
#include "guest_memory.h"
#include <bit>

#if defined(__ANDROID__) && SSF2T_TITLE_UPDATE_IMAGE
namespace {
uint8_t AudioLoad8(const uint8_t* base, uint32_t address) {
  return *reinterpret_cast<const volatile uint8_t*>(ssf2t::GuestHost(base, address));
}
uint32_t AudioLoad32(const uint8_t* base, uint32_t address) {
  return std::byteswap(*reinterpret_cast<const volatile uint32_t*>(ssf2t::GuestHost(base, address)));
}
uint64_t AudioLoad64(const uint8_t* base, uint32_t address) {
  return std::byteswap(*reinterpret_cast<const volatile uint64_t*>(ssf2t::GuestHost(base, address)));
}
void AudioStore8(uint8_t* base, uint32_t address, uint8_t value) {
  *reinterpret_cast<volatile uint8_t*>(ssf2t::GuestHost(base, address)) = value;
}
void AudioStore64(uint8_t* base, uint32_t address, uint64_t value) {
  *reinterpret_cast<volatile uint64_t*>(ssf2t::GuestHost(base, address)) = std::byteswap(value);
}
}  // namespace

REX_HOOK_RAW(tu023_sub_839CBC70) {
	// Preserve the original volatile guest memory accesses.
	uint32_t barrier_spins = 0;
	// lwz r11,304(r3)
	ctx.r11.u64 = AudioLoad32(base, ctx.r3.u32 + 304);
	// cmpwi cr6,r11,0
	ctx.cr6.compare<int32_t>(ctx.r11.s32, 0, ctx.xer);
	// beqlr cr6
	if (ctx.cr6.eq) return;
	// lbz r11,268(r13)
	ctx.r11.u64 = AudioLoad8(base, ctx.r13.u32 + 268);
	// li r10,1
	ctx.r10.s64 = 1;
	// stbx r10,r11,r4
	AudioStore8(base, ctx.r11.u32 + ctx.r4.u32, ctx.r10.u8);
	// li r11,1
	ctx.r11.s64 = 1;
	// lwz r9,328(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 328);
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// bne cr6,0x839cbc9c
	if (!ctx.cr6.eq) goto loc_839CBC9C;
	// li r11,0
	ctx.r11.s64 = 0;
loc_839CBC9C:
	// lwz r9,324(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 324);
	// rldicr r8,r11,56,7
	ctx.r8.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// li r11,1
	ctx.r11.s64 = 1;
	// sradi r10,r8,8
	ctx.xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// bne cr6,0x839cbcb8
	if (!ctx.cr6.eq) goto loc_839CBCB8;
	// li r11,0
	ctx.r11.s64 = 0;
loc_839CBCB8:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,320(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 320);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// sradi r10,r8,8
	ctx.xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x839cbcd8
	if (!ctx.cr6.eq) goto loc_839CBCD8;
	// li r11,0
	ctx.r11.s64 = 0;
loc_839CBCD8:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,316(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 316);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// sradi r10,r8,8
	ctx.xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x839cbcf8
	if (!ctx.cr6.eq) goto loc_839CBCF8;
	// li r11,0
	ctx.r11.s64 = 0;
loc_839CBCF8:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,312(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 312);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// sradi r10,r8,8
	ctx.xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x839cbd18
	if (!ctx.cr6.eq) goto loc_839CBD18;
	// li r11,0
	ctx.r11.s64 = 0;
loc_839CBD18:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,308(r3)
	ctx.r9.u64 = AudioLoad32(base, ctx.r3.u32 + 308);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	ctx.cr6.compare<uint32_t>(ctx.r9.u32, 0, ctx.xer);
	// sradi r9,r8,8
	ctx.xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r9.s64 = ctx.r8.s64 >> 8;
	// li r10,1
	ctx.r10.s64 = 1;
	// bne cr6,0x839cbd38
	if (!ctx.cr6.eq) goto loc_839CBD38;
	// li r10,0
	ctx.r10.s64 = 0;
loc_839CBD38:
	// ld r11,0(r4)
	ctx.r11.u64 = AudioLoad64(base, ctx.r4.u32 + 0);
	// rldicr r10,r10,56,7
	ctx.r10.u64 = __builtin_rotateleft64(ctx.r10.u64, 56) & 0xFF00000000000000;
	// or r10,r10,r9
	ctx.r10.u64 = ctx.r10.u64 | ctx.r9.u64;
	// cmpdi cr6,r11,0
	ctx.cr6.compare<int64_t>(ctx.r11.s64, 0, ctx.xer);
	// beqlr cr6
	if (ctx.cr6.eq) return;
loc_839CBD4C:
	// cmpd cr6,r10,r11
	ctx.cr6.compare<int64_t>(ctx.r10.s64, ctx.r11.s64, ctx.xer);
	// beq cr6,0x839cbd68
	if (ctx.cr6.eq) goto loc_839CBD68;
	// db16cyc: permit the other mixer worker to publish its flag.
	if ((++barrier_spins & 63u) == 0)
		rex::thread::Sleep(std::chrono::microseconds(1)); 
	// ld r11,0(r4)
	ctx.r11.u64 = AudioLoad64(base, ctx.r4.u32 + 0);
	// cmpdi cr6,r11,0
	ctx.cr6.compare<int64_t>(ctx.r11.s64, 0, ctx.xer);
	// bne cr6,0x839cbd4c
	if (!ctx.cr6.eq) goto loc_839CBD4C;
	// blr 
	return;
loc_839CBD68:
	// li r11,0
	ctx.r11.s64 = 0;
	// std r11,0(r4)
	AudioStore64(base, ctx.r4.u32 + 0, ctx.r11.u64);
	// blr 
	return;
}
#endif
