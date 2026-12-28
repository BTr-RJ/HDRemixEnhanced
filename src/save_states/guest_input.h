#pragma once

#include "guest_memory.h"
#include "save_states/input_journal.h"

namespace ssf2t::save_states {

// Read/write only decoded controls. These addresses belong to the verified
// running image; none are obtained from, or written to, a save-state archive.
struct InputAddresses {
  uint32_t table, history, work_pointer, ui_held, ui_pressed;
};
inline constexpr InputAddresses kTu023Inputs{0x83CD6808, 0x83C19FC0, 0x83CD57F4, 0x83C134A0, 0x83C134A8};
inline constexpr uint32_t kPadStride = 156;

inline bool InputWork(const uint8_t* base, const InputAddresses& a, uint32_t& work) {
  work = LoadBE32(base, a.work_pointer);
  return work >= 0x10000 && work <= 0xffff0000;
}

inline bool CaptureInput(const uint8_t* base, FrameInput& out, const InputAddresses& a = kTu023Inputs) {
  uint32_t work;
  if (!InputWork(base, a, work)) return false;
  FrameInput input{};
  for (uint32_t pad = 0; pad < 4; ++pad)
    for (uint32_t field = 0; field < 8; ++field)
      input[pad * 8 + field] = LoadBE32(base, a.table + pad * kPadStride + kPadFields[field]);
  for (uint32_t field = 0; field < 32; ++field)
    input[32 + field] = LoadBE16(base, a.history + field * 2);
  const auto* decoded = GuestHost(base, work + 128);
  input[64] = decoded[0]; input[65] = decoded[1];
  for (uint32_t field = 0; field < 4; ++field)
    input[66 + field] = LoadBE16(decoded, 8 + field * 2);
  input[70] = LoadBE32(base, a.ui_held); input[71] = LoadBE32(base, a.ui_pressed);
  if (!ValidInput(input)) return false;
  out = input;
  return true;
}

inline bool ApplyInput(uint8_t* base, const FrameInput& input, const InputAddresses& a = kTu023Inputs) {
  uint32_t work;
  if (!ValidInput(input) || !InputWork(base, a, work)) return false;
  for (uint32_t pad = 0; pad < 4; ++pad)
    for (uint32_t field = 0; field < 8; ++field)
      StoreBE32(base, a.table + pad * kPadStride + kPadFields[field], input[pad * 8 + field]);
  for (uint32_t field = 0; field < 32; ++field)
    StoreBE16(base, a.history + field * 2, uint16_t(input[32 + field]));
  auto* decoded = GuestHost(base, work + 128);
  decoded[0] = uint8_t(input[64]); decoded[1] = uint8_t(input[65]);
  for (uint32_t field = 0; field < 4; ++field)
    StoreBE16(decoded, 8 + field * 2, uint16_t(input[66 + field]));
  StoreBE32(base, a.ui_held, input[70]); StoreBE32(base, a.ui_pressed, input[71]);
  return true;
}
}  // namespace ssf2t::save_states
