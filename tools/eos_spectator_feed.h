#pragma once

#include <eos_p2p.h>

#include <chrono>
#include <cstring>
#include <map>
#include <span>
#include <vector>

#include "netplay/spectator_stream.h"
#include "online/casual_room.h"
#include "online/eos_menu_link.h"

namespace ssf2t::online {

// A separate EOS socket and channel. Requests and responses are bounded by the
// room clock. The fighter's GGPO socket never sees these datagrams.
class EosSpectatorFeed {
 public:
  using Clock = std::chrono::steady_clock;
  using FightId = CasualRoom::FightId;
  using Block = netplay::SpectatorBlock;
  using Stream = netplay::SpectatorStream;
  static_assert(Stream::kMaxPacket + 60 <= EOS_P2P_MAX_PACKET_SIZE);

  void Configure(EOS_HP2P p2p, EOS_ProductUserId local) {
    p2p_ = p2p;
    local_ = local;
  }

  void Watch(bool enabled) {
    if (watching_ == enabled) return;
    watching_ = enabled;
    receiver_ = {};
  }

  void Stop() {
    Watch(false);
    ResetFight({});
  }

  void Pump(const EosMenuMailbox& mailbox, const FightId& fight, EOS_ProductUserId first, EOS_ProductUserId second,
            std::span<const EOS_ProductUserId> members, std::string_view local_match, Clock::time_point now,
            EOS_ProductUserId room_owner = nullptr, const EOS_P2P_SocketId* room_socket = nullptr) {
    if (!p2p_) return;
    if (fight != fight_) ResetFight(fight);
    const bool viewing = watching_ && fight.number && first && second && local_ != first && local_ != second &&
                         std::ranges::find(members, local_) != members.end();
    const std::string target = viewing ? fight.lobby + ':' + std::to_string(fight.number) : std::string{};
    if (target != target_ && mailbox.CanSend("spectator-target", target_sequence_, 4) &&
        mailbox.Send("spectator-target", target + '\n', target_sequence_)) target_ = target;
    if (!fight_.number || !first || !second) return;
    first_ = first;
    second_ = second;
    members_.assign(members.begin(), members.end());
    const bool producer = first_ == local_;
    const bool viewer = watching_ && IsViewer(local_);
    if (!producer && !viewer) return;
    // A host moving from P1 to spectator already has an authenticated room
    // connection to the new P1. Keep using it on the separate replay channel.
    // The lobby alone owns the connection and its lifetime across rotations.
    observer_host_ = room_socket && IsViewer(room_owner) ? room_owner : nullptr;
    if (observer_host_) room_socket_ = *room_socket;
    if (!observer_host_ || (producer && members_.size() > 3)) {
      EnsureSocket();
      if (!observer_host_ && notify_ == EOS_INVALID_NOTIFICATIONID) return;
    }
    if (producer && !local_match.empty()) Collect(mailbox, local_match);
    Receive(now);
    if (producer) Serve(now);
    if (viewer) Deliver(mailbox);
  }

 private:
  static constexpr uint8_t kChannel = 253;

  struct Client {
    uint32_t next = 0;
    uint32_t end = 0;
    Clock::time_point expiry{};
  };

  void ResetFight(FightId fight) {
    if (notify_ != EOS_INVALID_NOTIFICATIONID) {
      EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p_, notify_);
      notify_ = EOS_INVALID_NOTIFICATIONID;
      const EOS_P2P_CloseConnectionsOptions close{EOS_P2P_CLOSECONNECTIONS_API_LATEST, local_, &socket_};
      EOS_P2P_CloseConnections(p2p_, &close);
    }
    fight_ = std::move(fight);
    first_ = second_ = observer_host_ = nullptr;
    archive_.clear();
    clients_.clear();
    members_.clear();
    producer_match_.clear();
    producer_sequence_ = 1;
    receiver_ = {};
  }

  void EnsureSocket() {
    if (notify_ != EOS_INVALID_NOTIFICATIONID) return;
    socket_ = {};
    socket_.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    const auto name = "HDV" + fight_.lobby.substr(0, sizeof(socket_.SocketName) - 4);
    std::memcpy(socket_.SocketName, name.c_str(), name.size() + 1);
    const EOS_P2P_AddNotifyPeerConnectionRequestOptions opts{
        EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST, local_, &socket_};
    notify_ = EOS_P2P_AddNotifyPeerConnectionRequest(p2p_, &opts, this, OnConnection);
  }

  bool IsViewer(EOS_ProductUserId user) const {
    return user && user != first_ && user != second_ && std::ranges::find(members_, user) != members_.end();
  }

  const EOS_P2P_SocketId& Route(EOS_ProductUserId peer) const {
    return observer_host_ && (peer == observer_host_ || local_ == observer_host_) ? room_socket_ : socket_;
  }

  bool Allowed(EOS_ProductUserId peer, const EOS_P2P_SocketId& socket) const {
    const auto& expected = Route(peer);
    if (!peer || !expected.SocketName[0] ||
        std::strncmp(socket.SocketName, expected.SocketName, sizeof(socket.SocketName))) return false;
    if (local_ == first_) return IsViewer(peer);
    return watching_ && IsViewer(local_) && peer == first_;
  }

  static void EOS_CALL OnConnection(const EOS_P2P_OnIncomingConnectionRequestInfo* info) {
    auto& self = *static_cast<EosSpectatorFeed*>(info->ClientData);
    if (info->LocalUserId != self.local_ || !info->SocketId || !self.Allowed(info->RemoteUserId, *info->SocketId)) return;
    const EOS_P2P_AcceptConnectionOptions opts{EOS_P2P_ACCEPTCONNECTION_API_LATEST, self.local_,
                                              info->RemoteUserId, &self.socket_};
    EOS_P2P_AcceptConnection(self.p2p_, &opts);
  }

  void Collect(const EosMenuMailbox& mailbox, std::string_view match) {
    if (producer_match_.empty()) producer_match_ = match;
    if (producer_match_ != match) return;  // a different child session needs a new room assignment
    const std::string topic = "spectator-publish-" + producer_match_;
    std::string bytes;
    for (unsigned n = 0; n < 4 && mailbox.TakeBytes(topic, bytes, producer_sequence_, Stream::kMaxPacket); ++n) {
      const auto segment = Stream::Decode(bytes);
      if (!segment || segment->fight != 1 || !segment->block ||
          segment->first != archive_.size() * Stream::kInterval) continue;
      const Block& block = *segment->block;
      if (!archive_.empty() && archive_.back().end_checksum != block.start_checksum) continue;
      archive_.push_back(block);
    }
  }

  void Receive(Clock::time_point now) {
    std::array<char, EOS_P2P_MAX_PACKET_SIZE> bytes{};
    const EOS_P2P_ReceivePacketOptions opts{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, uint32_t(bytes.size()), &kChannel};
    for (unsigned n = 0; n < 16; ++n) {
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      EOS_ProductUserId peer = nullptr;
      uint8_t channel = 0;
      uint32_t length = 0;
      if (EOS_P2P_ReceivePacket(p2p_, &opts, &peer, &socket, &channel, bytes.data(), &length) != EOS_EResult::EOS_Success) break;
      if (channel != kChannel || length > bytes.size() || !Allowed(peer, socket)) continue;
      const std::string_view packet(bytes.data(), length);
      if (!packet.starts_with(fight_.lobby)) continue;
      const auto msg = Stream::Decode(packet.substr(fight_.lobby.size()));
      if (!msg || msg->fight != fight_.number) continue;
      if (local_ == first_ && !msg->block) {
        auto& client = clients_[peer];
        client = {msg->first, msg->first + uint32_t(Stream::kWindow) * Stream::kInterval,
                  now + std::chrono::seconds(2)};
      } else if (local_ != first_ && msg->block) {
        receiver_.Add(*msg->block);
      }
    }
  }

  void Send(EOS_ProductUserId peer, const std::string& payload) {
    const auto packet = fight_.lobby + payload;
    const EOS_P2P_SendPacketOptions opts{EOS_P2P_SENDPACKET_API_LATEST, local_, peer, &Route(peer), kChannel,
        uint32_t(packet.size()), packet.data(), EOS_FALSE, EOS_EPacketReliability::EOS_PR_UnreliableUnordered, EOS_FALSE};
    EOS_P2P_SendPacket(p2p_, &opts);
  }

  void Serve(Clock::time_point now) {
    std::erase_if(clients_, [&](const auto& item) {
      return !IsViewer(item.first) || item.second.expiry <= now;
    });
    for (auto& [peer, client] : clients_) {
      for (unsigned n = 0; n < 2 && client.next < client.end && client.next / Stream::kInterval < archive_.size(); ++n) {
        Send(peer, Stream::Encode(fight_.number, archive_[client.next / Stream::kInterval]));
        client.next += Stream::kInterval;
      }
    }
  }

  void Deliver(const EosMenuMailbox& mailbox) {
    for (size_t n = 0; n < Stream::kWindow; ++n) {
      const auto* block = receiver_.Ready();
      if (!block || !mailbox.CanSend("spectator-receive", observer_sequence_, 16)) break;
      if (!mailbox.Send("spectator-receive", fight_.lobby + '\0' + Stream::Encode(fight_.number, *block),
                        observer_sequence_)) break;
      receiver_.Consume();
    }
    receiver_.ResetIfConflicting();
    if (receiver_.Next() < Stream::kLimit && mailbox.CanSend("spectator-receive", observer_sequence_, 16))
      Send(first_, Stream::Request(fight_.number, receiver_.Next()));
  }

  EOS_HP2P p2p_ = nullptr;
  EOS_ProductUserId local_ = nullptr, first_ = nullptr, second_ = nullptr;
  EOS_NotificationId notify_ = EOS_INVALID_NOTIFICATIONID;
  EOS_P2P_SocketId socket_{}, room_socket_{};
  EOS_ProductUserId observer_host_ = nullptr;
  FightId fight_;
  std::vector<EOS_ProductUserId> members_;
  std::map<EOS_ProductUserId, Client> clients_;
  std::vector<Block> archive_;
  netplay::SpectatorReceiveWindow receiver_;
  std::string producer_match_;
  unsigned producer_sequence_ = 1, observer_sequence_ = 1;
  std::string target_;
  unsigned target_sequence_ = 1;
  bool watching_ = false;
};

}  // namespace ssf2t::online
