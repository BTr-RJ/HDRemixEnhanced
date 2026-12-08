// Backend-independent pieces of the Linux file dialogs: what a dialog program's exit means, and the
// zenity -> kdialog fallback order.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace trg::dialog {

enum class Outcome { kSelected, kCancelled, kUnavailable };

struct Result {
  Outcome outcome = Outcome::kUnavailable;
  std::string path;
};

// From pclose's wait status and the program's first output line. zenity and kdialog exit 0 with a path and 1 when
// the player cancels; any other end (127: not installed) means no dialog was shown.
Result FromCommand(int status, const std::string& first_line);

// Tries each backend in order until one is available.
Result RunBackends(const std::vector<std::function<Result()>>& backends);

}  // namespace trg::dialog
