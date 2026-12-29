#include "save_states/reconstruction.h"
#include <cassert>
#include <iostream>

using namespace ssf2t::save_states;
Digest StateAt(uint32_t frame) { Digest digest{}; digest[0] = uint8_t(frame); digest[7] = uint8_t(frame >> 8); return digest; }

int main() {
  Context offline{.known_offline = true};
  Metadata identity; identity.implementation[0] = 7;
  Recorder recorder(4096);
  FrameInput input{};
  assert(!recorder.Input(input, offline));
  recorder.Begin(identity, {});
  for (uint32_t frame = 1; frame <= 12; ++frame) {
    input[1] = frame & 1 ? 0x100 : 0x4000;
    input[kStartOwnerField] = frame % 5;
    assert(recorder.Input(input, offline));
    if (frame == 3 || frame == 8) assert(recorder.AcceptedBarrier());
    if (frame == 1 || frame == 6) assert(recorder.Check(StateAt(frame)));
  }
  auto archive = recorder.Capture(identity, StateAt(12), offline);
  assert(archive && archive->metadata.frames == 12 && archive->checkpoints.size() == 3);
  std::string error;
  auto decoded = Decode(Encode(*archive, error), error);
  assert(decoded && error.empty());
  Reconstruction replay(*decoded);
  assert(!replay.ReleaseCompleted());
  assert(replay.Start(identity, offline));
  assert(!replay.StartOwner());
  for (uint32_t frame = 1; frame <= 12; ++frame) {
    FrameInput next{};
    assert(replay.BeginFrame(offline, next) && replay.frame() == frame);
    assert(next[1] == (frame & 1 ? 0x100u : 0x4000u));
    assert(replay.StartOwner() == int32_t(frame % 5) - 1);
    if (replay.NeedsVerification()) assert(replay.Verify(StateAt(frame)));
    if (frame == 3 || frame == 8) assert(replay.AcceptBarrier());
    assert(replay.EndFrame(offline));
    // Continue is dispatched in the native frame tail, after EndFrame.
    assert(replay.StartOwner() == int32_t(frame % 5) - 1);
  }
  assert(replay.state() == Reconstruction::State::kComplete);
  auto completed = replay.ReleaseCompleted();
  assert(completed == decoded && replay.state() == Reconstruction::State::kReleased);
  assert(!replay.ReleaseCompleted());
  assert(!replay.StartOwner());
  Recorder resumed(4096);
  assert(!resumed.Resume(*completed, identity, {}));
  assert(resumed.Resume(*completed, identity, offline));
  const auto before = resumed.Capture(identity, StateAt(12), offline);
  auto malformed = *completed; malformed.input_journal.push_back(0);
  assert(!resumed.Resume(malformed, identity, offline));
  assert(resumed.Capture(identity, StateAt(12), offline) == before);
  malformed = *completed; malformed.checkpoints.back().state[0] ^= 1;
  assert(!resumed.Resume(malformed, identity, offline));
  // The save after a restore has the same complete prefix and next input edges
  // as uninterrupted play, including new barriers and terminal checkpoints.
  assert(recorder.Check(StateAt(12)));
  for (uint32_t frame = 13; frame <= 20; ++frame) {
    input[1] = frame <= 14 ? 0x4000 : 0x2000;
    assert(recorder.Input(input, offline) && resumed.Input(input, offline));
    if (frame == 16) assert(recorder.AcceptedBarrier() && resumed.AcceptedBarrier());
    if (frame == 18) assert(recorder.Check(StateAt(frame)) && resumed.Check(StateAt(frame)));
  }
  const auto continued = resumed.Capture(identity, StateAt(20), offline);
  assert(continued == recorder.Capture(identity, StateAt(20), offline));
  assert(continued && Decode(Encode(*continued, error), error) == continued);
  // Checkpoint validation cannot be skipped, including the first frame.
  Reconstruction unchecked(*decoded);
  assert(unchecked.Start(identity, offline) && unchecked.BeginFrame(offline, input));
  assert(!unchecked.EndFrame(offline) && unchecked.state() == Reconstruction::State::kFailed);
  Reconstruction mismatch(*decoded);
  assert(mismatch.Start(identity, offline) && mismatch.BeginFrame(offline, input));
  assert(!mismatch.Verify(StateAt(99)));
  assert(!mismatch.StartOwner());
  // Each online condition independently blocks initialization and application.
  for (unsigned flag = 0; flag < 9; ++flag) {
    Context denied = offline;
    switch (flag) {
      case 0: denied.known_offline = false; break;
      case 1: denied.lobby = true; break;
      case 2: denied.queue = true; break;
      case 3: denied.spectator = true; break;
      case 4: denied.match = true; break;
      case 5: denied.ranked = true; break;
      case 6: denied.tournament = true; break;
      case 7: denied.connecting = true; break;
      case 8: denied.known_offline = false; denied.match = true; break;
    }
    Reconstruction blocked(*decoded); assert(!blocked.Start(identity, denied));
    Reconstruction changed(*decoded); assert(changed.Start(identity, offline));
    FrameInput untouched{}; untouched.fill(123);
    assert(!changed.BeginFrame(denied, untouched));
    assert(!changed.StartOwner());
    for (auto value : untouched) assert(value == 123);
    assert(!recorder.Capture(identity, StateAt(12), denied));
  }
  Reconstruction missed(*decoded); assert(missed.Start(identity, offline));
  for (uint32_t frame = 1; frame <= 3; ++frame) {
    assert(missed.BeginFrame(offline, input));
    if (missed.NeedsVerification()) assert(missed.Verify(StateAt(frame)));
    if (frame < 3) assert(missed.EndFrame(offline)); else assert(!missed.EndFrame(offline));
  }
  Reconstruction extra(*decoded);
  assert(extra.Start(identity, offline) && extra.BeginFrame(offline, input));
  assert(!extra.AcceptBarrier());
  Reconstruction cancelled(*decoded); assert(cancelled.Start(identity, offline));
  assert(cancelled.BeginFrame(offline, input));
  assert(cancelled.Verify(StateAt(1)) && cancelled.EndFrame(offline));
  assert(cancelled.StartOwner() == 0);
  cancelled.Cancel(); assert(!cancelled.BeginFrame(offline, input));
  assert(!cancelled.StartOwner());
  assert(cancelled.state() == Reconstruction::State::kCancelled);
  Metadata incompatible = identity; incompatible.game[3] = 1;
  Reconstruction wrong(*decoded); assert(!wrong.Start(incompatible, offline));
  Recorder small(1); small.Begin(identity, {}); input[1] = 1;
  assert(!small.Input(input, offline) && small.faulted());
  assert(!small.Capture(identity, StateAt(1), offline));
  recorder.Begin(identity, {}); input = {};
  assert(recorder.Input(input, offline) && recorder.Check(StateAt(1)));
  assert(recorder.frames() == 1 && !recorder.faulted());
  std::cout << "Reconstruction: mandatory checkpoints, exact barriers, online denial, cancellation, bounded recording and save after restore passed\n";
}
