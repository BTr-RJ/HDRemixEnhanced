#pragma once

#include <cstdint>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>
#endif

namespace ssf2t::latency {

#if defined(_WIN32)
namespace detail {

struct Event {
  int64_t qpc;
  const char* name;
  uint32_t thread;
  int64_t subject;
  int64_t value;
  int64_t auxiliary;
};

inline constexpr size_t kCapacity = 262144;

struct Trace {
  Trace() : path(_wgetenv(L"SSF2T_LATENCY_TRACE")) {
    if (path && *path) events.reserve(kCapacity);
  }

  const wchar_t* path;
  std::mutex mutex;
  std::vector<Event> events;
  bool truncated = false;
};

inline Trace& Get() {
  static Trace trace;
  return trace;
}

}  // namespace detail

inline bool Enabled() {
  const auto* path = detail::Get().path;
  return path && *path;
}

inline void Record(const char* name, int64_t subject = 0, int64_t value = 0, int64_t auxiliary = 0) {
  if (!Enabled()) return;
  LARGE_INTEGER time{};
  QueryPerformanceCounter(&time);
  auto& trace = detail::Get();
  const detail::Event event{time.QuadPart, name, GetCurrentThreadId(), subject, value, auxiliary};
  std::lock_guard lock(trace.mutex);
  if (trace.events.size() < detail::kCapacity) trace.events.push_back(event);
  else trace.truncated = true;
}

inline void Write() {
  if (!Enabled()) return;
  auto& trace = detail::Get();
  std::lock_guard lock(trace.mutex);
  std::FILE* out = _wfopen(trace.path, L"w");
  if (!out) return;
  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  std::fprintf(out, "# qpc_hz=%lld truncated=%d\n", frequency.QuadPart, int(trace.truncated));
  std::fputs("qpc,event,thread,subject,value,auxiliary\n", out);
  for (const auto& event : trace.events) {
    std::fprintf(out, "%lld,%s,%u,%lld,%lld,%lld\n", static_cast<long long>(event.qpc), event.name, event.thread,
                 static_cast<long long>(event.subject), static_cast<long long>(event.value),
                 static_cast<long long>(event.auxiliary));
  }
  std::fclose(out);
}
#else
inline constexpr bool Enabled() { return false; }
inline void Record(const char*, int64_t = 0, int64_t = 0, int64_t = 0) {}
inline void Write() {}
#endif

}  // namespace ssf2t::latency
