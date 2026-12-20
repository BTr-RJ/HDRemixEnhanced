#include "netplay/spectator_checkpoint.h"
#include "online/casual_room.h"
#include "online/secret_characters.h"

#include <array>
#include <cstdlib>
#include <iostream>

namespace {

using ssf2t::online::CasualRoom;
using Join = CasualRoom::JoinResult;
using Role = CasualRoom::Role;

size_t checks = 0;

void Check(bool condition, const char* message) {
  ++checks;
  if (condition) return;
  std::cerr << "Casual room test failed: " << message << '\n';
  std::exit(EXIT_FAILURE);
}

void TestConcurrentJoinOrder() {
  // EOS callbacks are serialized. Exercise every ordering of six joins
  // competing for the five places still available after the owner.
  std::array<std::string_view, 6> incoming{"A", "B", "C", "D", "E", "F"};
  do {
    CasualRoom room("room", "owner", 8);
    for (size_t i = 0; i + 1 < incoming.size(); ++i) {
      Check(room.Join(incoming[i]) == Join::kJoined, "admit the first five guests");
      Check(room.Join(incoming[i]) == Join::kAlreadyMember, "ignore duplicate member callbacks");
    }
    Check(room.Join(incoming.back()) == Join::kFull && room.Count() == 6, "cap TU023 rooms at six even for old eight-seat requests");
    Check(room.Queue().empty(), "joining the room alone never queues a spectator");
    Check(room.Leave(incoming[1]) && room.Join(incoming.back()) == Join::kJoined, "reuse an open slot");
  } while (std::ranges::next_permutation(incoming).found);
}

void TestRotation() {
  CasualRoom room("rotation", "owner", 8);
  Check(room.Join("challenger") == Join::kJoined && room.Join("next") == Join::kJoined, "available challengers");
  Check(room.SetQueued("owner", true) && room.SetQueued("challenger", true) &&
            room.SetQueued("next", true) && room.SetQueued("next", true),
        "opt in and ignore repeated queue actions");
  Check(!room.SetQueued("stranger", true) && !room.StartNext("challenger"), "restrict actions to authorized roles");
  Check(room.StartNext("owner"), "start the first fight");
  const auto first = *room.CurrentFight();
  Check(first.players == std::array<std::string, 2>{"owner", "challenger"}, "assign only the first two players");
  Check(room.Join("late") == Join::kJoined && room.Members().back().role == Role::kWatching,
        "admit a spectator during a fight");
  Check(!room.SetQueued("challenger", true) && !room.Finish(first.id, "late"), "exclude fighters from the queue and spectators from results");
  Check(room.SetRequeueOnLoss("challenger", true), "opt in to requeue after a loss");
  Check(room.Finish(first.id, "owner") && room.Queue() == std::vector<std::string>{"next", "challenger"},
        "put the losing player after waiting challengers");
  Check(room.Members().front().role == Role::kWaitingForChallenger, "win keeps the seat without an active fight");
  Check(room.StartNext("owner") && room.CurrentFight()->players[1] == "next", "rotate without changing room");
  const auto second = *room.CurrentFight();
  Check(!room.Finish(first.id, "owner") && !room.Cancel({"old_room", second.id.number}),
        "discard late callbacks from another fight or room");
  Check(room.Leave("late") && room.CurrentFight()->id == second.id, "leaving observation does not affect fighters");
  Check(room.Leave("next") && !room.CurrentFight() && room.Open(), "release the assignment when a guest disconnects");
  Check(room.StartNext("owner") && room.CurrentFight()->players[1] == "challenger", "assign a new fight after disconnect");
  Check(room.CurrentFight()->id.number > second.id.number, "never reuse fight IDs");
  Check(room.Cancel(room.CurrentFight()->id) && room.Queue() == std::vector<std::string>{"owner", "challenger"},
        "recover original assignment order after start failure");
  Check(room.SetQueued("owner", false) && !room.StartNext("owner"), "a single contender cannot start a fight");
  Check(room.Join("late") == Join::kJoined && room.SetQueued("late", true) && room.StartNext("owner"),
        "the room owner can coordinate two other fighters");
  Check(room.CurrentFight()->players == std::array<std::string, 2>{"challenger", "late"}, "spectating owner has no fighter slot");
  const auto final_fight = *room.CurrentFight();
  Check(room.Leave("owner") && !room.Open() && !room.CurrentFight() && room.Queue().empty(),
        "close safely when the owner disconnects");
  Check(room.Join("returning") == Join::kClosed && !room.Finish(final_fight.id, "late"),
        "reject late join and result callbacks after close");
}

void TestSpectatorRecovery() {
  using Buffer = ssf2t::netplay::SpectatorInputBuffer;
  using Receive = Buffer::Receive;
  Buffer viewer;
  const CasualRoom::FightId fight{"room", 5};
  const std::array<Buffer::FrameInputs, 2> inputs{{{0x0020, 0}, {0, 0x2000}}};
  Check(viewer.Insert(fight, 100, inputs) == Receive::kOldFight, "ignore input until a starting point is loaded");
  viewer.Begin(fight, 100);
  Check(viewer.Insert({"room", 4}, 100, inputs) == Receive::kOldFight, "discard an earlier fight's packets");
  Check(viewer.Insert(fight, 102, inputs) == Receive::kAccepted && !viewer.Pop(), "buffer out-of-order input without predicting");
  Check(viewer.Insert(fight, 102, inputs) == Receive::kAccepted, "accept exact retransmissions");
  const std::array<Buffer::FrameInputs, 2> conflict{{{0x0200, 0}, {0, 0x8000}}};
  Check(viewer.Insert(fight, 101, conflict) == Receive::kConflict && !viewer.Pop(), "reject a conflicting batch atomically");
  Check(viewer.Insert(fight, 100, inputs) == Receive::kAccepted, "fill the missing frames");
  for (int i = 0; i < 2; ++i) {
    for (const auto& frame : inputs) Check(viewer.Pop() == frame, "consume the two fighters' exact inputs in order");
  }
  Check(!viewer.Pop() && viewer.NextFrame() == 104, "pause when the viewer runs out of current input");
  Check(viewer.Insert(fight, 104 + Buffer::kWindow - 1, inputs) == Receive::kNeedStartingPoint,
        "a stalled viewer requests recovery instead of blocking the simulation");
  viewer.Begin(fight, 800);
  Check(!viewer.Pop() && viewer.Insert(fight, 100, inputs) == Receive::kAccepted && !viewer.Pop(),
        "ignore old frames after recovery at a new starting point");
  Check(viewer.Insert(fight, 800, inputs) == Receive::kAccepted && viewer.Pop() == inputs[0], "resume from the recovered frame");
  viewer.Begin({"room", 6}, 0);
  Check(!viewer.Pop() && viewer.Insert(fight, 0, inputs) == Receive::kOldFight, "rotation flushes the prior fight");
}

void TestRosterAfterRotation() {
  using ssf2t::online::EffectiveSecrets;
  using ssf2t::online::SecretCapabilities;
  using ssf2t::online::SecretSet;

  CasualRoom room("roster", "watching owner", 8);
  const std::array<std::string, 3> names{"first", "second", "third"};
  const std::array capabilities{
      SecretCapabilities{SecretSet::FromBits(7), SecretSet::FromBits(7)},
      SecretCapabilities{SecretSet::FromBits(7), SecretSet::FromBits(1)},
      SecretCapabilities{SecretSet::FromBits(7), SecretSet::FromBits(6)},
  };
  for (const auto& name : names)
    Check(room.Join(name) == Join::kJoined && room.SetQueued(name, true), "queue for roster test");

  const auto roster = [&] {
    const auto& players = room.CurrentFight()->players;
    const auto first = std::ranges::find(names, players[0]) - names.begin();
    const auto second = std::ranges::find(names, players[1]) - names.begin();
    Check(first < 3 && second < 3, "assignments contain the two known fighters only");
    return EffectiveSecrets(capabilities[first], capabilities[second]);
  };
  Check(room.StartNext("watching owner") && roster().Bits() == 1, "waiting players do not restrict Akuma");
  Check(room.Finish(room.CurrentFight()->id, "first") && room.StartNext("watching owner") && roster().Bits() == 6,
        "renegotiate availability for the rotated opponents using the existing rule");
}

void TestResultAgreement() {
  using Result = CasualRoom::ReportResult;
  CasualRoom room("agreement", "owner", 8);
  for (const auto member : {"one", "two", "three"}) {
    Check(room.Join(member) == Join::kJoined && room.SetQueued(member, true), "register result test fighters");
  }
  Check(room.StartNext("owner"), "start a fight for agreement");
  const auto first = room.CurrentFight()->id;
  Check(room.Report(first, "owner", 1) == Result::kIgnored, "the spectator who owns the room cannot vote");
  Check(room.Report(first, "one", 1) == Result::kWaiting && room.CurrentFight(), "keep the fight until both report");
  Check(room.Report(first, "one", 2) == Result::kIgnored, "ignore duplicate or replaced reports");
  Check(room.Report(first, "two", 2) == Result::kDisputed && !room.CurrentFight(), "keep the room after a disagreement");
  Check(room.StartNext("owner"), "allow a retry after disagreement");
  const auto retry = room.CurrentFight()->id;
  Check(room.Report(first, "two", 1) == Result::kIgnored, "ignore late reports from the cancelled fight");
  Check(room.Report(retry, "two", 1) == Result::kWaiting && room.Report(retry, "one", 1) == Result::kAgreed,
        "accept an outcome reported by both assigned players");
  Check(room.StartNext("owner") && room.CurrentFight()->players[0] == "one" && room.CurrentFight()->players[1] == "three",
        "advance the winner and next challenger");
}

void TestPortableCheckpoint() {
  using ssf2t::netplay::SpectatorCheckpoint;
  using Result = SpectatorCheckpoint::Receive;
  SpectatorCheckpoint transfer;
  const CasualRoom::FightId fight{"checkpoint", 14};
  std::array<uint8_t, SpectatorCheckpoint::kChunkBytes + 9> portable{};
  portable.front() = 0x82;
  portable.back() = 0x4a;
  SpectatorCheckpoint::Header header{fight, 7, 1234, 1, uint32_t(portable.size())};
  header.digest = SpectatorCheckpoint::DigestOf(header, portable);
  Check(!transfer.Begin(header, fight, 6, 1) && !transfer.Begin(header, fight, 7, 2),
        "reject a different request or format");
  auto oversized = header;
  oversized.bytes = SpectatorCheckpoint::kMaxBytes + 1;
  Check(!transfer.Begin(oversized, fight, 7, 1), "reject excess checkpoint allocation");
  Check(transfer.Begin(header, fight, 7, 1), "open a bounded checkpoint transfer");
  const auto begin = std::span(portable).first(SpectatorCheckpoint::kChunkBytes);
  const auto end = std::span(portable).last(9);
  Check(transfer.Add(fight, 6, 0, begin) == Result::kIgnored, "ignore a late response from an old request");
  Check(transfer.Add(fight, 7, 1, end) == Result::kConflict, "reject misaligned chunks");
  Check(transfer.Add(fight, 7, begin.size(), end) == Result::kAccepted && transfer.Data().empty(),
        "buffer an out-of-order chunk without publishing a partial state");
  Check(transfer.Add(fight, 7, begin.size(), end) == Result::kIgnored, "accept duplicate checkpoint chunks");
  Check(transfer.Add(fight, 7, 0, begin) == Result::kComplete && std::ranges::equal(transfer.Data(), portable),
        "assemble and verify the full portable checkpoint");
  Check(!transfer.Begin(header, fight, 7, 1), "never replace the accepted transfer with a repeated header");
  header.request++;
  header.digest = SpectatorCheckpoint::DigestOf(header, portable);
  Check(transfer.Begin(header, fight, 8, 1), "request a new state after a playback gap");
  portable.back() ^= 1;
  Check(transfer.Add(fight, 8, 0, begin) == Result::kAccepted &&
            transfer.Add(fight, 8, begin.size(), end) == Result::kConflict && transfer.Data().empty(),
        "corrupted checkpoint data never reaches the simulation");
}

}  // namespace

int main() {
  TestConcurrentJoinOrder();
  TestRotation();
  TestSpectatorRecovery();
  TestRosterAfterRotation();
  TestResultAgreement();
  TestPortableCheckpoint();
  CasualRoom pair("pair", "owner", 2);
  Check(pair.Join("one") == Join::kJoined && pair.Join("two") == Join::kFull, "honor a smaller room capacity");
  std::cout << "Casual room: " << checks << " checks passed\n";
}
