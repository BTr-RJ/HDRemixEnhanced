#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ssf2t::save_states {

// Semantic input fields only: four pads (status, held, previous, press,
// release, capabilities, repeat, user), two 16-entry histories, Start edges,
// two decoded pad/previous pairs, combined UI held/pressed words, and the
// native Start owner (0 = no press, 1..4 = controller 0..3). The native menu
// reads a separate input service; decoded fight buttons do not cover Continue.
// No addresses, object images, rendering resources or function pointers.
inline constexpr size_t kStartOwnerField = 72;
inline constexpr size_t kInputFields = 73;
using FrameInput = std::array<uint32_t, kInputFields>;
inline constexpr std::array<uint32_t, 8> kPadFields{0, 8, 12, 16, 20, 24, 28, 36};

inline bool ValidInput(const FrameInput& frame) {
  for (size_t pad = 0; pad < 4; ++pad) {
    for (size_t field = 1; field <= 4; ++field)
      if (frame[pad * 8 + field] > UINT16_MAX) return false;
    if (frame[pad * 8 + 7] > 3) return false;
  }
  for (size_t field = 32; field < kStartOwnerField; ++field)
    if (frame[field] > (field == 64 || field == 65 ? UINT8_MAX : UINT16_MAX)) return false;
  return frame[kStartOwnerField] <= 4;
}

// Allocate once at campaign entry. Append never grows capacity during play.
// Each frame lists changed field indices and unsigned base-128 scalar values;
// an unchanged frame uses one byte. Inactive pad repeats usually use 3 bytes.
class InputWriter {
 public:
  explicit InputWriter(size_t capacity) { bytes_.reserve(capacity); limit_ = capacity; }
  void Reset() { bytes_.clear(); previous_ = {}; frames_ = 0; fault_ = false; }
  bool Resume(std::span<const uint8_t> journal, uint32_t frames);
  bool Append(const FrameInput& input) {
    if (!ValidInput(input) || fault_) return fault_ = true, false;
    std::array<uint8_t, 1 + kInputFields * 6> pending{};
    size_t count = 1;
    for (size_t field = 0; field < kInputFields; ++field) {
      if (input[field] == previous_[field]) continue;
      ++pending[0]; pending[count++] = uint8_t(field);
      uint32_t value = input[field];
      do {
        const uint8_t low = uint8_t(value & 0x7f);
        value >>= 7;
        pending[count++] = low | (value ? 0x80 : 0);
      } while (value);
    }
    if (bytes_.size() > limit_ || count > limit_ - bytes_.size()) return fault_ = true, false;
    bytes_.insert(bytes_.end(), pending.begin(), pending.begin() + count);
    previous_ = input; ++frames_;
    return true;
  }
  std::span<const uint8_t> bytes() const { return bytes_; }
  uint32_t frames() const { return frames_; }
  bool faulted() const { return fault_; }
 private:
  std::vector<uint8_t> bytes_;
  FrameInput previous_{};
  size_t limit_ = 0;
  uint32_t frames_ = 0;
  bool fault_ = false;
};

class InputReader {
 public:
  explicit InputReader(std::span<const uint8_t> bytes) : bytes_(bytes) {}
  bool Next(FrameInput& out) {
    if (fault_ || at_ == bytes_.size()) return false;
    FrameInput candidate = previous_;
    const uint8_t changes = bytes_[at_++];
    if (changes > kInputFields) return Fail();
    int last = -1;
    for (uint8_t item = 0; item < changes; ++item) {
      if (at_ == bytes_.size()) return Fail();
      const uint8_t field = bytes_[at_++];
      if (field >= kInputFields || field <= last) return Fail();
      last = field;
      uint32_t value = 0;
      bool complete = false;
      for (uint32_t part = 0; part < 5; ++part) {
        if (at_ == bytes_.size()) return Fail();
        const uint8_t byte = bytes_[at_++];
        if (part == 4 && (byte & 0xf0)) return Fail();
        value |= uint32_t(byte & 0x7f) << (part * 7);
        if (!(byte & 0x80)) {
          if (part && byte == 0) return Fail();  // reject noncanonical integers
          complete = true; break;
        }
      }
      if (!complete || value == previous_[field]) return Fail();
      candidate[field] = value;
    }
    if (!ValidInput(candidate)) return Fail();
    previous_ = candidate; out = candidate;
    return true;
  }
  bool done() const { return !fault_ && at_ == bytes_.size(); }
  bool faulted() const { return fault_; }
 private:
  bool Fail() { fault_ = true; return false; }
  std::span<const uint8_t> bytes_;
  FrameInput previous_{};
  size_t at_ = 0;
  bool fault_ = false;
};

inline bool ValidJournal(std::span<const uint8_t> bytes, uint32_t frames) {
  if (!frames || bytes.empty()) return false;
  InputReader reader(bytes);
  FrameInput frame;
  for (uint32_t index = 0; index < frames; ++index) if (!reader.Next(frame)) return false;
  return reader.done();
}

// Validates into local state first. A rejected import preserves the active
// recording. The reserved buffer remains bounded and Append still never grows.
inline bool InputWriter::Resume(std::span<const uint8_t> journal, uint32_t frames) {
  if (!frames || journal.empty() || journal.size() > limit_) return false;
  InputReader reader(journal);
  FrameInput last{};
  for (uint32_t frame = 0; frame < frames; ++frame) if (!reader.Next(last)) return false;
  if (!reader.done()) return false;
  bytes_.assign(journal.begin(), journal.end());
  previous_ = last; frames_ = frames; fault_ = false;
  return true;
}
}  // namespace ssf2t::save_states
