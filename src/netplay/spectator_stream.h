#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "netplay/spectator_replay.h"

namespace ssf2t::netplay {

// One checksum interval, in canonical byte order. Neither the game/bridge IPC
// nor EOS P2P carries guest memory. The two checksums bound this input range.
struct SpectatorBlock {
  uint32_t first = 0;
  uint32_t start_checksum = 0;
  uint32_t end_checksum = 0;
  std::array<SpectatorReplay::Inputs, SpectatorReplay::kInterval> inputs{};
  std::string start;
  bool operator==(const SpectatorBlock&) const = default;
};

class SpectatorStream {
 public:
  enum class Kind : uint8_t { kRequest = 1, kBlock = 2 };
  static constexpr uint32_t kInterval = SpectatorReplay::kInterval;
  static constexpr uint32_t kLimit = SpectatorReplay::kMaxFrames;
  static constexpr size_t kWindow = 4;
  static constexpr size_t kHeaderBytes = 17;
  static constexpr size_t kBlockBytes = kHeaderBytes + 8 + 4 * kInterval + 4;

  static constexpr size_t kMaxPacket = kBlockBytes + 896;

  struct Message {
    uint64_t fight = 0;
    uint32_t first = 0;
    std::optional<SpectatorBlock> block;
  };

  static std::string Request(uint64_t fight, uint32_t first) {
    return Header(Kind::kRequest, fight, first);
  }

  static std::string Encode(uint64_t fight, const SpectatorBlock& block) {
    if ((!block.start.empty() && block.first) || block.start.size() > kMaxPacket - kBlockBytes) return {};
    auto wire = Header(Kind::kBlock, fight, block.first);
    if (!block.start.empty()) wire[3] = '2';
    wire.reserve(kBlockBytes);
    Put(wire, block.start_checksum);
    Put(wire, block.end_checksum);
    for (const auto& frame : block.inputs) Put(wire, uint32_t(frame[0]) << 16 | frame[1]);
    wire += block.start;
    Put(wire, WireChecksum(wire));
    return wire;
  }

  static std::optional<Message> Decode(std::string_view wire) {
    const bool init = wire.starts_with("SFR2");
    if (wire.size() < kHeaderBytes || (!init && !wire.starts_with("SFR1"))) return {};
    const auto kind = Kind(uint8_t(wire[4]));
    const uint64_t fight = uint64_t(Get(wire, 5)) << 32 | Get(wire, 9);
    const uint32_t first = Get(wire, 13);
    if (!fight || first >= kLimit || first % kInterval) return {};
    if (!init && kind == Kind::kRequest && wire.size() == kHeaderBytes) return Message{fight, first, std::nullopt};
    if (kind != Kind::kBlock || wire.size() > kMaxPacket ||
        (init ? first != 0 || wire.size() <= kBlockBytes : wire.size() != kBlockBytes) ||
        WireChecksum(wire.substr(0, wire.size() - 4)) != Get(wire, wire.size() - 4)) return {};
    SpectatorBlock block;
    if (init) block.start = wire.substr(kBlockBytes - 4, wire.size() - kBlockBytes);
    block.first = first;
    block.start_checksum = Get(wire, kHeaderBytes);
    block.end_checksum = Get(wire, kHeaderBytes + 4);
    for (size_t i = 0; i < block.inputs.size(); ++i) {
      const uint32_t word = Get(wire, kHeaderBytes + 8 + i * 4);
      block.inputs[i] = {uint16_t(word >> 16), uint16_t(word)};
    }
    return Message{fight, first, block};
  }

 private:
  static std::string Header(Kind kind, uint64_t fight, uint32_t first) {
    std::string wire = "SFR1";
    wire.push_back(char(kind));
    Put(wire, uint32_t(fight >> 32));
    Put(wire, uint32_t(fight));
    Put(wire, first);
    return wire;
  }

  static void Put(std::string& wire, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) wire.push_back(char(uint8_t(value >> shift)));
  }

  static uint32_t Get(std::string_view wire, size_t pos) {
    uint32_t word = 0;
    for (size_t i = 0; i < 4; ++i) word = word << 8 | uint8_t(wire[pos + i]);
    return word;
  }

  // Accidental wire corruption check. EOS membership authenticates the peer;
  // the game still checks its own simulation at both ends of each block.
  static uint32_t WireChecksum(std::string_view wire) {
    uint32_t hash = 2166136261u;
    for (const unsigned char byte : wire) hash = (hash ^ byte) * 16777619u;
    return hash;
  }
};

class SpectatorReceiveWindow {
 public:
  enum class Result { kAccepted, kIgnored, kConflict };

  uint32_t Next() const { return next_; }

  Result Add(const SpectatorBlock& block) {
    if (block.first < next_ || block.first - next_ >= SpectatorStream::kWindow * SpectatorStream::kInterval)
      return Result::kIgnored;
    if (block.first % SpectatorStream::kInterval || block.first >= SpectatorStream::kLimit)
      return Result::kConflict;
    auto& slot = Slot(block.first);
    if (slot && *slot != block) return Result::kConflict;
    slot = block;
    return Result::kAccepted;
  }

  const SpectatorBlock* Ready() const {
    const auto& slot = window_[Index(next_)];
    return slot && (!last_checksum_ || slot->start_checksum == *last_checksum_) ? &*slot : nullptr;
  }

  bool ResetIfConflicting() {
    auto& slot = Slot(next_);
    if (!slot || Ready()) return false;
    window_ = {};
    return true;
  }

  void Consume() {
    if (const auto* block = Ready()) {
      last_checksum_ = block->end_checksum;
      Slot(next_).reset();
      next_ += SpectatorStream::kInterval;
    }
  }

 private:
  static size_t Index(uint32_t frame) { return frame / SpectatorStream::kInterval % SpectatorStream::kWindow; }
  std::optional<SpectatorBlock>& Slot(uint32_t frame) { return window_[Index(frame)]; }

  std::array<std::optional<SpectatorBlock>, SpectatorStream::kWindow> window_{};
  std::optional<uint32_t> last_checksum_;
  uint32_t next_ = 0;
};

}  // namespace ssf2t::netplay
