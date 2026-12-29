#include "save_states/input_journal.h"

#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace ssf2t::save_states;
int main(int argc, char** argv) {
  InputWriter writer(1024 * 1024);
  FrameInput frame{};
  std::vector<FrameInput> expected;
  for (unsigned i = 0; i < 2400; ++i) {
    frame[7] = 0; frame[15] = 1; frame[23] = 2; frame[31] = 3;
    frame[1] = i % 120 < 50 ? 0x81 : 0;
    frame[14] = i % 17;
    frame[32 + i % 32] = i & UINT16_MAX;
    frame[64] = i % 4;
    frame[kStartOwnerField] = i % 5;
    frame[0] = UINT32_MAX;
    assert(writer.Append(frame)); expected.push_back(frame);
  }
  assert(writer.frames() == expected.size() && !writer.faulted());
  assert(ValidJournal(writer.bytes(), writer.frames()));
  assert(!ValidJournal(writer.bytes(), writer.frames() - 1));
  assert(!ValidJournal(writer.bytes(), writer.frames() + 1));
  InputReader reader(writer.bytes());
  FrameInput actual{};
  for (const auto& entry : expected) { assert(reader.Next(actual)); assert(actual == entry); }
  assert(reader.done() && !reader.Next(actual));
  auto bad = frame; bad[1] = 0x10000; assert(!writer.Append(bad) && writer.faulted());
  InputWriter short_writer(1);
  assert(short_writer.Append({})); assert(!short_writer.Append({}));
  for (const std::vector<uint8_t>& bytes : {
      std::vector<uint8_t>{74}, {1,73,1}, {1,72,5}, {1,0}, {1,0,0x80}, {1,0,0x81,0},
      {1,0,0xff,0xff,0xff,0xff,0x10}, {2,0,1,0,2}, {1,0,0}, {1,7,4}}) {
    InputReader invalid(bytes); actual.fill(123);
    assert(!invalid.Next(actual) && invalid.faulted());
    for (auto value : actual) assert(value == 123);  // failed decode never applies partial input
  }
  // Convert the bounded diagnostic capture to named input fields. No game
  // memory enters the permanent journal; comparison is against the source inputs.
  if (argc == 3) {
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<uint8_t> capture((std::istreambuf_iterator<char>(file)), {});
    assert(file && !capture.empty() && capture.size() % 728 == 0);
    InputWriter real(1024 * 1024);
    std::vector<FrameInput> reference;
    for (size_t at = 0; at < capture.size(); at += 728) {
      const auto be = [&](size_t offset, unsigned bytes) {
        uint32_t value = 0;
        for (unsigned n = 0; n < bytes; ++n) value = (value << 8) | capture[at + offset + n];
        return value;
      };
      FrameInput f{};
      for (unsigned pad = 0; pad < 4; ++pad)
        for (unsigned field = 0; field < 8; ++field) f[pad * 8 + field] = be(pad * 156 + kPadFields[field], 4);
      for (unsigned field = 0; field < 32; ++field) f[32 + field] = be(624 + field * 2, 2);
      f[64] = be(688,1); f[65] = be(689,1);
      for (unsigned field = 0; field < 4; ++field) f[66 + field] = be(696 + field * 2,2);
      f[70] = be(712,4); f[71] = be(720,4);
      assert(real.Append(f)); reference.push_back(f);
    }
    InputReader decoded(real.bytes());
    for (const auto& f : reference) { assert(decoded.Next(actual)); assert(actual == f); }
    assert(decoded.done());
    std::ofstream packed(argv[2], std::ios::binary);
    packed.write(reinterpret_cast<const char*>(real.bytes().data()), real.bytes().size());
    assert(packed.good());
    std::cout << "Recorded inputs: " << real.frames() << " frames, " << capture.size() << " diagnostic bytes -> "
              << real.bytes().size() << " typed journal bytes\n";
  }
  std::cout << "Input journal: exact round trip, bounded writes and invalid-record rejection passed\n";
}
