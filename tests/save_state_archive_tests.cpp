#include "save_states/archive.h"
#include "save_states/input_journal.h"
#include "updater/sha256.h"

#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

using namespace ssf2t::save_states;
namespace fs = std::filesystem;

Archive Fixture() {
  Archive a;
  a.metadata.frames = 1201;
  a.metadata.utc_seconds = 1798488000;
  a.metadata.character = {17, 18};
  a.metadata.colour = {8, 4};
  a.metadata.campaign = 9;
  a.metadata.score = 123456;
  a.metadata.difficulty = 3;
  a.metadata.game.fill(0x12); a.metadata.implementation.fill(0x34);
  a.metadata.configuration.fill(0x56); a.metadata.initial_state.fill(0x78); a.metadata.final_state.fill(0x9a);
  a.random_state[0] = 0x12345678; a.random_state[32] = 7;
  InputWriter journal(16384);
  FrameInput frame{};
  for (unsigned tick = 1; tick <= a.metadata.frames; ++tick) {
    frame[1] = tick >= 120 && tick < 132 ? 0x1000 : 0;
    frame[14] = tick % 17;
    frame[kStartOwnerField] = tick % 5;
    assert(journal.Append(frame));
  }
  a.input_journal.assign(journal.bytes().begin(), journal.bytes().end());
  a.asset_barriers = {600};
  a.checkpoints = {{601, a.metadata.initial_state}, {1201, a.metadata.final_state}};
  return a;
}
void Resign(std::vector<uint8_t>& bytes) {
  trg::update::Sha256 hash;
  hash.Update(bytes.data(), bytes.size() - 32);
  const auto digest = hash.Final();
  std::copy(digest.begin(), digest.end(), bytes.end() - 32);
}
int main(int argc, char** argv) {
  std::string error;
  const auto a = Fixture();
  auto bytes = Encode(a, error);
  assert(error.empty() && bytes.size() == 344 + a.input_journal.size() + 4 + 72 + 32);
  assert(Decode(bytes, error) == a && error.empty());
  assert(bytes[336] == 0 && bytes[339] == 1);  // one asset barrier, big endian
  assert(bytes[200] == 0x12 && bytes[203] == 0x78);  // RNG word, big endian
  for (size_t length = 0; length < bytes.size(); ++length)
    assert(!Decode(std::span(bytes).first(length), error));
  for (size_t at : {size_t(0), size_t(39), size_t(350), bytes.size() - 1}) {
    auto broken = bytes; broken[at] ^= 1; assert(!Decode(broken, error));
  }
  auto wrong_version = bytes; wrong_version[11] = 2; Resign(wrong_version);
  assert(!Decode(wrong_version, error) && error == "Unsupported save-state format");
  auto excessive = bytes;
  for (int i = 332; i < 336; ++i) excessive[i] = 0xff;
  Resign(excessive); assert(!Decode(excessive, error));
  auto trailing = bytes; trailing.insert(trailing.end() - 32, 0); Resign(trailing);
  assert(!Decode(trailing, error));
  auto invalid = a; invalid.input_journal.clear(); assert(Encode(invalid, error).empty());
  invalid = a; invalid.input_journal[0] = 255; assert(Encode(invalid, error).empty());
  invalid = a; invalid.metadata.frames += 1; assert(Encode(invalid, error).empty());
  invalid = a; invalid.asset_barriers = {0}; assert(Encode(invalid, error).empty());
  invalid = a; invalid.checkpoints.back().frame = a.metadata.frames + 1; assert(Encode(invalid, error).empty());
  invalid = a; invalid.metadata.mode = Mode(3); assert(Encode(invalid, error).empty());
  auto current = a.metadata;
  assert(Compatible(a.metadata, current));
  current.architecture = Architecture::kArm64; assert(!Compatible(a.metadata, current));
  current = a.metadata; current.implementation[0] ^= 1; assert(!Compatible(a.metadata, current));
  current = a.metadata; current.game[0] ^= 1; assert(!Compatible(a.metadata, current));
  current = a.metadata; current.configuration[0] ^= 1; assert(!Compatible(a.metadata, current));
  assert(!Allowed({}));
  Context offline; offline.known_offline = true;
  const auto folder = fs::temp_directory_path() / ("hdr-state-test-" +
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  Store store(folder);
  for (auto field : {&Context::lobby, &Context::queue, &Context::spectator, &Context::match,
                     &Context::ranked, &Context::tournament, &Context::connecting}) {
    auto online = offline; online.*field = true;
    assert(!store.Save(0, a, online, error));
    assert(!store.Load(0, online, error));
  }
  assert(!fs::exists(folder));
  assert(!store.Save(kSlotCount, a, offline, error) && store.Path(kSlotCount).empty());
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) assert(store.Save(slot, a, offline, error));
  // A new Store object reads only persistent data, without a cached Archive.
  Store reopened(folder);
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) assert(reopened.Load(slot, offline, error) == a);
  auto direct = a;
  direct.input_journal.clear(); direct.asset_barriers.clear(); direct.checkpoints.clear();
  direct.guest_snapshot.resize(237252, 0x52);
  trg::update::Sha256 state_hash;
  state_hash.Update(direct.guest_snapshot.data(), direct.guest_snapshot.size());
  direct.metadata.final_state = state_hash.Final();
  auto direct_bytes = Encode(direct, error);
  assert(error.empty() && direct_bytes[11] == kDirectFormatVersion);
  assert(Decode(direct_bytes, error) == direct);
  // A direct snapshot has no six-hour input timeline. The native title's
  // unsigned frame counter may already exceed that limit when Arcade starts.
  for (auto frame : {kMaxFrames + 1, UINT32_MAX}) {
    auto long_running = direct; long_running.metadata.frames = frame;
    const auto encoded = Encode(long_running, error);
    assert(encoded.size() == direct_bytes.size());
    assert(Decode(encoded, error) == long_running);
  }
  auto legacy_too_long = a; legacy_too_long.metadata.frames = kMaxFrames + 1;
  assert(Encode(legacy_too_long, error).empty());
  auto left_cpu = direct; left_cpu.metadata.cpu_side = 0;
  assert(Decode(Encode(left_cpu, error), error) == left_cpu);
  for (auto length : {size_t(0), size_t(343), direct_bytes.size() - 1})
    assert(!Decode(std::span(direct_bytes).first(length), error));
  auto broken_direct = direct_bytes; broken_direct[400] ^= 1;
  assert(!Decode(broken_direct, error));
  Resign(broken_direct); // outer integrity alone cannot validate a changed snapshot
  assert(!Decode(broken_direct, error));
  auto mixed = direct; mixed.input_journal = a.input_journal;
  assert(Encode(mixed, error).empty());
  assert(store.Save(9, direct, offline, error));
  assert(Store(folder).Load(9, offline, error) == direct);
  auto direct_online = offline; direct_online.spectator = true;
  assert(!store.Save(9, direct, direct_online, error));
  assert(store.Load(9, offline, error) == direct);
  auto updated = a; updated.metadata.score = 999;
#ifdef _WIN32
  HANDLE locked = CreateFileW(store.Path(0).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  assert(locked != INVALID_HANDLE_VALUE);
  assert(!store.Save(0, updated, offline, error));
  CloseHandle(locked);
  assert(store.Load(0, offline, error) == a);  // failed replacement leaves the old slot
#endif
  assert(store.Save(0, updated, offline, error));
  assert(store.Load(0, offline, error) == updated);
  assert(store.Load(1, offline, error) == a);
  std::ofstream(store.Path(2), std::ios::binary | std::ios::trunc).write("partial", 7);
  assert(!store.Load(2, offline, error));
  for (const auto& file : fs::directory_iterator(store.Path(0).parent_path()))
    assert(file.path().extension() == ".hdrstate");
  if (argc == 2) {
    std::ofstream vector(argv[1], std::ios::binary);
    vector.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    assert(vector.good());
  }
  // Only this test's freshly created, unique directory is removed.
  assert(fs::equivalent(folder.parent_path(), fs::temp_directory_path()));
  fs::remove_all(folder);
  std::cout << "Save-state archive: integrity, bounds, compatibility, online denial, ten slots and atomic replacement passed\n";
}
