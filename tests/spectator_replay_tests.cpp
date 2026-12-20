#include "netplay/spectator_replay.h"

#include <cstdlib>
#include <iostream>
#include <sstream>

using ssf2t::netplay::SpectatorReplay;

void Check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << message << '\n';
    std::exit(1);
  }
}

int main() {
  SpectatorReplay source;
  source.Reserve();
  source.Record(1, {0, 0});
  source.ConfirmChecksum(30, 0);
  Check(source.Frames() == 0, "must not export an incomplete prefix");
  for (uint32_t frame = 0; frame < 61; ++frame) source.Record(frame, {0xfeda, uint16_t(frame)});
  source.Record(0, {0, 0});
  source.ConfirmChecksum(0, 0);
  source.ConfirmChecksum(30, 0x12345678);
  source.ConfirmChecksum(60, 0x89abcdef);
  Check(source.Frames() == 60, "must export only a verified prefix");
  std::stringstream out;
  Check(source.Write(out), "write replay");
  const auto wire = out.str();
  Check(wire.substr(0, 16) == std::string("HDRP\0\0\0\1\0\0\0\x3c\xfe\xda\0\0", 16), "portably ordered bytes");
  const auto restored = SpectatorReplay::Read(out);
  Check(restored && restored->Frames() == 60, "round trip replay");
  Check(restored->At(0)[0] == 0xfeda && restored->At(59)[1] == 59, "replay input");
  Check(restored->ChecksumAt(0) == 0 && restored->ChecksumAt(60) == 0x89abcdef, "replay checksum");

  std::istringstream short_file(wire.substr(0, wire.size() - 1));
  Check(!SpectatorReplay::Read(short_file), "reject truncated replay");
  std::istringstream excess(wire + "x");
  Check(!SpectatorReplay::Read(excess), "reject bytes after replay");
  auto bad_count = wire;
  bad_count[8] = 1;
  std::istringstream oversized(bad_count);
  Check(!SpectatorReplay::Read(oversized), "reject oversized replay before allocating");
  auto bad_version = wire;
  bad_version[7] = 2;
  std::istringstream unknown(bad_version);
  Check(!SpectatorReplay::Read(unknown), "reject unsupported replay version");
  std::cout << "Spectator replay: portable input order, verified prefix and malformed files passed\n";
}
