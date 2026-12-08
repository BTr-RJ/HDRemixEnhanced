#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "trg/file_dialog.h"

namespace {

using trg::dialog::Outcome;
using trg::dialog::Result;

int failures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) ++failures;
}

std::function<Result()> Backend(Outcome outcome, std::string path, int& calls) {
  return [outcome, path, &calls] {
    ++calls;
    return Result{outcome, path};
  };
}

}  // namespace

int main() {
  using namespace trg::dialog;

  // pclose statuses: the exit code is in the high byte.
  Check(FromCommand(0, "/home/me/My Games/Pack\n").path == "/home/me/My Games/Pack", "chosen path, newline removed");
  Check(FromCommand(0, "/p\n").outcome == Outcome::kSelected, "exit 0 with a path is a selection");
  Check(FromCommand(0, "").outcome == Outcome::kCancelled, "exit 0 without a path is a cancel");
  Check(FromCommand(1 << 8, "").outcome == Outcome::kCancelled, "exit 1 is a cancel");
  Check(FromCommand(127 << 8, "").outcome == Outcome::kUnavailable, "program not installed");
  Check(FromCommand(255 << 8, "/p").outcome == Outcome::kUnavailable, "zenity error is not a selection");
  Check(FromCommand(139, "").outcome == Outcome::kUnavailable, "killed by a signal");
  Check(FromCommand(-1, "").outcome == Outcome::kUnavailable, "command could not start");

  int first = 0, second = 0, third = 0;
  Result r = RunBackends({Backend(Outcome::kSelected, "/p", first), Backend(Outcome::kSelected, "/z", second),
                          Backend(Outcome::kSelected, "/k", third)});
  Check(r.outcome == Outcome::kSelected && r.path == "/p" && !second && !third, "success stops the chain");

  first = second = third = 0;
  r = RunBackends({Backend(Outcome::kCancelled, "", first), Backend(Outcome::kSelected, "/z", second),
                   Backend(Outcome::kSelected, "/k", third)});
  Check(r.outcome == Outcome::kCancelled && !second && !third, "cancel does not open another picker");

  first = second = third = 0;
  r = RunBackends({Backend(Outcome::kUnavailable, "", first), Backend(Outcome::kSelected, "/z", second),
                   Backend(Outcome::kSelected, "/k", third)});
  Check(r.outcome == Outcome::kSelected && r.path == "/z" && !third, "unavailable falls back to the next one");

  first = second = third = 0;
  r = RunBackends({Backend(Outcome::kUnavailable, "", first), Backend(Outcome::kUnavailable, "", second),
                   Backend(Outcome::kSelected, "/k", third)});
  Check(r.outcome == Outcome::kSelected && r.path == "/k", "two unavailable fall back to the third");

  first = second = third = 0;
  r = RunBackends({Backend(Outcome::kUnavailable, "", first), Backend(Outcome::kCancelled, "", second),
                   Backend(Outcome::kSelected, "/k", third)});
  Check(r.outcome == Outcome::kCancelled && !third, "cancel on the second stops the chain");

  first = second = third = 0;
  r = RunBackends({Backend(Outcome::kUnavailable, "", first), Backend(Outcome::kUnavailable, "", second),
                   Backend(Outcome::kUnavailable, "", third)});
  Check(r.outcome == Outcome::kUnavailable && r.path.empty(), "no backend is reported unavailable");
  Check(RunBackends({}).outcome == Outcome::kUnavailable, "empty chain is unavailable");

  std::puts(failures ? "FAILED" : "all passed");
  return failures ? 1 : 0;
}
