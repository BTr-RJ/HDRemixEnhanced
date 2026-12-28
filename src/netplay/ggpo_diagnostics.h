#pragma once

#include <mutex>
#include <ggponet.h>
#include <rex/logging.h>

namespace ssf2t::netplay {

// Use the application's existing sinks: Off writes no file, Essential keeps
// failures, and Detailed retains the surrounding session context. Never open
// GGPO's separate per-frame files or block a runtime thread with a native dialog.
inline void InstallGgpoDiagnostics() {
  static std::once_flag installed;
  std::call_once(installed, [] {
    ggpo_set_diagnostic_handler([](const GGPODiagnostic* diagnostic, void*) -> int {
      if (!diagnostic) return 1;
      const char* message = diagnostic->message ? diagnostic->message : "";
      if (diagnostic->kind == GGPO_DIAGNOSTIC_ASSERTION ||
          diagnostic->kind == GGPO_DIAGNOSTIC_SYNCTEST_MISMATCH) {
        REXLOG_ERROR("GGPO diagnostic kind={}: {}", int(diagnostic->kind), message);
      } else {
        // GGPO 1.1.0 limits repeated send/receive diagnostics before this call.
        REXLOG_WARN("GGPO network diagnostic kind={}: {}", int(diagnostic->kind), message);
      }
      // This suppresses only the dialog. GGPO still enforces failed assertions,
      // and SyncTest mismatches are checked explicitly through its result API.
      return 1;
    }, nullptr);
  });
}

}  // namespace ssf2t::netplay
