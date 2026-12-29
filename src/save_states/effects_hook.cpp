#include "save_states/effects.h"

#include <rex/hook.h>
#include <rex/system/xio.h>
#include <rex/system/xthread.h>
#include <rex/system/xam/user_profile.h>

// SDK entry points, used directly to avoid calling our import hooks recursively.
namespace rex::kernel::xam {
struct XMSGSTARTIOREQUEST_UNKNOWNARG;
uint32_t XamUserWriteProfileSettings_entry(uint32_t, uint32_t, uint32_t,
    ppc_ptr_t<rex::system::xam::X_USER_PROFILE_SETTING>, ppc_ptr_t<rex::system::XAM_OVERLAPPED>);
uint32_t XMsgInProcessCall_entry(uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t XMsgSystemProcessCall_entry(uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t XMsgStartIORequest_entry(uint32_t, uint32_t, ppc_ptr_t<rex::system::XAM_OVERLAPPED>, uint32_t, uint32_t);
uint32_t XMsgStartIORequestEx_entry(uint32_t, uint32_t, ppc_ptr_t<rex::system::XAM_OVERLAPPED>, uint32_t, uint32_t,
                                  ppc_ptr_t<XMSGSTARTIOREQUEST_UNKNOWNARG>);
}

namespace {
bool Intercept(PPCContext& ctx, ssf2t::save_states::MessageKind kind) {
  using namespace ssf2t::save_states;
  const auto result = InterceptPersistentMessage(g_reconstruction_effects, ctx.r3.u32, ctx.r4.u32, kind,
      kind == MessageKind::kIoRequest ? ctx.r5.u32 : 0, [](uint32_t overlapped) {
        if (overlapped) REX_KERNEL_STATE()->CompleteOverlappedImmediate(overlapped, 0);
        rex::system::XThread::SetLastError(0);
      });
  if (!result) return false;
  ctx.r3.u64 = *result;
  return true;
}
}

REX_HOOK_RAW(__imp__XMsgInProcessCall) {
  if (!Intercept(ctx, ssf2t::save_states::MessageKind::kSynchronous))
    rex::ppc::HostToGuestFunction<rex::kernel::xam::XMsgInProcessCall_entry>(ctx, base);
}
REX_HOOK_RAW(__imp__XMsgSystemProcessCall) {
  if (!Intercept(ctx, ssf2t::save_states::MessageKind::kSystemProcess))
    rex::ppc::HostToGuestFunction<rex::kernel::xam::XMsgSystemProcessCall_entry>(ctx, base);
}
REX_HOOK_RAW(__imp__XMsgStartIORequest) {
  if (!Intercept(ctx, ssf2t::save_states::MessageKind::kIoRequest))
    rex::ppc::HostToGuestFunction<rex::kernel::xam::XMsgStartIORequest_entry>(ctx, base);
}
REX_HOOK_RAW(__imp__XMsgStartIORequestEx) {
  if (!Intercept(ctx, ssf2t::save_states::MessageKind::kIoRequest))
    rex::ppc::HostToGuestFunction<rex::kernel::xam::XMsgStartIORequestEx_entry>(ctx, base);
}

REX_HOOK_RAW(__imp__XamUserWriteProfileSettings) {
  using namespace ssf2t::save_states;
  const auto result = InterceptProfileWrite(g_reconstruction_effects, ctx.r4.u32,
      ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, [](uint32_t overlap, uint32_t status) {
        REX_KERNEL_STATE()->CompleteOverlappedImmediate(overlap, status);
      });
  if (result) ctx.r3.u64 = *result;
  else rex::ppc::HostToGuestFunction<rex::kernel::xam::XamUserWriteProfileSettings_entry>(ctx, base);
}

