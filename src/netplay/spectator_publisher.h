#pragma once

#include <atomic>
#include <chrono>
#include <exception>
#include <memory>
#include <thread>

#include "netplay/spectator_stream.h"
#include "online/eos_menu_link.h"

namespace ssf2t::netplay {

// The simulation writes each block exactly once. The bridge receives immutable
// blocks from a background writer. Backpressure only delays that writer.
class SpectatorPublisher {
 public:
  SpectatorPublisher(const std::filesystem::path& folder, std::string_view match)
      : data_(std::make_shared<Data>()) {
    std::thread(Run, data_, online::EosMenuMailbox(folder), "spectator-publish-" + std::string(match)).detach();
  }

  ~SpectatorPublisher() { data_->stop.store(true, std::memory_order_release); }
  SpectatorPublisher(const SpectatorPublisher&) = delete;
  SpectatorPublisher& operator=(const SpectatorPublisher&) = delete;

  void SetStart(std::string record) {
    if (data_->count.load(std::memory_order_relaxed) == 0) data_->blocks.front().start = std::move(record);
  }

  void Publish(const SpectatorReplay& tape) {
    if (data_->stop.load(std::memory_order_relaxed)) return;
    const uint32_t first = data_->count.load(std::memory_order_relaxed) * SpectatorStream::kInterval;
    const uint32_t end = first + SpectatorStream::kInterval;
    if (end > tape.Frames()) return;
    auto& block = data_->blocks[first / SpectatorStream::kInterval];
    block.first = first;
    block.start_checksum = tape.ChecksumAt(first);
    block.end_checksum = tape.ChecksumAt(end);
    for (size_t i = 0; i < block.inputs.size(); ++i) block.inputs[i] = tape.At(first + uint32_t(i));
    data_->count.store(end / SpectatorStream::kInterval, std::memory_order_release);
  }

 private:
  struct Data {
    std::array<SpectatorBlock, SpectatorStream::kLimit / SpectatorStream::kInterval> blocks{};
    std::atomic<uint32_t> count{0};
    std::atomic<bool> stop{false};
  };

  // The background thread owns its data until it observes the stop flag. The
  // game never joins it, even when a match ends while the bridge is backed up.
  static void Run(std::shared_ptr<Data> data, online::EosMenuMailbox mailbox, std::string topic) {
    try {
      unsigned sequence = 1;
      while (!data->stop.load(std::memory_order_acquire)) {
        for (size_t sent = 0; sent < 4 && sequence <= data->count.load(std::memory_order_acquire); ++sent) {
          if (!mailbox.CanSend(topic, sequence, 16) ||
              !mailbox.Send(topic, SpectatorStream::Encode(1, data->blocks[sequence - 1]), sequence)) break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
      }
    } catch (const std::exception&) {
      // A local IPC failure must not terminate the fighters' process.
      data->stop.store(true, std::memory_order_release);
    }
  }

  std::shared_ptr<Data> data_;
};

}  // namespace ssf2t::netplay
