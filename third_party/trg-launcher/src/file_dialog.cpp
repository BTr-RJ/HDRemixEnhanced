#include "trg/file_dialog.h"

namespace trg::dialog {

Result FromCommand(int status, const std::string& first_line) {
  if (status != 0 && status != 256) return {};  // 256: exit code 1
  std::string path = status == 0 ? first_line : std::string();
  while (!path.empty() && (path.back() == '\n' || path.back() == '\r')) path.pop_back();
  return {path.empty() ? Outcome::kCancelled : Outcome::kSelected, path};
}

Result RunBackends(const std::vector<std::function<Result()>>& backends) {
  for (const auto& run : backends) {
    const Result r = run();
    if (r.outcome != Outcome::kUnavailable) return r;
  }
  return {};
}

}  // namespace trg::dialog
