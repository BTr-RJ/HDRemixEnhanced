// This test substitutes the small Lobby API surface the coordinator uses. It never contacts Epic.
#include "eos_casual_lobby.h"

#include <cstring>
#include <deque>
#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace ssf2t::tournament;

#define CHECK(value) do { if (!(value)) { std::cerr << __LINE__ << ": " << #value << '\n'; std::exit(1); } } while (false)

using Attributes = std::map<std::string, std::string>;
struct EOS_ProductUserIdDetails { std::string text; };
struct EOS_LobbyHandle {
  std::string id = "simulation";
  std::string bucket;
  EOS_ProductUserId owner = nullptr;
  uint32_t capacity = 0;
  EOS_ELobbyPermissionLevel permission = EOS_LPL_INVITEONLY;
  Attributes attrs;
  std::map<EOS_ProductUserId, Attributes> members;
  std::vector<std::function<void()>> work;

  void Tick() {
    auto pending = std::exchange(work, {});
    for (auto& run : pending) run();
  }
};
struct EOS_LobbyDetailsHandle { EOS_LobbyHandle copy; };
struct EOS_LobbySearchHandle {
  EOS_HLobby service;
  bool found = false;
  std::string bucket;
};
struct EOS_P2PHandle {
  struct Packet {
    EOS_ProductUserId from;
    EOS_P2P_SocketId socket;
    uint8_t channel;
    std::string bytes;
  };
  std::map<EOS_ProductUserId, std::deque<Packet>> inbox;
  unsigned replay_drops = 0;
  bool reorder_replay = false;
};
struct EOS_LobbyModificationHandle {
  EOS_HLobby service;
  EOS_ProductUserId member;
  Attributes lobby;
  Attributes player;
  uint32_t limit = 0;
  EOS_ELobbyPermissionLevel permission = EOS_LPL_INVITEONLY;
};

EOS_EResult EOS_CALL EOS_ProductUserId_ToString(EOS_ProductUserId user, char* out, int32_t* len) {
  const auto size = int32_t(user->text.size() + 1);
  if (*len < size) return EOS_LimitExceeded;
  std::memcpy(out, user->text.c_str(), size);
  *len = size;
  return EOS_Success;
}

void EOS_CALL EOS_Lobby_CreateLobby(EOS_HLobby service, const EOS_Lobby_CreateLobbyOptions* o, void* ctx,
                                   EOS_Lobby_OnCreateLobbyCallback callback) {
  CHECK(o->bDisableHostMigration);
  service->permission = o->PermissionLevel;
  service->bucket = o->BucketId;
  service->capacity = o->MaxLobbyMembers;
  service->owner = o->LocalUserId;
  service->members[o->LocalUserId] = {};
  service->work.emplace_back([=] {
    const EOS_Lobby_CreateLobbyCallbackInfo out{EOS_Success, ctx, service->id.c_str()};
    callback(&out);
  });
}

void EOS_CALL EOS_Lobby_JoinLobby(EOS_HLobby service, const EOS_Lobby_JoinLobbyOptions* o, void* ctx,
                                 EOS_Lobby_OnJoinLobbyCallback callback) {
  const bool full = service->members.size() >= service->capacity;
  if (!full) service->members[o->LocalUserId] = {};
  service->work.emplace_back([=] {
    const EOS_Lobby_JoinLobbyCallbackInfo out{full ? EOS_LimitExceeded : EOS_Success, ctx, service->id.c_str()};
    callback(&out);
  });
}

void EOS_CALL EOS_Lobby_DestroyLobby(EOS_HLobby service, const EOS_Lobby_DestroyLobbyOptions*, void* ctx,
                                    EOS_Lobby_OnDestroyLobbyCallback callback) {
  service->members.clear();
  service->work.emplace_back([=] {
    const EOS_Lobby_DestroyLobbyCallbackInfo out{EOS_Success, ctx, service->id.c_str()};
    callback(&out);
  });
}

void EOS_CALL EOS_Lobby_LeaveLobby(EOS_HLobby service, const EOS_Lobby_LeaveLobbyOptions* o, void* ctx,
                                  EOS_Lobby_OnLeaveLobbyCallback callback) {
  service->members.erase(o->LocalUserId);
  service->work.emplace_back([=] {
    const EOS_Lobby_LeaveLobbyCallbackInfo out{EOS_Success, ctx, service->id.c_str()};
    callback(&out);
  });
}

EOS_EResult EOS_CALL EOS_Lobby_CopyLobbyDetailsHandle(EOS_HLobby service, const EOS_Lobby_CopyLobbyDetailsHandleOptions* o,
                                                     EOS_HLobbyDetails* out) {
  if (!service->members.contains(o->LocalUserId)) return EOS_NotFound;
  *out = new EOS_LobbyDetailsHandle{*service};
  (*out)->copy.work.clear();
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyDetails_CopyInfo(EOS_HLobbyDetails h, const EOS_LobbyDetails_CopyInfoOptions*,
                                              EOS_LobbyDetails_Info** out) {
  auto& copy = h->copy;
  auto* info = new EOS_LobbyDetails_Info{};
  info->LobbyId = copy.id.c_str();
  info->BucketId = copy.bucket.c_str();
  info->LobbyOwnerUserId = copy.owner;
  info->MaxMembers = copy.capacity;
  info->PermissionLevel = copy.permission;
  *out = info;
  return EOS_Success;
}

void EOS_CALL EOS_LobbyDetails_Info_Release(EOS_LobbyDetails_Info* info) { delete info; }
void EOS_CALL EOS_LobbyDetails_Release(EOS_HLobbyDetails h) { delete h; }
uint32_t EOS_CALL EOS_LobbyDetails_GetMemberCount(EOS_HLobbyDetails h, const EOS_LobbyDetails_GetMemberCountOptions*) {
  return uint32_t(h->copy.members.size());
}

EOS_ProductUserId EOS_CALL EOS_LobbyDetails_GetMemberByIndex(EOS_HLobbyDetails h,
                                                            const EOS_LobbyDetails_GetMemberByIndexOptions* o) {
  const auto& entries = h->copy.members;
  return o->MemberIndex < entries.size() ? std::next(entries.begin(), o->MemberIndex)->first : nullptr;
}

EOS_EResult ReadAttribute(const Attributes& attrs, const char* key, EOS_Lobby_Attribute** out) {
  const auto it = attrs.find(key);
  if (it == attrs.end()) return EOS_NotFound;
  auto* data = new EOS_Lobby_AttributeData{};
  data->ValueType = EOS_AT_STRING;
  data->Value.AsUtf8 = it->second.c_str();
  *out = new EOS_Lobby_Attribute{EOS_LOBBY_ATTRIBUTE_API_LATEST, data, EOS_LAT_PUBLIC};
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyDetails_CopyAttributeByKey(EOS_HLobbyDetails h,
                                                       const EOS_LobbyDetails_CopyAttributeByKeyOptions* o,
                                                       EOS_Lobby_Attribute** out) {
  return ReadAttribute(h->copy.attrs, o->AttrKey, out);
}

EOS_EResult EOS_CALL EOS_LobbyDetails_CopyMemberAttributeByKey(EOS_HLobbyDetails h,
                                                             const EOS_LobbyDetails_CopyMemberAttributeByKeyOptions* o,
                                                             EOS_Lobby_Attribute** out) {
  return ReadAttribute(h->copy.members.at(o->TargetUserId), o->AttrKey, out);
}

void EOS_CALL EOS_Lobby_Attribute_Release(EOS_Lobby_Attribute* a) {
  delete a->Data;
  delete a;
}

EOS_EResult EOS_CALL EOS_Lobby_UpdateLobbyModification(EOS_HLobby h,
                                                     const EOS_Lobby_UpdateLobbyModificationOptions* o,
                                                     EOS_HLobbyModification* out) {
  *out = new EOS_LobbyModificationHandle{h, o->LocalUserId, {}, {}};
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyModification_AddAttribute(EOS_HLobbyModification h,
                                                      const EOS_LobbyModification_AddAttributeOptions* o) {
  CHECK(o->Attribute->ValueType == EOS_AT_STRING && std::strlen(o->Attribute->Value.AsUtf8) <= 1000);
  h->lobby[o->Attribute->Key] = o->Attribute->Value.AsUtf8;
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyModification_AddMemberAttribute(EOS_HLobbyModification h,
                                                            const EOS_LobbyModification_AddMemberAttributeOptions* o) {
  CHECK(o->Attribute->ValueType == EOS_AT_STRING);
  h->player[o->Attribute->Key] = o->Attribute->Value.AsUtf8;
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyModification_SetPermissionLevel(
    EOS_HLobbyModification h, const EOS_LobbyModification_SetPermissionLevelOptions* o) {
  h->permission = o->PermissionLevel;
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbyModification_SetMaxMembers(
    EOS_HLobbyModification h, const EOS_LobbyModification_SetMaxMembersOptions* o) {
  h->limit = o->MaxMembers;
  return EOS_Success;
}

void EOS_CALL EOS_Lobby_UpdateLobby(EOS_HLobby service, const EOS_Lobby_UpdateLobbyOptions* o, void* ctx,
                                   EOS_Lobby_OnUpdateLobbyCallback callback) {
  service->work.emplace_back([=, changes = *o->LobbyModificationHandle] {
    if (changes.limit) {
      CHECK(changes.member == service->owner && changes.limit >= service->members.size());
      service->permission = changes.permission;
      service->capacity = changes.limit;
    }
    CHECK(changes.lobby.empty() || changes.member == service->owner);
    for (const auto& [key, value] : changes.lobby) service->attrs[key] = value;
    for (const auto& [key, value] : changes.player) service->members.at(changes.member)[key] = value;
    const EOS_Lobby_UpdateLobbyCallbackInfo out{EOS_Success, ctx, service->id.c_str()};
    callback(&out);
  });
}

void EOS_CALL EOS_LobbyModification_Release(EOS_HLobbyModification h) { delete h; }

EOS_EResult EOS_CALL EOS_Lobby_CreateLobbySearch(EOS_HLobby h, const EOS_Lobby_CreateLobbySearchOptions*,
                                                EOS_HLobbySearch* out) {
  *out = new EOS_LobbySearchHandle{h, false, {}};
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_LobbySearch_SetParameter(EOS_HLobbySearch h, const EOS_LobbySearch_SetParameterOptions* o) {
  CHECK(std::strcmp(o->Parameter->Key, EOS_LOBBY_SEARCH_BUCKET_ID) == 0);
  h->bucket = o->Parameter->Value.AsUtf8;
  return EOS_Success;
}

void EOS_CALL EOS_LobbySearch_Find(EOS_HLobbySearch h, const EOS_LobbySearch_FindOptions*, void* context,
                                   EOS_LobbySearch_OnFindCallback callback) {
  h->service->work.emplace_back([=] {
    h->found = h->service->permission == EOS_LPL_PUBLICADVERTISED && h->service->bucket == h->bucket &&
               !h->service->members.empty() && h->service->members.size() < h->service->capacity;
    const EOS_LobbySearch_FindCallbackInfo result{EOS_Success, context};
    callback(&result);
  });
}

uint32_t EOS_CALL EOS_LobbySearch_GetSearchResultCount(EOS_HLobbySearch h,
                                                       const EOS_LobbySearch_GetSearchResultCountOptions*) {
  return h->found ? 1 : 0;
}

EOS_EResult EOS_CALL EOS_LobbySearch_CopySearchResultByIndex(EOS_HLobbySearch h,
                                                             const EOS_LobbySearch_CopySearchResultByIndexOptions* o,
                                                             EOS_HLobbyDetails* out) {
  if (!h->found || o->LobbyIndex != 0) return EOS_NotFound;
  *out = new EOS_LobbyDetailsHandle{*h->service};
  return EOS_Success;
}

void EOS_CALL EOS_LobbySearch_Release(EOS_HLobbySearch h) { delete h; }

EOS_EResult EOS_CALL EOS_P2P_SendPacket(EOS_HP2P h, const EOS_P2P_SendPacketOptions* o) {
  CHECK(o->DataLengthBytes <= EOS_P2P_MAX_PACKET_SIZE);
  EOS_P2PHandle::Packet packet{o->LocalUserId, *o->SocketId, o->Channel,
                               {static_cast<const char*>(o->Data), o->DataLengthBytes}};
  if (o->Channel == 253 && o->DataLengthBytes >= ssf2t::netplay::SpectatorStream::kBlockBytes + std::strlen("test-public")) {
    if (h->replay_drops) {
      --h->replay_drops;
      return EOS_Success;
    }
    if (h->reorder_replay) {
      h->inbox[o->RemoteUserId].push_front(std::move(packet));
      return EOS_Success;
    }
  }
  h->inbox[o->RemoteUserId].push_back(std::move(packet));
  return EOS_Success;
}

EOS_EResult EOS_CALL EOS_P2P_ReceivePacket(EOS_HP2P h, const EOS_P2P_ReceivePacketOptions* o, EOS_ProductUserId* from,
                                          EOS_P2P_SocketId* socket, uint8_t* channel, void* data, uint32_t* size) {
  auto& packets = h->inbox[o->LocalUserId];
  const auto found = std::ranges::find(packets, *o->RequestedChannel, &EOS_P2PHandle::Packet::channel);
  if (found == packets.end()) return EOS_NotFound;
  const auto& packet = *found;
  CHECK(packet.bytes.size() <= o->MaxDataSizeBytes);
  *from = packet.from;
  *socket = packet.socket;
  *channel = packet.channel;
  *size = uint32_t(packet.bytes.size());
  std::memcpy(data, packet.bytes.data(), packet.bytes.size());
  packets.erase(found);
  return EOS_Success;
}

EOS_NotificationId EOS_CALL EOS_P2P_AddNotifyPeerConnectionRequest(EOS_HP2P,
    const EOS_P2P_AddNotifyPeerConnectionRequestOptions*, void*, EOS_P2P_OnIncomingConnectionRequestCallback) { return 1; }

void EOS_CALL EOS_P2P_RemoveNotifyPeerConnectionRequest(EOS_HP2P, EOS_NotificationId) {}
EOS_EResult EOS_CALL EOS_P2P_AcceptConnection(EOS_HP2P, const EOS_P2P_AcceptConnectionOptions*) { return EOS_Success; }
EOS_EResult EOS_CALL EOS_P2P_CloseConnections(EOS_HP2P, const EOS_P2P_CloseConnectionsOptions*) { return EOS_Success; }

void Simulate(int size, const std::filesystem::path& folder) {
  EOS_LobbyHandle sdk;
  std::vector<EOS_ProductUserIdDetails> ids;
  std::vector<Lobby> entries(size);
  using ssf2t::online::EosMenuMailbox;
  std::vector<EosMenuMailbox> mailboxes;
  for (int seat = 0; seat < size; ++seat) {
    ids.push_back({std::string(31, '0') + std::to_string(seat + 1)});
    const auto p = folder / std::to_string(seat);
    std::filesystem::create_directories(p);
    mailboxes.emplace_back(p);
  }
  for (int seat = 0; seat < size; ++seat) entries[seat].Configure(&sdk, &ids[seat], "mock", true);
  entries[0].Command("create " + std::to_string(size), false);
  CHECK(entries[0].id().empty());
  sdk.Tick();
  CHECK(entries[0].CanInvite());
  for (int seat = 1; seat < size; ++seat) {
    CHECK(entries[seat].Join(Details(new EOS_LobbyDetailsHandle{sdk})));
    sdk.Tick();
  }
  auto now = Lobby::Clock::now();
  const auto tick = [&](int n = 1) {
    for (int i = 0; i < n; ++i) {
      now += std::chrono::seconds(1);
      for (int seat = 0; seat < size; ++seat)
        entries[seat].Pump(mailboxes[seat], false, false, "Player " + std::to_string(seat + 1), now);
      sdk.Tick();
    }
  };
  tick(3);
  entries[0].Command("start", false);
  tick(3);
  for (int id = 0; id < size - 1; ++id) {
    const auto bracket = Bracket::Decode(sdk.attrs.at("tour_bracket"));
    CHECK(bracket && bracket->matches()[id].phase == Phase::kReady);
    const auto seats = bracket->matches()[id].seats;
    const int a = seats[0], b = seats[1];
    entries[a].Command("ready", false);
    entries[b].Command("ready", false);
    tick(3);
    auto first = entries[a].Opponent();
    auto second = entries[b].Opponent();
    CHECK(first && second && first->both_ready && second->both_ready && first->token == second->token);
    CHECK(first->first && !second->first && first->peer == &ids[b] && second->peer == &ids[a]);
    if (id == 0) {
      entries[a].ReportOutcome(*first, 0, Verdict::kFirst);
      entries[b].ReportOutcome(*second, 0, Verdict::kSecond);
      tick(4);
      CHECK(Bracket::Decode(sdk.attrs.at("tour_bracket"))->matches()[0].phase == Phase::kDisputed);
      entries[0].Command("retry 0", false);
      tick(3);
      CHECK(!entries[a].Opponent()->both_ready);
      entries[a].Command("ready", false);
      entries[b].Command("ready", false);
      tick(3);
      first = entries[a].Opponent();
      second = entries[b].Opponent();
      CHECK(first && second && first->attempt == 2 && second->attempt == 2 && first->both_ready && second->both_ready);
      const auto disconnected = sdk.members.extract(&ids[b]);
      tick(3);
      CHECK(Bracket::Decode(sdk.attrs.at("tour_bracket"))->matches()[0].phase == Phase::kInterrupted);
      CHECK(entries[0].CanInvite(&ids[b]));
      sdk.members[disconnected.key()] = disconnected.mapped();
      entries[0].Command("retry 0", false);
      tick(2);
      entries[a].Command("ready", false);
      entries[b].Command("ready", false);
      tick(3);
      first = entries[a].Opponent();
      second = entries[b].Opponent();
      CHECK(first && second && first->attempt == 3 && second->attempt == 3 && first->both_ready && second->both_ready);
    }
    for (int game = 0; game < 2; ++game) {
      entries[a].ReportOutcome(*first, game, Verdict::kFirst);
      tick(2);
      CHECK(Bracket::Decode(sdk.attrs.at("tour_bracket"))->matches()[id].score[0] == game);
      entries[b].ReportOutcome(*second, game, Verdict::kFirst);
      tick(4);
      CHECK(Bracket::Decode(sdk.attrs.at("tour_bracket"))->matches()[id].score[0] == game + 1);
    }
    CHECK(entries[a].SeriesClosed(*first) && entries[b].SeriesClosed(*second));
  }
  CHECK(Bracket::Decode(sdk.attrs.at("tour_bracket"))->champion() == 0);
  entries[0].Close();
  sdk.Tick();
  tick(6);
  for (const auto& player : entries) CHECK(player.id().empty());
}

void SimulateCasual() {
  using namespace ssf2t::online;
  EOS_LobbyHandle sdk;
  sdk.bucket = CasualLobbyBucket("mock");
  sdk.capacity = 6;
  std::array<EOS_ProductUserIdDetails, 7> ids;
  for (size_t i = 0; i < ids.size(); ++i) ids[i].text = std::string(31, '0') + char('0' + i);
  sdk.owner = &ids.front();
  EOS_Lobby_LocalRTCOptions muted{};
  muted.ApiVersion = EOS_LOBBY_LOCALRTCOPTIONS_API_LATEST;
  muted.bLocalAudioDeviceInputStartsMuted = EOS_TRUE;
  const auto private_room = MakeCasualLobbyOptions(sdk.owner, sdk.bucket.c_str(), 9, true, &muted);
  const auto public_room = MakeCasualLobbyOptions(sdk.owner, sdk.bucket.c_str(), 4, false, nullptr);
  CHECK(private_room.MaxLobbyMembers == 6 && private_room.PermissionLevel == EOS_LPL_INVITEONLY);
  CHECK(private_room.bEnableRTCRoom && private_room.bDisableHostMigration && private_room.bAllowInvites);
  CHECK(private_room.RTCRoomJoinActionType == EOS_ELobbyRTCRoomJoinActionType::EOS_LRRJAT_ManualJoin);
  CHECK(public_room.MaxLobbyMembers == 4 && public_room.PermissionLevel == EOS_LPL_PUBLICADVERTISED);
  CHECK(!public_room.bEnableRTCRoom && !public_room.LocalRTCOptions);

  CasualRoom room(sdk.id, ids[0].text, sdk.capacity);
  for (size_t i = 0; i < 6; ++i) sdk.members[&ids[i]] = {};
  EOS_LobbyDetailsHandle details{sdk};
  CHECK(!ReadCasualMembers(&details, room, "other-version"));
  CHECK(ReadCasualMembers(&details, room, sdk.bucket) && room.Count() == 6);
  CHECK(room.Queue().empty());
  details.copy.members[&ids[6]] = {};
  CHECK(!ReadCasualMembers(&details, room, sdk.bucket) && room.Count() == 6);
  details.copy.members.erase(&ids[6]);

  std::array<uint64_t, 3> last{};
  details.copy.members[&ids[0]]["casual_seat_v1"] = "1:queue";
  details.copy.members[&ids[1]]["casual_seat_v1"] = "1:queue_again";
  details.copy.members[&ids[2]]["casual_seat_v1"] = "1:queue";
  for (size_t i = 0; i < last.size(); ++i) {
    CHECK(ApplyCasualSeatRequest(&details, room, &ids[i], last[i]));
    CHECK(!ApplyCasualSeatRequest(&details, room, &ids[i], last[i]));
  }
  CHECK(room.StartNext(ids[0].text));
  const auto fight = *room.CurrentFight();
  CHECK(fight.players[1] == ids[1].text);
  CHECK(room.Finish(fight.id, ids[0].text));
  CHECK(room.Queue() == std::vector<std::string>({ids[2].text, ids[1].text}));
  CHECK(room.StartNext(ids[0].text));
  details.copy.members.erase(&ids[2]);
  details.copy.members[&ids[6]] = {};
  CHECK(ReadCasualMembers(&details, room, sdk.bucket));
  CHECK(!room.CurrentFight() && room.Open() && room.IsMember(ids[6].text));
  CHECK(!ApplyCasualSeatRequest(&details, room, &ids[2], last[2]));
  details.copy.owner = &ids[3];
  CHECK(!ReadCasualMembers(&details, room, sdk.bucket));
}

void SimulateCasualBridge(const std::filesystem::path& directory) {
  using ssf2t::online::EosCasualLobby;
  using ssf2t::online::EosMenuMailbox;
  EOS_LobbyHandle lobby;
  EOS_P2PHandle p2p;
  std::array<EOS_ProductUserIdDetails, 7> ids;
  std::array<EosCasualLobby, 7> bridges;
  std::array<unsigned, 7> command{}, state{}, chat{}, chat_command{};
  std::array<std::string, 7> view;
  std::string match;
  std::optional<EosCasualLobby::Duel> stream_duel;
  std::vector<EosMenuMailbox> mailboxes;
  command.fill(1);
  state.fill(1);
  chat.fill(1);
  chat_command.fill(1);
  for (size_t i = 0; i < bridges.size(); ++i) {
    ids[i].text = std::string(31, '0') + char('0' + i);
    bridges[i].Configure(&lobby, &p2p, &ids[i], "mock", true);
    const auto folder = directory / std::to_string(i);
    std::filesystem::create_directories(folder);
    mailboxes.emplace_back(folder);
  }
  auto now = EosCasualLobby::Clock::now();
  const auto tick = [&](int steps = 4) {
    for (int step = 0; step < steps; ++step) {
      now += std::chrono::seconds(1);
      for (size_t i = 0; i < bridges.size(); ++i) {
        const bool source = i == 1 && stream_duel.has_value();
        bridges[i].Pump(mailboxes[i], now, source ? &*stream_duel : nullptr, source ? std::string_view(match) : std::string_view{});
        std::string wire;
        while (mailboxes[i].Take("casual-state", wire, state[i])) view[i] = std::move(wire);
      }
      lobby.Tick();
    }
  };
  const auto request = [&](size_t i, std::string_view text) {
    CHECK(mailboxes[i].Send("casual-command", text, command[i]));
  };

  request(0, R"({"op":"host","capacity":6,"private":true})");
  tick();
  CHECK(bridges[0].Id() == lobby.id && lobby.permission == EOS_LPL_INVITEONLY);
  request(1, R"({"op":"search"})");
  tick();
  CHECK(view[1].find(R"("rooms":[])") != std::string::npos);
  request(0, R"({"op":"leave","id":"simulation"})");
  tick(6);
  CHECK(bridges[0].Id().empty() && lobby.members.empty());
  lobby.id = "mixed";
  CHECK(!bridges[0].HostPlayerMatch({7, 0}));
  CHECK(!bridges[0].HostPlayerMatch({4, 4}));
  CHECK(bridges[0].HostPlayerMatch({4, 2}));
  tick(6);
  CHECK(lobby.permission == EOS_LPL_PUBLICADVERTISED && lobby.capacity == 2);
  lobby.members[&ids[1]] = {};
  tick(8);
  CHECK(lobby.permission == EOS_LPL_INVITEONLY && lobby.capacity == 4);
  lobby.members.erase(&ids[1]);
  tick(8);
  CHECK(lobby.permission == EOS_LPL_PUBLICADVERTISED && lobby.capacity == 2);
  bridges[0].Leave();
  tick(6);
  CHECK(bridges[0].Id().empty() && lobby.members.empty());
  lobby.id = "test-public";

  request(0, R"({"op":"host","capacity":6,"private":false})");
  tick();
  for (size_t i = 1; i < bridges.size(); ++i) request(i, R"({"op":"search"})");
  tick();
  CHECK(view[6].find("test-public") != std::string::npos);
  for (size_t i = 1; i < bridges.size(); ++i) request(i, R"({"op":"join","id":"test-public"})");
  tick(6);
  CHECK(lobby.members.size() == 6 && bridges[6].Id().empty());
  CHECK(view[1].find(R"("authoritative":true)") != std::string::npos);
  CHECK(view[1].find(ids[5].text) != std::string::npos);
  CHECK(lobby.attrs.empty());  // No identities, seat assignment or queue in search attributes.

  request(1, R"({"op":"queue","id":"test-public"})");
  tick();
  request(2, R"({"op":"queue_again","id":"test-public"})");
  tick();
  request(0, R"({"op":"assign","id":"test-public"})");
  tick();
  CHECK(view[5].find(R"("fight":1)") != std::string::npos);
  const auto first = bridges[1].AssignedDuel();
  const auto second = bridges[2].AssignedDuel();
  CHECK(first && first->first && first->peer == &ids[2] && first->Token() == "test-public:1");
  CHECK(second && !second->first && second->peer == &ids[1] && second->id == first->id);
  CHECK(!bridges[0].AssignedDuel() && !bridges[5].AssignedDuel() && !bridges[6].AssignedDuel());
  CHECK(!bridges[5].ReportLocal(*first, 2));
  CHECK(mailboxes[5].Send("casual-chat-send", R"({"id":"test-public","text":"Spectator message"})", chat_command[5]));
  tick();
  std::string line;
  for (size_t i = 0; i < 6; ++i) {
    CHECK(mailboxes[i].Take("casual-chat", line, chat[i]));
    CHECK(line.find("Spectator message") != std::string::npos && line.find(ids[5].text) != std::string::npos);
  }
  CHECK(!mailboxes[6].Take("casual-chat", line, chat[6]));
  {
    using ssf2t::netplay::SpectatorBlock;
    using ssf2t::netplay::SpectatorStream;
    match = "0000000000000001";
    stream_duel = first;
    unsigned sent = 1;
    const auto publish = [&](size_t count) {
      for (size_t i = 0; i < count; ++i) {
        SpectatorBlock block;
        block.first = (sent - 1) * SpectatorStream::kInterval;
        if (!block.first) block.start = std::string(507, char(0x8f));
        block.start_checksum = sent - 1;
        block.end_checksum = sent;
        block.inputs[0] = {0x1234, 0};
        CHECK(mailboxes[1].Send("spectator-publish-" + match, SpectatorStream::Encode(1, block), sent));
      }
    };
    publish(6);
    tick(3);    // fighters have already published confirmed frames when the observers opt in.
    p2p.replay_drops = 3;
    p2p.reorder_replay = true;
    for (size_t index : {0u, 2u, 3u, 4u, 5u})
      request(index, R"({"op":"spectate","id":"test-public"})");
    tick(14);
    unsigned target_seq = 1;
    CHECK(!mailboxes[2].Take("spectator-target", line, target_seq));
    CHECK(mailboxes[3].Take("spectator-target", line, target_seq) && line == lobby.id + ":1");
    const size_t room_bytes = lobby.id.size() + 1;
    std::array<unsigned, 7> received{};
    received.fill(1);
    const auto drain = [&](size_t index, uint64_t epoch, size_t count, uint32_t initial) {
      for (size_t i = 0; i < count; ++i) {
        CHECK(mailboxes[index].TakeBytes("spectator-receive", line, received[index],
                                         room_bytes + SpectatorStream::kMaxPacket));
        CHECK(line.starts_with(lobby.id) && line[lobby.id.size()] == '\0');
        const auto packet = SpectatorStream::Decode(std::string_view(line).substr(room_bytes));
        CHECK(packet && packet->block && packet->fight == epoch);
        CHECK(packet->block->start == (packet->first ? std::string{} : std::string(507, char(0x8f))));
        CHECK(packet->first == (initial + i) * SpectatorStream::kInterval &&
              packet->block->inputs[0][0] == 0x1234);
      }
    };
    for (size_t viewer : {0u, 3u, 4u}) drain(viewer, 1, 6, 0);
    CHECK(!mailboxes[2].TakeBytes("spectator-receive", line, received[2], room_bytes + SpectatorStream::kMaxPacket));
    publish(14);
    tick(16);
    for (size_t viewer : {0u, 3u, 4u}) drain(viewer, 1, 14, 6);
    drain(5, 1, 16, 0);  // its stalled mailbox never held back anybody else
    tick(6);
    drain(5, 1, 4, 16);
    request(3, R"({"op":"queue","id":"test-public"})");
    tick();
    request(5, R"({"op":"result","id":"test-public","fight":1,"outcome":2})");
    CHECK(bridges[1].ReportLocal(*first, 1));
    tick();
    CHECK(view[5].find(R"("fight":1)") != std::string::npos);
    CHECK(bridges[2].ReportLocal(*second, 1));
    tick(5);
    CHECK(view[5].find(R"("fight":2)") != std::string::npos);
    match = "0000000000000002";
    stream_duel = bridges[1].AssignedDuel();
    sent = 1;
    publish(3);
    tick(10);
    drain(5, 2, 3, 0);
    CHECK(!mailboxes[3].TakeBytes("spectator-receive", line, received[3], room_bytes + SpectatorStream::kMaxPacket));
    CHECK(bridges[3].AssignedDuel() && bridges[3].AssignedDuel()->id.number == 2);
    CHECK(!bridges[1].ReportLocal(*first, 2));
    CHECK(!bridges[2].AssignedDuel());
  }
  request(1, R"({"op":"leave","id":"test-public"})");
  tick(6);
  CHECK(bridges[0].Id() == lobby.id && bridges[1].Id().empty());
  CHECK(view[5].find(R"("fight":1)") == std::string::npos);
  request(0, R"({"op":"leave","id":"test-public"})");
  tick(6);
  for (auto& bridge : bridges) CHECK(bridge.Id().empty());
}

void SimulateNativeLateRotation(const std::filesystem::path& directory) {
  using ssf2t::online::EosCasualLobby;
  using ssf2t::online::EosMenuMailbox;
  EOS_LobbyHandle lobby;
  EOS_P2PHandle p2p;
  std::array<EOS_ProductUserIdDetails, 3> ids;
  std::array<EosCasualLobby, 3> bridges;
  std::vector<EosMenuMailbox> boxes;
  std::array<unsigned, 3> orders{1, 1, 1};
  std::array<std::optional<EosCasualLobby::NativePair>, 3> changed;
  lobby.id = "native-late-rotation"; lobby.bucket = "native-test";
  lobby.owner = &ids[0]; lobby.capacity = 6;
  lobby.permission = EOS_LPL_PUBLICADVERTISED;
  for (size_t i = 0; i < 3; ++i) {
    ids[i].text = std::string(12, char('a' + i)) + std::string(20, '0');
    bridges[i].Configure(&lobby, &p2p, &ids[i], "mock", false);
    std::filesystem::create_directories(directory / std::to_string(i));
    boxes.emplace_back(directory / std::to_string(i));
  }
  lobby.members[&ids[0]] = {}; lobby.members[&ids[1]] = {};
  for (size_t i = 0; i < 2; ++i)
    CHECK(bridges[i].AttachPlayerMatch(lobby.id, lobby.bucket, {6, 0}, i == 0));
  auto now = EosCasualLobby::Clock::now();
  auto tick = [&](int count) {
    for (int step = 0; step < count; ++step) {
      now += std::chrono::milliseconds(250);
      for (size_t i = 0; i < 3; ++i) {
        bridges[i].Pump(boxes[i], now);
        auto pair = bridges[i].TakeNativePair(boxes[i], now, i < 2 ? &ids[1-i] : nullptr);
        if (pair) changed[i] = pair;
      }
      lobby.Tick();
    }
  };
  tick(8);
  // The existing initial duel handshake has already agreed these roles.
  for (size_t i = 0; i < 2; ++i) {
    bridges[i].RememberNativeDuel(nullptr, &ids[1]);
    bridges[i].RememberNativeDuel(&ids[0], &ids[0]);
    bridges[i].RememberNativeDuel(&ids[0], &ids[1]);
  }
  lobby.members[&ids[2]] = {};
  CHECK(bridges[2].AttachPlayerMatch(lobby.id, lobby.bucket, {6, 0}, false));
  tick(8);
  // A duplicate/new handshake must not replace the established pair.
  bridges[0].RememberNativeDuel(&ids[0], &ids[2]);
  bridges[2].RememberNativeDuel(&ids[0], &ids[1]);
  auto order = [&](size_t observer, size_t first, size_t second) {
    std::string wire = lobby.id + ':';
    for (size_t player : {first, second}) {
      const auto id = ssf2t::online::PlayerMatchXuid("EOS-" + ids[player].text.substr(0, 12));
      for (int n = 7; n >= 0; --n) wire.push_back(char(id >> (8*n)));
    }
    CHECK(boxes[observer].Send("vdp-pair", wire, orders[observer]));
  };
  order(0, 0, 2); order(2, 0, 2);
  tick(12);  // Outgoing fighter 1 is still on Results.
  CHECK(!changed[0] && !changed[1] && !changed[2]);
  order(1, 0, 2);
  tick(16);
  for (const auto& pair : changed)
    CHECK(pair && pair->first == &ids[0] && pair->second == &ids[2]);
  changed = {};
  order(0, 0, 1); order(1, 0, 1);
  tick(12);
  CHECK(!changed[0] && !changed[1] && !changed[2]);
  order(2, 0, 1);
  tick(16);
  for (const auto& pair : changed)
    CHECK(pair && pair->first == &ids[0] && pair->second == &ids[1]);
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  if (std::string_view(argv[1]) == "--native-rotation") {
    SimulateNativeLateRotation(std::filesystem::temp_directory_path() / ("hdremix-native-" + std::to_string(stamp)));
    std::cout << "Native room: late third member and delayed Results rotation passed\n";
    return 0;
  }
  SimulateCasual();
  if (std::string_view(argv[1]) == "--casual") {
    SimulateCasualBridge(std::filesystem::temp_directory_path() / ("hdremix-casual-" + std::to_string(stamp)));
    std::cout << "EOS simulation: private and public Casual, six seats, mixed reservations, queue assignment and chat passed\n";
    return 0;
  }
  const auto directory = std::filesystem::path(argv[1]) / std::to_string(stamp);
  CHECK(!std::filesystem::exists(directory));
  SimulateCasualBridge(directory / "casual");
  Simulate(4, directory / "four");
  Simulate(8, directory / "eight");
  std::cout << "EOS coordinator simulation: full 4 and 8 seat tournaments, FT2, disagreement, retry and shutdown passed\n";
}
