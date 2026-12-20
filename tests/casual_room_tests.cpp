#include "online/casual_room.h"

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
  // EOS callbacks are serialized. Exercise every ordering of eight joins
  // competing for the seven places still available after the owner.
  std::array<std::string_view, 8> incoming{"A", "B", "C", "D", "E", "F", "G", "H"};
  do {
    CasualRoom room("room", "owner", 8);
    for (size_t i = 0; i < 7; ++i) {
      Check(room.Join(incoming[i]) == Join::kJoined, "admit the first seven guests");
      Check(room.Join(incoming[i]) == Join::kAlreadyMember, "ignore duplicate member callbacks");
    }
    Check(room.Join(incoming.back()) == Join::kFull && room.Count() == 8, "cap the room at eight");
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

}  // namespace

int main() {
  TestConcurrentJoinOrder();
  TestRotation();
  CasualRoom pair("pair", "owner", 2);
  Check(pair.Join("one") == Join::kJoined && pair.Join("two") == Join::kFull, "honor a smaller room capacity");
  std::cout << "Casual room: " << checks << " checks passed\n";
}
