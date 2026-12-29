#include <fstream>
#include <iostream>
#include <iterator>
#include <filesystem>
#include <cstring>
#include "netplay/player_match_start.h"
#include "netplay/spectator_stream.h"
#include "netplay/determinism.h"

using namespace ssf2t::netplay;

std::vector<uint8_t> Read(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

uint32_t Fold(const std::vector<uint8_t>& v) {
  const auto h = Fnv1a64(v.data(), v.size());
  return uint32_t(h ^ (h >> 32));
}

// Optional private fixture. No snapshots or game data are part of the test.
int main(int argc, char** argv) {
  // Compare each fresh or rotated capture against every viewer history.
  if (argc >= 4 && std::string_view(argv[1]) == "--rotation") {
    std::vector<std::vector<uint8_t>> states;
    for (int i = 2; i < argc; ++i) states.push_back(Read(argv[i]));
    if (states.front().size() <= 0x3957f) return 26;
    // Same pair plays again before the third client joins. Check both
    // sides, retained buttons, and the transition back to fresh seats.
    for (size_t side : {0u, 0x400u}) {
      auto rematch = states.front();
      for (size_t offset : {0xa90u, 0xa92u, 0xaa4u, 0xaa6u}) {
        rematch[offset + side] = 1;
        rematch[offset + side + 1] = 3;
      }
      const auto scored = PlayerMatchStart::Encode(rematch, 3, 0, 42, 2);
      if ((!scored.starts_with("PM07") && !scored.starts_with("PM08")) || PlayerMatchStart::Read(scored + 'x')) return 27;
      states.push_back(std::move(rematch));
    }
    auto retained = states.front();
    ssf2t::StoreBE32(retained.data(), 0x389c0, 0xfc2a0700);
    retained[0x391aa] = 0x49;
    retained[0x3957f] = 0xc0;
    states.push_back(retained);
    ssf2t::StoreBE32(retained.data(), 0x389c0, 0xfc2a0701);
    if (!PlayerMatchStart::Encode(retained, 3, 0, 42, 2).empty()) return 28;
    ssf2t::StoreBE32(retained.data(), 0x389c0, 0x84b14968);
    states.push_back(retained);
    ssf2t::StoreBE32(retained.data(), 0x389c0, 0x84b14969);
    if (!PlayerMatchStart::Encode(retained, 3, 0, 42, 2).empty()) return 29;
    for (const auto& host : states) {
      SpectatorBlock block;
      block.start = PlayerMatchStart::Encode(host, 3, 0, 42, 2);
      if (block.start.empty()) return 21;
      block.start_checksum = Fold(host);
      const auto decoded = SpectatorStream::Decode(SpectatorStream::Encode(11, block));
      if (!decoded || decoded->block != block) return 22;
      for (auto viewer : states) {
        if (!PlayerMatchStart::Reconstruct(decoded->block->start, viewer)) return 23;
        if (viewer != host) {
          unsigned differences = 0;
          for (size_t i = 0; i < host.size(); ++i) if (viewer[i] != host[i]) {
            if (differences < 24) std::cerr << "start difference offset=" << std::hex << i
                << " expected=" << unsigned(host[i]) << " actual=" << unsigned(viewer[i]) << '\n';
            ++differences;
          }
          std::cerr << std::dec << "different bytes=" << differences << '\n';
          return 23;
        }
        if (PlayerMatchStart::Reconstruct(block.start.substr(0, block.start.size() - 1), viewer)) return 24;
        if (block.start.starts_with("PM06")) {
          auto invalid = block.start;
          invalid[invalid.size() - 13] = char(255);
          if (PlayerMatchStart::Reconstruct(invalid, viewer)) return 25;
        }
      }
    }
    std::cout << states.size() * states.size() << " full-state comparisons passed\n";
    return 0;
  }
  if (argc != 4 && argc != 5) return 2;
  const auto source = [&](unsigned i) { return Read(argv[1] + std::to_string(i) + ".bin"); };
  auto local = Read(argv[2]);
  const auto zero = source(0);
  SpectatorBlock block;
  block.start = PlayerMatchStart::Encode(zero, 3, 0, 0xa1b2c3d4, 7);
  const auto settings = PlayerMatchStart::Read(block.start);
  if (!settings || settings->rotation != 7 || settings->lobby_seed != 0xa1b2c3d4) return 12;
  if (block.start.empty() || block.start.size() > PlayerMatchStart::kLimit) return 3;
  if (!PlayerMatchStart::Encode(zero, 32, 0, 0, 0).empty() || !PlayerMatchStart::Encode(zero, 0, 8, 0, 0).empty()) return 4;
  block.start_checksum = Fold(zero);
  for (unsigned i = 1; i <= block.inputs.size(); ++i) {
    const auto frame = source(i);
    if (frame.size() != zero.size()) return 5;
    std::memcpy(block.inputs[i - 1].data(), frame.data() + kSimStateSize, 4);
    block.end_checksum = Fold(frame);
  }
  const auto wire = SpectatorStream::Encode(11, block);
  auto message = SpectatorStream::Decode(wire);
  if (!message || message->block != block || message->fight != 11) return 6;
  auto corrupt = wire;
  corrupt[wire.size() - 6] ^= 1;
  if (SpectatorStream::Decode(corrupt) || SpectatorStream::Decode(wire.substr(1))) return 7;
  auto bad = block.start;
  bad[bad.size() - (bad.starts_with("PM08") ? 58 : bad.starts_with("PM07") ? 52 : bad.starts_with("PM06") ? 19 : 2)] = char(255);
  auto copy = local;
  if (PlayerMatchStart::Reconstruct(bad, copy) || PlayerMatchStart::Reconstruct(bad.substr(1), copy)) return 8;
  if (!PlayerMatchStart::Reconstruct(message->block->start, local) || zero != local) return 9;
  // A real TU023 rotation retained ring slot 1 and fighter 2. Exercise
  // every legal ordinal and reject both unaligned and out-of-range values.
  auto next = zero;
  for (unsigned i = 0; i < 16; ++i) {
    for (uint32_t fighter : {0u, 0xfc2a0700u, 0xfc2a0b00u}) {
      ssf2t::StoreBE32(next.data(), 0x38968, 0xfc2aa000 + 16 * i);
      ssf2t::StoreBE32(next.data(), 0x399d8, fighter);
      next[0x399e0] = i % 2;
      if (i == 1) ssf2t::StoreBE32(next.data(), 0x389c0, 0xfc2ab000);
      const auto record = PlayerMatchStart::Encode(next, 3, 0, 42, 2);
      auto viewer = local;
      if (record.size() != block.start.size() ||
          !PlayerMatchStart::Reconstruct(record, viewer) || viewer != next) return 15;
    }
  }
  // TU023 retained this resource when the third seat became P1.
  // Only the new ordinal is legal, not an arbitrary neighbouring address.
  next = zero;
  next[0xab2] = 3;
  next[0x103ee] = 0xff;
  next[0x103ef] = 0x60;
  ssf2t::StoreBE32(next.data(), 0x389c0, 0x84b148e8);
  auto viewer = local;
  const auto record = PlayerMatchStart::Encode(next, 3, 0, 42, 2);
  if (record.size() != block.start.size() ||
      !PlayerMatchStart::Reconstruct(record, viewer) || viewer != next) return 19;
  ssf2t::StoreBE32(next.data(), 0x389c0, 0x84b148e9);
  if (!PlayerMatchStart::Encode(next, 3, 0, 42, 2).empty()) return 20;
  next = zero;
  for (uint32_t invalid : {0xfc2aa011u, 0xfc2aa100u}) {
    ssf2t::StoreBE32(next.data(), 0x38968, invalid);
    if (!PlayerMatchStart::Encode(next, 3, 0, 42, 2).empty()) return 16;
  }
  next = zero;
  ssf2t::StoreBE32(next.data(), 0x399d8, 0xfc2a0f00);
  if (!PlayerMatchStart::Encode(next, 3, 0, 42, 2).empty()) return 17;
  next = zero;
  next[0x399e0] = 2;
  if (!PlayerMatchStart::Encode(next, 3, 0, 42, 2).empty()) return 18;
  if (argc == 5) {
    auto rotated = Read(argv[4]);
    auto viewer = Read(argv[2]);
    const auto record = PlayerMatchStart::Encode(rotated, 3, 0, 42, 2);
    if (record.empty() || !PlayerMatchStart::Reconstruct(record, viewer) || rotated != viewer) return 13;
    constexpr size_t fade = 0x39ec4 - 9 - kTrailHistoryBytes - 12;
    rotated[fade + 8] ^= 1;
    if (!PlayerMatchStart::Encode(rotated, 3, 0, 42, 2).empty()) return 14;
    std::cout << "Rotated scene reconstructed byte-for-byte, unknown fade rejected\n";
  }
  block.first = 30;
  if (!SpectatorStream::Encode(11, block).empty()) return 10;
  std::ofstream out(argv[3], std::ios::binary);
  out << wire;
  if (!out) return 11;
  std::cout << "Player Match initial bytes=" << local.size() << " metadata=" << block.start.size()
            << " packet=" << wire.size() << " frame0=" << std::hex << block.start_checksum
            << " frame30=" << block.end_checksum << '\n';
}
