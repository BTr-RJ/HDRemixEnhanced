#include "netplay/spectator_replay.h"
#include "netplay/spectator_playback.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sstream>

using ssf2t::netplay::SpectatorReplay;
using namespace ssf2t::netplay;

void Check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << message << '\n';
    std::exit(1);
  }
}

class TestScene : public Simulation {
 public:
  bool Save(std::vector<uint8_t>& out) override {
    out = {uint8_t(value)};
    return true;
  }
  bool Load(const std::vector<uint8_t>&) override { return false; }
  bool Advance(const InputWord (&input)[kPlayers], bool) override {
    value += input[0] + input[1];
    return true;
  }
  uint32_t Checksum() override { return Sum(uint8_t(value)); }
  static uint32_t Sum(uint8_t v) {
    const auto hash = Fnv1a64(&v, 1);
    return uint32_t(hash ^ (hash >> 32));
  }
  bool NextFrameWaits(uint32_t steps) const override {
    return loading && value == 6 && steps > 0;
  }
  bool loading = true;
  unsigned value = 0;
};

void StreamTest() {
  SpectatorReceiveWindow window;
  SpectatorBlock block;
  block.first = 30;
  block.start_checksum = 6;
  block.end_checksum = 7;
  Check(window.Add(block) == SpectatorReceiveWindow::Result::kAccepted && !window.Ready(), "buffer reorder");
  auto wrong = block;
  wrong.end_checksum = 8;
  Check(window.Add(wrong) == SpectatorReceiveWindow::Result::kConflict, "reject conflicting duplicate");
  block.first = 0;
  block.start_checksum = 5;
  block.end_checksum = 6;
  Check(window.Add(block) == SpectatorReceiveWindow::Result::kAccepted && window.Ready(), "resume at missing block");
  window.Consume();
  Check(window.Ready() && window.Ready()->first == 30, "consume buffered successor");
  window.Consume();
  block.first = 60;
  Check(window.Add(block) == SpectatorReceiveWindow::Result::kAccepted &&
        window.ResetIfConflicting() && window.Next() == 60, "request again on a broken checksum chain");
  auto wire = SpectatorStream::Encode(2, block);
  wire[35] ^= 1;
  Check(!SpectatorStream::Decode(wire), "reject damaged wire packet");

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = std::filesystem::temp_directory_path() / ("hdremix-replay-viewer-" + std::to_string(stamp));
  std::filesystem::create_directories(dir);
  ssf2t::online::EosMenuMailbox mailbox(dir);
  unsigned sent = 1, received = 1;
  SpectatorPlayback viewer({"fixture", 2});
  TestScene sim;
  Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kWaiting, "wait without simulating unconfirmed input");
  Check(mailbox.Send("spectator-receive", std::string("fixture\0", 8) + SpectatorStream::Encode(1, block), sent),
        "stage stale earlier match");
  for (uint32_t i = 0; i < 4; ++i) {
    block.first = i * 30;
    block.start_checksum = TestScene::Sum(uint8_t(i * 30));
    block.end_checksum = TestScene::Sum(uint8_t((i + 1) * 30));
    block.inputs.fill({1, 0});
    Check(mailbox.Send("spectator-receive", std::string("fixture\0", 8) + SpectatorStream::Encode(2, block), sent),
          "stage confirmed block");
  }
  viewer.Poll(mailbox, received);
  Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kAdvanced && viewer.Frame() == 4, "bounded late catch-up");
  Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kAdvanced && viewer.Frame() == 6,
        "pause catch-up mid-batch at the VS loader");
  Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kWaiting && sim.value == 6,
        "do not consume a confirmed input while waiting for assets");
  sim.loading = false;
  while (viewer.Frame() < 120) {
    Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kAdvanced, "play ordered confirmed range");
  }
  Check(sim.value == 120 && viewer.Advance(sim) == SpectatorPlayback::Tick::kWaiting, "playback stays at source tip");
  block.first = 120;
  block.start_checksum = 42;
  Check(mailbox.Send("spectator-receive", std::string("fixture\0", 8) + SpectatorStream::Encode(2, block), sent),
        "stage a block with a mismatched native state");
  viewer.Poll(mailbox, received);
  Check(viewer.Advance(sim) == SpectatorPlayback::Tick::kMismatch && sim.value == 120,
        "a divergent scene gets no further inputs");
  Check(viewer.FailureKind() == SpectatorPlayback::Failure::kChecksum &&
        viewer.ExpectedChecksum() == 42 && viewer.ActualChecksum() == TestScene::Sum(120) &&
        !viewer.FailureState().empty(), "report the exact failed state without weakening verification");
  std::filesystem::remove(dir);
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
  StreamTest();
  std::cout << "Spectator stream: recovery, retransmission window, checksum gating and bounded catch-up passed\n";
}
