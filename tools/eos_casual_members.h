#pragma once

#include <eos_lobby.h>

#include <charconv>

#include "eos_tournament.h"
#include "online/casual_room.h"

namespace ssf2t::online {

// Room membership is distinct from the two-seat game connection. A complete
// EOS snapshot is applied as a unit so a partial read cannot evict a fighter.
inline bool ReadCasualMembers(EOS_HLobbyDetails details, CasualRoom& room, std::string_view bucket, uint32_t physical_limit = 0) {
  const auto info = tournament::GetLobbyInfo(details);
  const std::string owner = tournament::ProductId(info.owner);
  if (info.id != room.LobbyId() || info.bucket != bucket || owner.empty() || owner != room.Owner() ||
      info.seats != int(physical_limit ? physical_limit : room.Capacity()) || !room.Open()) return false;

  const EOS_LobbyDetails_GetMemberCountOptions count{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
  const uint32_t member_count = EOS_LobbyDetails_GetMemberCount(details, &count);
  if (!member_count || member_count > room.Capacity() || member_count > uint32_t(info.seats)) return false;

  std::vector<std::string> snapshot;
  snapshot.reserve(member_count);
  for (uint32_t i = 0; i < member_count; ++i) {
    const EOS_LobbyDetails_GetMemberByIndexOptions at{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, i};
    auto id = tournament::ProductId(EOS_LobbyDetails_GetMemberByIndex(details, &at));
    if (id.empty() || std::ranges::find(snapshot, id) != snapshot.end()) return false;
    snapshot.push_back(std::move(id));
  }

  if (std::ranges::find(snapshot, owner) == snapshot.end()) return false;
  for (const auto& member : room.Members()) {
    if (std::ranges::find(snapshot, member.id) == snapshot.end()) room.Leave(member.id);
  }
  for (const auto& id : snapshot) room.Join(id);
  return true;
}

inline std::string CasualLobbyBucket(std::string_view base) {
  return std::string(base) + "-casual-v" + std::to_string(CasualRoom::kProtocol);
}

inline EOS_Lobby_CreateLobbyOptions MakeCasualLobbyOptions(EOS_ProductUserId local, const char* bucket,
                                                          uint32_t capacity, bool private_room,
                                                          const EOS_Lobby_LocalRTCOptions* rtc) {
  EOS_Lobby_CreateLobbyOptions options{};
  options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
  options.LocalUserId = local;
  options.MaxLobbyMembers = std::clamp(capacity, 2u, uint32_t(CasualRoom::kMaxMembers));
  options.PermissionLevel = private_room ? EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY
                                         : EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
  options.bAllowInvites = EOS_TRUE;
  options.bDisableHostMigration = EOS_TRUE;
  options.BucketId = bucket;
  options.bEnableRTCRoom = rtc ? EOS_TRUE : EOS_FALSE;
  options.LocalRTCOptions = rtc;
  options.RTCRoomJoinActionType = EOS_ELobbyRTCRoomJoinActionType::EOS_LRRJAT_ManualJoin;
  return options;
}

// Queue intents belong to the authenticated EOS member. The serial lets the
// coordinator consume the action once instead of re-queuing a former fighter
// every time the unchanged member attribute is polled.
inline bool ApplyCasualSeatRequest(EOS_HLobbyDetails details, CasualRoom& room, EOS_ProductUserId member,
                                   uint64_t& last_serial) {
  const auto id = tournament::ProductId(member);
  if (!room.IsMember(id)) return false;
  const auto intent = tournament::Attribute(details, "casual_seat_v1", member);
  const auto delimiter = intent.find(':');
  if (delimiter == std::string::npos || delimiter == 0) return false;
  const char* split = intent.data() + delimiter;
  uint64_t serial = 0;
  const auto parsed = std::from_chars(intent.data(), split, serial);
  if (parsed.ec != std::errc{} || parsed.ptr != split || serial <= last_serial) return false;
  const auto action = std::string_view(intent).substr(delimiter + 1);
  if (action != "watch" && action != "queue" && action != "queue_again") return false;
  const bool queued = action != "watch";
  room.SetQueued(id, queued);
  room.SetRequeueOnLoss(id, action == "queue_again");
  last_serial = serial;
  return true;
}

}  // namespace ssf2t::online
