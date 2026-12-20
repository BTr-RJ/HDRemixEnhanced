#pragma once

#include <chrono>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "online/eos_menu_link.h"
#include "online/player_match_slots.h"
#include "player_match_net.h"

namespace ssf2t::online {

// Non-combatant XNet routes only. The active peer still uses the existing
// low-latency mux. All calls are serialized by the title's socket shim.
class PlayerMatchRoutes {
 public:
  using Clock = std::chrono::steady_clock;
  explicit PlayerMatchRoutes(const char* dir) {
    if (dir && *dir) mailbox_.emplace(dir);
  }

  void Poll(Clock::time_point now = Clock::now()) {
    if (!mailbox_ || now < next_poll_) return;
    next_poll_ = now + std::chrono::milliseconds(50);
    std::string list;
    for (int n = 0; n < 4 && mailbox_->Take("vdp-members", list, lists_); ++n) {
      routes_.clear();
      pending_.clear();
      room_.clear();
      last_pair_.clear();
      if (list == "-") continue;
      const auto pos = list.find(':');
      if (!pos || pos > 64 || (list.size() - pos - 1) % 12 != 0 ||
          (list.size() - pos - 1) / 12 >= PlayerMatchSlots::kMaximum) continue;
      room_ = list.substr(0, pos + 1);
      for (size_t i = pos + 1; i < list.size(); i += 12) {
        const auto code = list.substr(i, 12);
        const auto xuid = VirtualXuid("EOS-" + code);
        const auto addr = SyntheticAddress(xuid);
        if (routes_.contains(addr) || code.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
          routes_.clear();
          break;
        }
        routes_[addr] = {code, xuid};
      }
    }
  }

  void ReportPair(uint64_t first, uint64_t second) {
    Poll();
    if (!first || !second || first == second || room_.empty() || routes_.empty()) return;
    std::string order = room_;
    for (const auto uid : {first, second})
      for (int n = 7; n >= 0; --n) order.push_back(char(uid >> (n * 8)));
    if (order != last_pair_ && mailbox_->CanSend("vdp-pair", orders_, 4) &&
        mailbox_->Send("vdp-pair", order, orders_)) last_pair_ = std::move(order);
  }

  std::optional<uint64_t> Lookup(uint32_t addr) {
    Poll();
    const auto it = routes_.find(addr);
    if (it == routes_.end()) return {};
    return it->second.second;
  }

  bool Send(uint32_t addr, uint16_t from, uint16_t to, const uint8_t* data, size_t size) {
    if (!Lookup(addr) || !from || !to || !size || size > 1060 ||
        !mailbox_->CanSend("vdp-up", sent_, 32)) return false;
    std::string packet = room_ + routes_.at(addr).first;
    for (uint16_t port : {from, to}) {
      packet.push_back(char(port >> 8));
      packet.push_back(char(port));
    }
    packet.append(reinterpret_cast<const char*>(data), size);
    return mailbox_->Send("vdp-up", packet, sent_);
  }

  std::optional<VdpShim::Received> Take(uint16_t port) {
    Poll();
    if (!port || routes_.empty()) return {};
    const auto now = Clock::now();
    if (now >= next_receive_) {
      next_receive_ = now + std::chrono::milliseconds(8);
      std::string packet;
      for (int n = 0; n < 16 && mailbox_->TakeBytes("vdp-down", packet, received_, 1200); ++n) {
        const size_t offset = room_.size();
        if (!packet.starts_with(room_) || packet.size() <= offset + 16 || packet.size() > offset + 1076) continue;
        const auto code = packet.substr(offset, 12);
        const auto addr = SyntheticAddress(VirtualXuid("EOS-" + code));
        const auto it = routes_.find(addr);
        if (it == routes_.end() || it->second.first != code || pending_.size() >= 64) continue;
        auto word = [&](size_t at) { return uint16_t((uint8_t(packet[at]) << 8) | uint8_t(packet[at+1])); };
        const auto from = word(offset + 12), to = word(offset + 14);
        if (from && to) pending_.emplace_back(to, VdpShim::Received{addr, from, {packet.begin()+offset+16, packet.end()}});
      }
    }
    for (auto it = pending_.begin(); it != pending_.end(); ++it) {
      if (it->first != port) continue;
      auto result = std::move(it->second);
      pending_.erase(it);
      return result;
    }
    return {};
  }

 private:
  std::optional<EosMenuMailbox> mailbox_;
  std::string room_, last_pair_;
  unsigned orders_ = 1;
  std::map<uint32_t, std::pair<std::string, uint64_t>> routes_;
  std::deque<std::pair<uint16_t, VdpShim::Received>> pending_;
  unsigned lists_ = 1, sent_ = 1, received_ = 1;
  Clock::time_point next_poll_{}, next_receive_{};
};

}  // namespace ssf2t::online
