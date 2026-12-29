#include "save_states/guest_input.h"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
  using namespace ssf2t;
  using namespace ssf2t::save_states;
  const InputAddresses addresses{64, 700, 16, 900, 904};
  constexpr uint32_t work = 0x10000;
  std::vector<uint8_t> memory(0x11000, 0xa5);
  StoreBE32(memory.data(), addresses.work_pointer, work);
  const auto original = memory;
  FrameInput expected{};
  for (size_t i = 0; i < expected.size(); ++i) expected[i] = uint32_t(i + 1);
  for (size_t i = 0; i < 4; ++i) expected[i * 8 + 7] = uint32_t(i);
  expected[64] = 255; expected[65] = 0;
  expected[kStartOwnerField] = 0;  // queried from the native input service separately
  assert(ApplyInput(memory.data(), expected, addresses));
  FrameInput actual{};
  assert(CaptureInput(memory.data(), actual, addresses) && actual == expected);
  std::vector<bool> allowed(memory.size());
  const auto mark = [&](size_t at, size_t length) { for (size_t i = 0; i < length; ++i) allowed[at + i] = true; };
  for (uint32_t pad = 0; pad < 4; ++pad)
    for (auto offset : kPadFields) mark(addresses.table + pad * kPadStride + offset, 4);
  mark(addresses.history, 64); mark(work + 128, 2); mark(work + 136, 8);
  mark(addresses.ui_held, 4); mark(addresses.ui_pressed, 4);
  for (size_t i = 0; i < memory.size(); ++i) if (!allowed[i]) assert(memory[i] == original[i]);
  const auto applied = memory;
  for (uint32_t owner = 0; owner <= 4; ++owner) {
    auto with_owner = expected; with_owner[kStartOwnerField] = owner;
    assert(ApplyInput(memory.data(), with_owner, addresses));
    assert(memory == applied);  // Start ownership is never written into fight work
  }
  auto bad_owner = expected; bad_owner[kStartOwnerField] = 5;
  assert(!ApplyInput(memory.data(), bad_owner, addresses) && memory == applied);
  auto invalid = expected; invalid[7] = 4;
  assert(!ApplyInput(memory.data(), invalid, addresses) && memory == applied);
  StoreBE32(memory.data(), addresses.table + kPadFields[7], 4);
  actual.fill(123);
  assert(!CaptureInput(memory.data(), actual, addresses));
  for (auto value : actual) assert(value == 123);
  for (uint32_t bad_pointer : {0u, 0xffffu, 0xfffffff0u}) {
    StoreBE32(memory.data(), addresses.work_pointer, bad_pointer);
    const auto before = memory;
    assert(!ApplyInput(memory.data(), expected, addresses) && memory == before);
    assert(!CaptureInput(memory.data(), actual, addresses));
  }
  std::cout << "Guest input: exact fields, untouched surrounding state and rejection before mutation passed\n";
}
