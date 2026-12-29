#include "save_states/effects.h"
#include <barrier>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace ssf2t::save_states;
unsigned checks = 0;
#define CHECK(value) do { ++checks; if (!(value)) { std::cerr << "failed line " << __LINE__ << '\n'; std::abort(); } } while (0)

int main() {
  EffectsGate gate;
  unsigned writes = 0, completions = 0;
  uint32_t completed = 0;
  auto dispatch = [&](uint32_t app, uint32_t message, MessageKind kind, uint32_t overlapped) {
    const auto result = InterceptPersistentMessage(gate, app, message, kind, overlapped,
        [&](uint32_t address) { ++completions; completed = address; });
    if (!result) ++writes;
    return result;
  };
  CHECK(!gate.Active() && !gate.Begin(0));
  CHECK(!dispatch(kXgiApplication, kWriteAchievements, MessageKind::kSynchronous, 0));
  CHECK(writes == 1 && completions == 0);
  CHECK(gate.Begin(11) && !gate.Begin(12));
  gate.End(12); CHECK(gate.Active());
  for (auto message : {kWriteAchievements, kWriteSessionStats}) {
    for (auto kind : {MessageKind::kSynchronous, MessageKind::kSystemProcess, MessageKind::kIoRequest}) {
      for (auto overlap : {0u, 0x123400u}) {
        const auto before = completions;
        const auto result = dispatch(kXgiApplication, message, kind, overlap);
        CHECK(result && *result == (kind == MessageKind::kIoRequest && overlap ? kIoPending : 0));
        CHECK(writes == 1);
        CHECK(completions == before + unsigned(kind == MessageKind::kIoRequest));
        if (kind == MessageKind::kIoRequest) CHECK(completed == overlap);
      }
    }
  }
  CHECK(!dispatch(0xfa, kWriteAchievements, MessageKind::kIoRequest, 123));
  CHECK(!dispatch(kXgiApplication, 0xb0006, MessageKind::kSynchronous, 0));
  CHECK(!dispatch(kXgiApplication, 0xb0009, MessageKind::kIoRequest, 123));
  CHECK(writes == 4 && completions == 4);
  gate.End(11); CHECK(!gate.Active());
  CHECK(!dispatch(kXgiApplication, kWriteAchievements, MessageKind::kSynchronous, 0));
  CHECK(writes == 5); // Live play resumes; existing account records were never restored.
  auto profile = [&](uint32_t user, uint32_t count, uint32_t pointer, uint32_t overlap) {
    return InterceptProfileWrite(gate, user, count, pointer, overlap,
        [&](uint32_t address, uint32_t status) {
          ++completions; completed = address; CHECK(status == (user ? 1317u : 0u));
        });
  };
  CHECK(!profile(0, 1, 0x123400, 0));
  CHECK(gate.Begin(31));
  for (auto user : {0u, 1u, 0xffffffffu}) {
    for (auto overlap : {0u, 0x123800u}) {
      auto before = completions;
      CHECK(profile(user, 0, 0x123400, overlap) == 87);
      CHECK(profile(user, 1, 0, overlap) == 87);
      CHECK(completions == before);
      CHECK(profile(user, 1, 0x123400, overlap) == (overlap ? kIoPending : user ? 1317u : 0u));
      CHECK(completions == before + unsigned(overlap != 0));
      if (overlap) CHECK(completed == overlap);
    }
  }
  gate.End(31);
  CHECK(!profile(0, 1, 0x123400, 0));
  for (unsigned trial = 0; trial < 100; ++trial) {
    std::barrier start(2); bool first = false, second = false;
    std::thread a([&] { start.arrive_and_wait(); first = gate.Begin(21); });
    std::thread b([&] { start.arrive_and_wait(); second = gate.Begin(22); });
    a.join(); b.join(); CHECK(first != second);
    gate.End(first ? 22 : 21); CHECK(gate.Active());
    gate.End(first ? 21 : 22); CHECK(!gate.Active());
  }
  std::cout << checks << " checks, 0 failures\n";
}
