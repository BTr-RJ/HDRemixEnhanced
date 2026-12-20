#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <vector>

#include "netplay/spectator_input_buffer.h"

namespace ssf2t::netplay {

// Portable recording of an already initialized match. The receiver initializes
// its own scene and verifies it before using any inputs. No guest memory or
// native structs are accepted from the source.
class SpectatorReplay {
 public:
  using Inputs = SpectatorInputBuffer::FrameInputs;
  static constexpr uint32_t kInterval = 30;
  static constexpr uint32_t kMaxFrames = 36'000;

  void Record(uint32_t frame, Inputs inputs) {
    if (frame == inputs_.size() && frame < kMaxFrames) inputs_.push_back(inputs);
  }

  void Reserve() {
    inputs_.reserve(kMaxFrames);
    checksums_.reserve(kMaxFrames / kInterval + 1);
  }

  void ConfirmChecksum(uint32_t frame, uint32_t checksum) {
    if (frame % kInterval || frame > kMaxFrames || frame / kInterval != checksums_.size()) return;
    checksums_.push_back(checksum);
  }

  uint32_t Frames() const {
    if (checksums_.size() < 2) return 0;
    return static_cast<uint32_t>(std::min(inputs_.size() / kInterval, checksums_.size() - 1)) * kInterval;
  }

  const Inputs& At(uint32_t frame) const { return inputs_[frame]; }
  uint32_t ChecksumAt(uint32_t frame) const { return checksums_[frame / kInterval]; }

  bool Write(std::ostream& out) const {
    const auto frames = Frames();
    if (!frames) return false;
    out.write("HDRP", 4);
    Put(out, 1);
    Put(out, frames);
    for (uint32_t frame = 0; frame < frames; ++frame) {
      const auto inputs = At(frame);
      Put(out, uint32_t(inputs[0]) << 16 | inputs[1]);
    }
    for (uint32_t frame = 0; frame <= frames; frame += kInterval) Put(out, ChecksumAt(frame));
    return bool(out);
  }

  static std::optional<SpectatorReplay> Read(std::istream& in) {
    std::array<char, 4> tag{};
    if (!in.read(tag.data(), tag.size()) || tag != std::array{'H', 'D', 'R', 'P'}) return {};
    const auto version = Get(in);
    const auto size = Get(in);
    if (version != 1 || !size || !*size || *size > kMaxFrames || *size % kInterval) return {};
    SpectatorReplay tape;
    tape.inputs_.reserve(*size);
    for (uint32_t i = 0; i < *size; ++i) {
      const auto word = Get(in);
      if (!word) return {};
      tape.Record(i, {uint16_t(*word >> 16), uint16_t(*word)});
    }
    for (uint32_t i = 0; i <= *size; i += kInterval) {
      const auto sum = Get(in);
      if (!sum) return {};
      tape.ConfirmChecksum(i, *sum);
    }
    if (in.peek() != std::char_traits<char>::eof() || in.bad()) return {};
    return tape;
  }

 private:
  static void Put(std::ostream& out, uint32_t value) {
    const std::array<uint8_t, 4> bytes{uint8_t(value >> 24), uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  }

  static std::optional<uint32_t> Get(std::istream& in) {
    std::array<uint8_t, 4> bytes{};
    if (!in.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) return {};
    return uint32_t(bytes[0]) << 24 | uint32_t(bytes[1]) << 16 | uint32_t(bytes[2]) << 8 | bytes[3];
  }

  std::vector<Inputs> inputs_;
  std::vector<uint32_t> checksums_;
};

}  // namespace ssf2t::netplay
