#pragma once

#if defined(_WIN32)
#include <Windows.h>

#include <cstdlib>
#include <rex/filesystem.h>
#include <rex/logging.h>
#endif

namespace ssf2t::online {

#if defined(_WIN32)
namespace desktop_eos {
using Start = bool (*)();
using Stop = void (*)();
using Query = bool (*)();
inline Stop stop = nullptr;
inline Query available = nullptr;
inline Query captured = nullptr;
inline Query show_friends = nullptr;
inline Query friends_captured = nullptr;
inline Query hide_friends = nullptr;
}  // namespace desktop_eos

inline void StartDesktopEos() {
  const char* native = std::getenv("SSF2T_EOS_NATIVE_BRIDGE");
  if (!native || std::string_view(native) != "1") return;
  const auto dll = rex::filesystem::GetExecutableFolder() / "eos" / "ssf2t-eos-bridge.dll";
  HMODULE module = LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!module) {
    REXLOG_ERROR("EOS native bridge could not load ({})", GetLastError());
    return;
  }

  const auto start = reinterpret_cast<desktop_eos::Start>(GetProcAddress(module, "Ssf2tEosStart"));
  const auto stop = reinterpret_cast<desktop_eos::Stop>(GetProcAddress(module, "Ssf2tEosStop"));
  const auto available = reinterpret_cast<desktop_eos::Query>(GetProcAddress(module, "Ssf2tEosOverlayAvailable"));
  const auto captured = reinterpret_cast<desktop_eos::Query>(GetProcAddress(module, "Ssf2tEosOverlayCaptured"));
  const auto show = reinterpret_cast<desktop_eos::Query>(GetProcAddress(module, "Ssf2tEosShowFriends"));
  if (!start || !stop || !available || !captured || !show) {
    REXLOG_ERROR("EOS native bridge has an incompatible interface");
    FreeLibrary(module);
    return;
  }
  if (!start()) {
    REXLOG_ERROR("EOS native bridge did not initialize; see the session EOS log");
    stop();
    FreeLibrary(module);
    return;
  }
  desktop_eos::stop = stop;
  desktop_eos::available = available;
  desktop_eos::captured = captured;
  desktop_eos::show_friends = show;
  desktop_eos::friends_captured = reinterpret_cast<desktop_eos::Query>(
      GetProcAddress(module, "Ssf2tEosFriendsCaptured"));
  desktop_eos::hide_friends = reinterpret_cast<desktop_eos::Query>(
      GetProcAddress(module, "Ssf2tEosHideFriends"));
  REXLOG_INFO("EOS native platform created before graphics setup");
}

inline void StopDesktopEos() {
  if (desktop_eos::stop) desktop_eos::stop();
}

inline bool DesktopEosInputCaptured() {
  return desktop_eos::captured && desktop_eos::captured();
}

inline bool DesktopEosOverlayAvailable() {
  return desktop_eos::available && desktop_eos::available();
}

inline bool ShowDesktopEosFriends() {
  return desktop_eos::show_friends && desktop_eos::show_friends();
}

inline bool DesktopEosFriendsCaptured() {
  return desktop_eos::friends_captured && desktop_eos::friends_captured();
}

inline void HideDesktopEosFriends() {
  if (desktop_eos::hide_friends) desktop_eos::hide_friends();
}

#else
inline void StartDesktopEos() {}
inline void StopDesktopEos() {}
inline bool DesktopEosInputCaptured() { return false; }
inline bool DesktopEosOverlayAvailable() { return false; }
inline bool ShowDesktopEosFriends() { return false; }
#endif

}  // namespace ssf2t::online
