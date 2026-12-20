#pragma once

#include <algorithm>
#include <bitset>
#include <memory>

#include "netplay/spectator_input_buffer.h"
#include "updater/sha256.h"

namespace ssf2t::netplay {

// Checkpoints hold an application-defined portable representation only. The
// caller must validate the decoded state and attach the viewer to the fight
// independently of the two combatants' GGPO session.
class SpectatorCheckpoint {
 public:
  using FightId = SpectatorInputBuffer::FightId;
  using Digest = std::array<uint8_t, 32>;
  static constexpr size_t kChunkBytes = 896;  // leaves space for the transport envelope
  static constexpr size_t kMaxBytes = 512 * 1024;

  struct Header {
    FightId fight;
    uint64_t request = 0;
    uint32_t next_frame = 0;
    uint32_t format = 0;
    uint32_t bytes = 0;
    Digest digest{};
  };

  enum class Receive { kAccepted, kIgnored, kConflict, kComplete };

  static Digest DigestOf(const Header& header, std::span<const uint8_t> data) {
    using trg::update::Sha256;
    Sha256 hash;
    const auto add = [&](uint64_t value) {
      std::array<uint8_t, 8> encoded{};
      for (size_t i = encoded.size(); i > 0; --i) {
        encoded[i - 1] = uint8_t(value);
        value >>= 8;
      }
      hash.Update(encoded.data(), encoded.size());
    };
    add(header.fight.lobby.size());
    hash.Update(header.fight.lobby.data(), header.fight.lobby.size());
    add(header.fight.number);
    add(header.request);
    add(header.next_frame);
    add(header.format);
    add(header.bytes);
    hash.Update(data.data(), data.size());
    return hash.Final();
  }

  // The viewer picks the expected request serial. Old responses must not evict
  // the active transfer, even when they carry a different fight checkpoint.
  bool Begin(Header header, const FightId& expected_fight, uint64_t expected_request, uint32_t expected_format) {
    if (!expected_request || !expected_format || header.fight != expected_fight || !header.fight.number ||
        header.fight.lobby.empty() || header.fight.lobby.size() > 60 || header.request != expected_request ||
        header.format != expected_format || header.bytes == 0 || header.bytes > kMaxBytes) return false;
    if (header_ && header_->fight == header.fight && header_->request >= header.request) return false;
    header_ = std::move(header);
    data_ = std::make_unique<uint8_t[]>(header_->bytes);
    seen_.reset();
    outstanding_ = (header_->bytes + kChunkBytes - 1) / kChunkBytes;
    complete_ = false;
    return true;
  }

  Receive Add(const FightId& fight, uint64_t request, size_t offset, std::span<const uint8_t> bytes) {
    if (!header_ || header_->fight != fight || header_->request != request || complete_) return Receive::kIgnored;
    if (offset >= header_->bytes || offset % kChunkBytes || bytes.size() != std::min(kChunkBytes, header_->bytes - offset))
      return Receive::kConflict;
    const size_t index = offset / kChunkBytes;
    if (seen_[index]) return std::equal(bytes.begin(), bytes.end(), data_.get() + offset)
                              ? Receive::kIgnored : Receive::kConflict;
    std::copy(bytes.begin(), bytes.end(), data_.get() + offset);
    seen_.set(index);
    if (--outstanding_) return Receive::kAccepted;
    complete_ = DigestOf(*header_, {data_.get(), header_->bytes}) == header_->digest;
    if (!complete_) {
      data_.reset();
      // Ignore remaining retransmissions until a new transfer is requested.
      complete_ = true;
      return Receive::kConflict;
    }
    return Receive::kComplete;
  }

  std::span<const uint8_t> Data() const {
    return complete_ && data_ ? std::span<const uint8_t>{data_.get(), header_->bytes} : std::span<const uint8_t>{};
  }

 private:
  std::optional<Header> header_;
  std::unique_ptr<uint8_t[]> data_;
  std::bitset<(kMaxBytes + kChunkBytes - 1) / kChunkBytes> seen_;
  size_t outstanding_ = 0;
  bool complete_ = false;
};

}  // namespace ssf2t::netplay
