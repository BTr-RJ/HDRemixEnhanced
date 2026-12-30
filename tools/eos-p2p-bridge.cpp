#ifdef _WIN32
#include <winsock2.h>

#include <iphlpapi.h>

#include <icmpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <eos_auth.h>
#include <eos_connect.h>
#include <eos_leaderboards.h>
#include <eos_lobby.h>
#include <eos_logging.h>
#include <cstdlib>
#include <filesystem>
static std::filesystem::path LogTarget(const std::filesystem::path& own) {
  if (!std::getenv("HDREMIX_NO_LOG_FILES")) return own / "eos.log";
#ifdef _WIN32
  return "NUL";
#else
  return "/dev/null";
#endif
}
#include <eos_p2p.h>
#include <eos_sdk.h>
#include <eos_stats.h>
#include <eos_version.h>
#if defined(SSF2T_EOS_GAME_BRIDGE)
#include <eos_ui.h>
#include <eos_userinfo.h>
#include <future>
#endif
#ifdef _WIN32
#include <winhttp.h>
#include <Windows/eos_Windows.h>
#elif defined(__ANDROID__)
#include <Android/eos_Android.h>
#include <jni.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "online/eos_menu_link.h"
#include "eos-lobby-voice.h"
#include "eos_casual_lobby.h"
#include "eos_social.h"
#include "eos_tournament.h"
#include "online/eos_ranked.h"
#include "online/social.h"
#include "updater/json.h"

namespace {
namespace fs = std::filesystem;
namespace json = trg::update::json;
namespace tournament = ssf2t::tournament;
using namespace std::chrono_literals;
using enum EOS_EAuthScopeFlags;
using enum EOS_EAttributeType;
using enum EOS_EComparisonOp;
using enum EOS_EExternalCredentialType;
using enum EOS_ELogCategory;
using enum EOS_ELogLevel;
using enum EOS_ELoginCredentialType;
using enum EOS_ELobbyAttributeVisibility;
using enum EOS_ELobbyPermissionLevel;
using enum EOS_ENetworkConnectionType;
using enum EOS_EPacketReliability;
using enum EOS_ERelayControl;
using enum EOS_EResult;
constexpr uint8_t kChannel = 247;
constexpr uint8_t kMenuGgpoChannel = 248;
constexpr uint8_t kPingChannel = 249;
constexpr uint8_t kRankedChannel = 250;
constexpr uint8_t kLobbyChatChannel = 251;
constexpr char kProbeSocket[] = "SF2PING";
constexpr uint32_t kMaxRooms = 8;
using Packet = std::array<char, EOS_P2P_MAX_PACKET_SIZE>;

// Read-only transport counters for the pacing diagnosis, written once when the menu session ends.
// SSF2T_EOS_STATS=0 turns the clock reads off.
std::string Env(const char* key);
#if defined(__linux__) && !defined(__ANDROID__)
bool GameParentExited() {
  static const pid_t game_pid = [] {
    const std::string text = Env("SSF2T_EOS_PARENT_PID");
    pid_t pid = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), pid);
    return error == std::errc{} && end == text.data() + text.size() ? pid : 0;
  }();
  return game_pid > 0 && getppid() != game_pid;
}
#endif
bool BridgeStats() {
  static const bool on = Env("SSF2T_EOS_STATS") != "0";
  return on;
}

struct GapHistogram {
  std::array<uint32_t, 256> ms{};  // the last bucket holds 255 ms and above
  uint32_t count = 0, max_ms = 0;
  std::chrono::steady_clock::time_point last{};
  uint32_t Mark() {  // the gap just measured, 0 for the first mark
    if (!BridgeStats()) return 0;
    const auto now = std::chrono::steady_clock::now();
    uint32_t gap = 0;
    if (last != std::chrono::steady_clock::time_point{}) {
      gap = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count());
      Add(gap);
    }
    last = now;
    return gap;
  }
  void Add(uint32_t value) {  // milliseconds for gaps; the work histogram counts tenths of a millisecond
    ++ms[value < 255 ? value : 255];
    ++count;
    total += value;
    if (value > max_ms) max_ms = value;
  }
  uint64_t total = 0;
  uint32_t Percentile(uint32_t percent) const {
    uint64_t seen = 0;
    for (uint32_t i = 0; i < ms.size(); ++i)
      if ((seen += ms[i]) * 100 >= uint64_t(count) * percent) return i;
    return 255;
  }
};
// Sleeps about 1 ms between polls. Windows rounds std::this_thread::sleep_for(1ms) up to its 15.6 ms timer tick; a
// high-resolution waitable timer (Windows 10 1803+) does not, does not spin and changes no system-wide setting.
class IdleWait {
 public:
#ifdef _WIN32
  IdleWait() : timer_(CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* high resolution */, TIMER_ALL_ACCESS)) {}
  ~IdleWait() {
    if (timer_) CloseHandle(timer_);
  }
  IdleWait(const IdleWait&) = delete;
  IdleWait& operator=(const IdleWait&) = delete;
  const char* Kind() const { return timer_ ? "high_resolution" : "sleep"; }
  void Wait() const {
    LARGE_INTEGER due{};
    due.QuadPart = -10'000;  // 1 ms from now, in 100 ns units
    if (timer_ && SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE) &&
        WaitForSingleObject(timer_, 100) == WAIT_OBJECT_0)
      return;
    std::this_thread::sleep_for(1ms);
  }

 private:
  HANDLE timer_;
#else
  const char* Kind() const { return "sleep"; }  // already about 1 ms here
  void Wait() const { std::this_thread::sleep_for(1ms); }
#endif
};

int64_t WallMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
      .count();
}

double ProcessCpuMs() {
#ifdef _WIN32
  FILETIME created{}, exited{}, kernel{}, user{};
  if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return 0;
  const auto ticks = [](const FILETIME& time) {
    return (uint64_t(time.dwHighDateTime) << 32) | time.dwLowDateTime;
  };
  return double(ticks(kernel) + ticks(user)) / 10'000.0;
#else
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0) return 0;
  return double(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000.0 +
         double(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000.0;
#endif
}

// Time-stamped events to line the two PCs up: loop / out / in are gaps in ms of this process's wake-ups, of GGPO
// datagrams from the local game and of GGPO datagrams from the peer; route is 1 (direct) or 2 (relay).
struct LinkEvents {
  struct Event {
    int64_t at;
    const char* kind;
    uint32_t value;
  };
  std::vector<Event> list;
  void Add(const char* kind, uint32_t value) {
    if (BridgeStats() && list.size() < 100'000) list.push_back({WallMs(), kind, value});
  }
  void Write(const fs::path& path) const {
    std::ofstream out(path);
    out << "t_ms,kind,value\n";
    for (const auto& event : list) out << event.at << ',' << event.kind << ',' << event.value << '\n';
  }
};

// Round trips to this PC's own router, about 20 a second on their own thread. A hold seen here is on this PC's local
// link (Wi-Fi or cable); a hold between the bridges while both probes stay quiet lies beyond them.
class RouterProbe {
 public:
  ~RouterProbe() { Stop(); }
  void Start() {
    if (BridgeStats() && !thread_.joinable()) thread_ = std::thread([this] { Run(); });
  }
  void Stop() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
  }
  void Write(const fs::path& path) const {  // only after Stop; rtt_ms -1 means no answer within a second
    std::ofstream out(path);
    out << "t_ms,rtt_ms\n";
    for (const auto& [at, rtt] : samples_) out << at << ',' << rtt << '\n';
  }

 private:
  static constexpr size_t kMaxSamples = 100'000;
  void Add(int64_t at, std::chrono::steady_clock::time_point start, bool answered) {
    samples_.emplace_back(
        at, answered ? std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count()
                     : -1.0);
  }
#ifdef _WIN32
  void Run() {
    MIB_IPFORWARDROW route{};  // a routing table lookup only: nothing is sent to this address
    if (GetBestRoute(htonl(0x08080808), 0, &route) != NO_ERROR || !route.dwForwardNextHop) return;
    const HANDLE icmp = IcmpCreateFile();
    if (icmp == INVALID_HANDLE_VALUE) return;
    char payload[8]{};
    alignas(ICMP_ECHO_REPLY) char reply[sizeof(ICMP_ECHO_REPLY) + sizeof(payload) + 16]{};
    while (!stop_ && samples_.size() < kMaxSamples) {
      const auto at = WallMs();
      const auto start = std::chrono::steady_clock::now();
      const bool answered = IcmpSendEcho(icmp, route.dwForwardNextHop, payload, sizeof(payload), nullptr, reply,
                                         sizeof(reply), 1000) > 0 &&
                            reinterpret_cast<const ICMP_ECHO_REPLY*>(reply)->Status == IP_SUCCESS;
      Add(at, start, answered);
      std::this_thread::sleep_for(50ms);
    }
    IcmpCloseHandle(icmp);
  }
#else
  void Run() {
    std::ifstream routes("/proc/net/route");
    std::string line;
    uint32_t gateway = 0;
    std::getline(routes, line);
    while (!gateway && std::getline(routes, line)) {
      std::istringstream fields(line);
      std::string interface_name;
      uint32_t destination = 1, next = 0;
      if (fields >> interface_name >> std::hex >> destination >> next && destination == 0) gateway = next;
    }
    if (!gateway) return;
    const int echo = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);  // unprivileged ping socket
    if (echo < 0) return;
    sockaddr_in router{};
    router.sin_family = AF_INET;
    router.sin_addr.s_addr = gateway;
    const timeval timeout{1, 0};
    if (setsockopt(echo, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
        connect(echo, reinterpret_cast<const sockaddr*>(&router), sizeof(router)) == 0) {
      for (uint16_t sequence = 0; !stop_ && samples_.size() < kMaxSamples; ++sequence) {
        // ICMP echo request; the kernel fills the identifier and the checksum.
        const unsigned char request[16] = {8, 0, 0, 0, 0, 0, static_cast<unsigned char>(sequence >> 8),
                                           static_cast<unsigned char>(sequence & 0xFF)};
        const auto at = WallMs();
        const auto start = std::chrono::steady_clock::now();
        bool answered = false;
        if (send(echo, request, sizeof(request), 0) == ssize_t(sizeof(request))) {
          unsigned char reply[64];
          for (ssize_t got; !answered && (got = recv(echo, reply, sizeof(reply), 0)) >= 8;)
            answered = reply[0] == 0 && reply[6] == request[6] && reply[7] == request[7];
        }
        Add(at, start, answered);
        std::this_thread::sleep_for(50ms);
      }
    }
    close(echo);
  }
#endif
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::vector<std::pair<int64_t, double>> samples_;
};

// --timer-test: how long the old and the new idle waits really take on this PC, and what each costs in CPU.
template <typename WaitOnce>
void ReportWait(const char* name, WaitOnce wait_once) {
  std::vector<double> gaps;
  gaps.reserve(8000);
  const double cpu = ProcessCpuMs();
  const auto start = std::chrono::steady_clock::now();
  for (auto last = start; last - start < 3s;) {
    wait_once();
    const auto now = std::chrono::steady_clock::now();
    gaps.push_back(std::chrono::duration<double, std::milli>(now - last).count());
    last = now;
  }
  const double used = ProcessCpuMs() - cpu;
  const double wall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  std::sort(gaps.begin(), gaps.end());
  const auto at = [&](size_t percent) { return gaps[std::min(gaps.size() - 1, gaps.size() * percent / 100)]; };
  std::printf("%-28s p50_ms=%.2f p95_ms=%.2f p99_ms=%.2f max_ms=%.2f por_s=%.0f cpu=%.1f%%\n", name, at(50), at(95),
              at(99), gaps.back(), double(gaps.size()) * 1000.0 / wall, used * 100.0 / wall);
}

using CasualFilters = std::array<const char*, 3>;
constexpr CasualFilters kCasualKeys{"game_version", "protocol_version", "mode"};
constexpr CasualFilters kCasualFilters{"0.0.1.3", "ggpo-next-1.0.0", "casual"};
constexpr CasualFilters kRankedFilters{"0.0.1.3", "ggpo-next-0.7.0", "ranked"};

std::string GuestSessionId(std::string_view lobby) {
  uint64_t hash = 14695981039346656037ull;
  for (unsigned char ch : lobby) hash = (hash ^ ch) * 1099511628211ull;
  char text[17]{};
  std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(hash));
  return text;
}

std::string RequestString(const json::Value& request, const char* key) {
  const auto* value = request.Find(key);
  return value && value->IsString() ? value->AsString() : std::string{};
}

EOS_Lobby_AttributeData StringAttribute(const char* key, const char* value) {
  EOS_Lobby_AttributeData attribute{};
  attribute.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
  attribute.Key = key;
  attribute.Value.AsUtf8 = value;
  attribute.ValueType = EOS_AT_STRING;
  return attribute;
}

#ifdef _WIN32
using SockLen = int;
#else
// POSIX spelling of the few Winsock names the loopback bridge uses.
using SOCKET = int;
using SockLen = socklen_t;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
constexpr int WSAEWOULDBLOCK = EWOULDBLOCK;
constexpr int WSAECONNRESET = ECONNRESET;
inline int closesocket(SOCKET socket) { return ::close(socket); }
inline int WSAGetLastError() { return errno; }
#endif

std::string Env(const char* key) {
#ifdef _WIN32
  char* value = nullptr;
  if (_dupenv_s(&value, nullptr, key) != 0 || !value) return {};
  std::string text(value);
  std::free(value);
  return text;
#else
  const char* value = std::getenv(key);
  return value ? value : "";
#endif
}

EOS_EResult InitializeEos() {
  EOS_InitializeOptions options{};
  options.ApiVersion = EOS_INITIALIZE_API_LATEST;
  options.ProductName = "SSF2T HD Remix Enhanced";
  options.ProductVersion = "0.4.0";
#ifdef __ANDROID__
  // The Java side must have called EOSSDK.init(activity) first; the SDK then finds the stored JavaVM.
  static const std::string directory = Env("SSF2T_EOS_ANDROID_DIR");
  EOS_Android_InitializeOptions android{};
  android.ApiVersion = EOS_ANDROID_INITIALIZEOPTIONS_API_LATEST;
  android.OptionalInternalDirectory = directory.empty() ? nullptr : directory.c_str();
  android.OptionalExternalDirectory = android.OptionalInternalDirectory;
  options.SystemInitializeOptions = &android;
#endif
  return EOS_Initialize(&options);
}

sockaddr_in Loopback(uint16_t port) {
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(port);
  return address;
}

class LocalUdp {
 public:
  ~LocalUdp() { if (socket_ != INVALID_SOCKET) closesocket(socket_); }

  bool Open(uint16_t port) {
    socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ == INVALID_SOCKET) return false;
    auto local = Loopback(port);
#ifdef _WIN32
    u_long nonblocking = 1;
    const BOOL exclusive = TRUE;
    return setsockopt(socket_, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
                      sizeof(exclusive)) == 0 &&
           bind(socket_, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == 0 &&
           ioctlsocket(socket_, FIONBIO, &nonblocking) == 0;
#else
    // Without SO_REUSEADDR a second bind to the same loopback port fails, as with exclusive use on Windows.
    const int flags = fcntl(socket_, F_GETFL, 0);
    return flags >= 0 && bind(socket_, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == 0 &&
           fcntl(socket_, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
  }

  uint16_t Port() const {
    sockaddr_in address{};
    SockLen size = sizeof(address);
    return getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &size) == 0 ? ntohs(address.sin_port) : 0;
  }

  int Read(Packet& packet, uint16_t expected_port) const {
    sockaddr_in source{};
    SockLen size = sizeof(source);
    int received = recvfrom(socket_, packet.data(), int(packet.size()), 0, reinterpret_cast<sockaddr*>(&source), &size);
    if (received == SOCKET_ERROR) {
      const int error = WSAGetLastError();
      return error == WSAEWOULDBLOCK || error == WSAECONNRESET ? 0 : -1;
    }
    return source.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && ntohs(source.sin_port) == expected_port ? received : 0;
  }

  bool Send(const Packet& packet, int bytes, uint16_t port) const {
    auto destination = Loopback(port);
    return sendto(socket_, packet.data(), bytes, 0, reinterpret_cast<const sockaddr*>(&destination), sizeof(destination))
           == bytes;
  }

 private:
  SOCKET socket_ = INVALID_SOCKET;
};


#if defined(SSF2T_EOS_GAME_BRIDGE)
std::thread* g_native_worker = nullptr;
std::atomic<bool> g_native_stop = false;
std::atomic<bool> g_overlay_available = false;
std::atomic<bool> g_overlay_captured = false;
std::atomic<bool> g_overlay_show_requested = false;
std::atomic<bool> g_overlay_friends_captured = false;
std::atomic<bool> g_overlay_hide_requested = false;
#endif

class EosBridge {
 public:
  EosBridge(fs::path own, fs::path peer, uint16_t game_port, std::string_view socket_name)
      : own_(std::move(own)), peer_(std::move(peer)), game_port_(game_port), log_(LogTarget(own_)) {
    socket_id_.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    if (!socket_name.empty() && socket_name.size() < sizeof(socket_id_.SocketName))
      std::memcpy(socket_id_.SocketName, socket_name.data(), socket_name.size());
  }

#if defined(SSF2T_EOS_GAME_BRIDGE)
  void SetPlatformStartup(std::promise<bool>& startup) { startup_ = &startup; }
#endif

  ~EosBridge() {
#if defined(SSF2T_EOS_GAME_BRIDGE)
    SignalPlatformStartup(false);
    StopOverlay();
#endif
    probe_.Stop();
    voice_.Stop();
    if (BridgeStats() && menu_started_) {
      events_.Write(own_ / "bridge-events.csv");
      probe_.Write(own_ / "net-probe.csv");
    }
    if (member_status_notify_ != EOS_INVALID_NOTIFICATIONID)
      EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived(lobby_, member_status_notify_);
    RankedLeave();
    ClosePeer();
    if (offered_room_.details) EOS_LobbyDetails_Release(offered_room_.details);
    ReleaseRooms();
    if (probe_request_ != EOS_INVALID_NOTIFICATIONID) EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p_, probe_request_);
    if (invite_notify_ != EOS_INVALID_NOTIFICATIONID) EOS_Lobby_RemoveNotifyLobbyInviteReceived(lobby_, invite_notify_);
    if (!lobby_id_.empty() && lobby_result_ != EOS_RequestInProgress) CloseLobby(true);
    if (platform_) {
      if (tournament_invite_notify_ != EOS_INVALID_NOTIFICATIONID)
        EOS_Lobby_RemoveNotifyLobbyInviteReceived(lobby_, tournament_invite_notify_);
      tournament_.Close();
      const auto shutdown_deadline = std::chrono::steady_clock::now() + 500ms;
      while ((!tournament_.id().empty() || !casual_room_.Id().empty() || casual_room_.Busy()) &&
             std::chrono::steady_clock::now() < shutdown_deadline) {
        casual_room_.Leave();
        EOS_Platform_Tick(platform_);
        std::this_thread::sleep_for(5ms);
      }
      casual_room_voice_.Stop();
      casual_room_.StopTransport();
      social_.reset();
      EOS_Platform_Release(platform_);
    }
    if (initialized_) EOS_Shutdown();
    if (published_id_) {
      std::error_code ignored;
      fs::remove(own_ / "puid", ignored);
    }
  }

  bool Run(uint16_t bridge_port) {
    if (!log_ || !socket_id_.SocketName[0] || StopRequested()) return false;
    if (!udp_.Open(bridge_port)) return Fail("open loopback socket", WSAGetLastError());
    if (!Login()) return false;
    const auto lobby_role = Env("SSF2T_EOS_LOBBY_ROLE");
    if (lobby_role.empty()) {
      if (!OpenPeer() || !Publish("ready", "1")) return false;
    } else {
      if (lobby_role != "owner" && lobby_role != "guest") return Fail("invalid EOS lobby role");
      lobby_owner_ = lobby_role == "owner";
      casual_ = Env("SSF2T_EOS_CASUAL") == "1";
      const auto menu = Env("SSF2T_EOS_MENU");
      if (!menu.empty()) {
        if (menu != "private" && menu != "casual") return Fail("invalid EOS menu mode");
        casual_ = menu == "casual";
        return RunMenu(bridge_port);
      }
      if (!RunLobby()) return false;
    }
    if (!Pump()) return false;
    log_ << "ggpo_datagrams sent=" << sent_ << " received=" << received_ << '\n' << std::flush;
    return true;
  }

 private:
  bool StopRequested() const {
#if defined(SSF2T_EOS_GAME_BRIDGE)
    if (g_native_stop.load()) return true;
#endif
#if defined(__linux__) && !defined(__ANDROID__)
    if (GameParentExited()) return true;
#endif
    return fs::exists(own_ / "stop");
  }

#if defined(SSF2T_EOS_GAME_BRIDGE)
  void SignalPlatformStartup(bool initialized) {
    if (auto* startup = std::exchange(startup_, nullptr)) startup->set_value(initialized);
  }

  void StartOverlay() {
    if (!desktop_crossplay_ready_) return;
    overlay_ui_ = EOS_Platform_GetUIInterface(platform_);
    if (!overlay_ui_) return;
    const EOS_UI_AddNotifyDisplaySettingsUpdatedOptions options{EOS_UI_ADDNOTIFYDISPLAYSETTINGSUPDATED_API_LATEST};
    overlay_display_ = EOS_UI_AddNotifyDisplaySettingsUpdated(overlay_ui_, &options, this, OverlayDisplayChanged);
    const EOS_Lobby_AddNotifyLobbyInviteAcceptedOptions invite{EOS_LOBBY_ADDNOTIFYLOBBYINVITEACCEPTED_API_LATEST};
    overlay_invite_ = EOS_Lobby_AddNotifyLobbyInviteAccepted(lobby_, &invite, this, OverlayInviteAccepted);
    const EOS_Lobby_AddNotifyJoinLobbyAcceptedOptions join{EOS_LOBBY_ADDNOTIFYJOINLOBBYACCEPTED_API_LATEST};
    overlay_lobby_join_ = EOS_Lobby_AddNotifyJoinLobbyAccepted(lobby_, &join, this, OverlayLobbyJoinAccepted);
    overlay_presence_ = EOS_Platform_GetPresenceInterface(platform_);
    if (overlay_presence_) {
      const EOS_Presence_AddNotifyJoinGameAcceptedOptions legacy{EOS_PRESENCE_ADDNOTIFYJOINGAMEACCEPTED_API_LATEST};
      overlay_presence_join_ = EOS_Presence_AddNotifyJoinGameAccepted(overlay_presence_, &legacy, this, OverlayPresenceJoinAccepted);
    }
    g_overlay_available.store(overlay_display_ != EOS_INVALID_NOTIFICATIONID);
  }

  void StopOverlay() {
    g_overlay_available.store(false);
    g_overlay_captured.store(false);
    g_overlay_friends_captured.store(false);
    g_overlay_hide_requested.store(false);
    if (overlay_display_ != EOS_INVALID_NOTIFICATIONID)
      EOS_UI_RemoveNotifyDisplaySettingsUpdated(overlay_ui_, overlay_display_);
    if (overlay_invite_ != EOS_INVALID_NOTIFICATIONID) EOS_Lobby_RemoveNotifyLobbyInviteAccepted(lobby_, overlay_invite_);
    if (overlay_lobby_join_ != EOS_INVALID_NOTIFICATIONID) EOS_Lobby_RemoveNotifyJoinLobbyAccepted(lobby_, overlay_lobby_join_);
    if (overlay_presence_join_ != EOS_INVALID_NOTIFICATIONID)
      EOS_Presence_RemoveNotifyJoinGameAccepted(overlay_presence_, overlay_presence_join_);
    FinishOverlayJoin(EOS_Canceled);
    if (overlay_pending_.details) EOS_LobbyDetails_Release(overlay_pending_.details);
    AcknowledgeOverlay(overlay_pending_.event, EOS_Canceled);
  }

  void PumpOverlay(const ssf2t::online::EosMenuMailbox& mailbox) {
    if (g_overlay_hide_requested.exchange(false) && g_overlay_friends_captured.load()) {
      const EOS_UI_HideFriendsOptions options{EOS_UI_HIDEFRIENDS_API_LATEST, epic_account_};
      EOS_UI_HideFriends(overlay_ui_, &options, this, OverlayFriendsHidden);
    }
    if (g_overlay_show_requested.exchange(false) && g_overlay_available.load()) {
      const EOS_UI_ShowFriendsOptions options{EOS_UI_SHOWFRIENDS_API_LATEST, epic_account_};
      EOS_UI_ShowFriends(overlay_ui_, &options, this, OverlayFriendsShown);
    }
    std::string cancelled;
    while (mailbox.Take("overlay-cancel", cancelled, overlay_cancelled_)) {
      if (!overlay_session_.empty() && cancelled == overlay_session_) FinishOverlayJoin(EOS_Canceled);
    }
    if (!overlay_session_.empty() && std::chrono::steady_clock::now() >= overlay_join_deadline_) {
      mailbox.Send("event", "{\"ev\":\"overlay.expired\"}", social_sent_);
      FinishOverlayJoin(EOS_TimedOut);
    }
    if (const auto completed = casual_room_.TakeOverlayCompletion())
      AcknowledgeOverlay(completed->first, completed->second);
    if (!overlay_pending_.details && overlay_pending_.lobby.empty()) return;
    auto pending = std::exchange(overlay_pending_, {});
    if (!overlay_session_.empty()) {
      if (pending.details) EOS_LobbyDetails_Release(pending.details);
      AcknowledgeOverlay(pending.event, EOS_AlreadyPending);
      return;
    }
    if (pending.details && casual_room_.IsRoom(tournament::GetLobbyInfo(pending.details))) {
      if (!casual_room_.JoinInvited(tournament::Details(pending.details), pending.event))
        AcknowledgeOverlay(pending.event, EOS_AlreadyPending);
      return;
    }
    if (pending.details && tournament_.Owns(tournament::GetLobbyInfo(pending.details))) {
      if (!tournament_.Join(tournament::Details(pending.details), pending.event))
        AcknowledgeOverlay(pending.event, EOS_AlreadyPending);
      return;
    }
    if (pending.details && casual_room_.OwnsDuel(tournament::GetLobbyInfo(pending.details))) {
      EOS_LobbyDetails_Release(pending.details);
      AcknowledgeOverlay(pending.event, EOS_NotFound);
      return;
    }
    const bool tournament_fight = pending.details && TournamentInvitation(pending.details).has_value();
    const std::string ad = pending.details ? RegisterRoom(pending.details, !tournament_fight, pending.invited) : RoomFromLobbyId(pending.lobby, true);
    if (ad.empty() || !offered_room_.details) {
      AcknowledgeOverlay(pending.event, EOS_NotFound);
      mailbox.Send("event", "{\"ev\":\"overlay.expired\"}", social_sent_);
      log_ << "overlay_invite=unavailable\n" << std::flush;
      return;
    }
    if (!mailbox.Send("event", "{\"ev\":\"overlay.join\",\"ad\":" + ad + '}', social_sent_)) {
      AcknowledgeOverlay(pending.event, EOS_UnexpectedError);
      return;
    }
    overlay_session_ = offered_room_.session;
    overlay_event_ = pending.event;
    overlay_join_deadline_ = std::chrono::steady_clock::now() + 10min;
    log_ << "overlay_invite=accepted\n" << std::flush;
  }

  void AcknowledgeOverlay(EOS_UI_EventId event, EOS_EResult result) {
    if (event == EOS_UI_EVENTID_INVALID) return;
    const EOS_UI_AcknowledgeEventIdOptions ack{EOS_UI_ACKNOWLEDGEEVENTID_API_LATEST, event, result};
    EOS_UI_AcknowledgeEventId(overlay_ui_, &ack);
  }

  void FinishTournamentOverlayJoin() { FinishOverlayJoin(lobby_result_); }

  void FinishOverlayJoin(EOS_EResult result) {
    if (overlay_session_.empty()) return;
    AcknowledgeOverlay(std::exchange(overlay_event_, EOS_UI_EVENTID_INVALID), result);
    overlay_session_.clear();
    log_ << "overlay_join=" << EOS_EResult_ToString(result) << '\n' << std::flush;
  }

  struct OverlayJoin {
    EOS_HLobbyDetails details = nullptr;
    EOS_UI_EventId event = EOS_UI_EVENTID_INVALID;
    std::string lobby;
    bool invited = false;
  };

  void QueueOverlayJoin(OverlayJoin join) {
    if (join.event != EOS_UI_EVENTID_INVALID && (join.event == overlay_pending_.event || join.event == overlay_event_)) {
      if (join.details) EOS_LobbyDetails_Release(join.details);
      return;
    }
    if (overlay_pending_.details || !overlay_pending_.lobby.empty()) {
      if (join.details) EOS_LobbyDetails_Release(join.details);
      AcknowledgeOverlay(join.event, EOS_AlreadyPending);
      return;
    }
    overlay_pending_ = std::move(join);
  }

  static void EOS_CALL OverlayInviteAccepted(const EOS_Lobby_LobbyInviteAcceptedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->LocalUserId != self.local_ || !info->InviteId) return;
    const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                 info->InviteId};
    EOS_HLobbyDetails details = nullptr;
    if (EOS_Lobby_CopyLobbyDetailsHandleByInviteId(self.lobby_, &copy, &details) == EOS_Success && details) {
      if (self.social_) self.social_->ForgetLobbyInvite(info->InviteId);
      self.QueueOverlayJoin({details, EOS_UI_EVENTID_INVALID, {}, true});
    }
  }

  static void EOS_CALL OverlayLobbyJoinAccepted(const EOS_Lobby_JoinLobbyAcceptedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->LocalUserId != self.local_) return;
    const EOS_Lobby_CopyLobbyDetailsHandleByUiEventIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYUIEVENTID_API_LATEST,
                                                                  info->UiEventId};
    EOS_HLobbyDetails details = nullptr;
    const auto result = EOS_Lobby_CopyLobbyDetailsHandleByUiEventId(self.lobby_, &copy, &details);
    if (result == EOS_Success && details) self.QueueOverlayJoin({details, info->UiEventId, {}});
    else self.AcknowledgeOverlay(info->UiEventId, result);
  }

  static void EOS_CALL OverlayPresenceJoinAccepted(const EOS_Presence_JoinGameAcceptedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->LocalUserId != self.epic_account_ || !info->JoinInfo) return;
    const std::string_view id = info->JoinInfo;
    if (id.size() == 32 && id.find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos)
      self.QueueOverlayJoin({nullptr, info->UiEventId, std::string(id)});
    else
      self.AcknowledgeOverlay(info->UiEventId, EOS_InvalidParameters);
  }

  static void EOS_CALL OverlayDisplayChanged(const EOS_UI_OnDisplaySettingsUpdatedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    const bool captured = info->bIsExclusiveInput == EOS_TRUE;
    const EOS_UI_GetFriendsExclusiveInputOptions options{
        EOS_UI_GETFRIENDSEXCLUSIVEINPUT_API_LATEST, self.epic_account_};
    g_overlay_friends_captured.store(captured &&
        EOS_UI_GetFriendsExclusiveInput(self.overlay_ui_, &options) == EOS_TRUE);
    g_overlay_captured.store(captured);
    self.log_ << "overlay_visible=" << (info->bIsVisible == EOS_TRUE)
              << " exclusive=" << (info->bIsExclusiveInput == EOS_TRUE) << '\n' << std::flush;
  }

  static void EOS_CALL OverlayFriendsShown(const EOS_UI_ShowFriendsCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    self.log_ << "overlay_show_friends=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  static void EOS_CALL OverlayFriendsHidden(const EOS_UI_HideFriendsCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    self.log_ << "overlay_hide_friends=" << EOS_EResult_ToString(info->ResultCode) << '\n' << std::flush;
  }

  std::promise<bool>* startup_ = nullptr;
  EOS_HUI overlay_ui_ = nullptr;
  EOS_NotificationId overlay_display_ = EOS_INVALID_NOTIFICATIONID;
  EOS_NotificationId overlay_invite_ = EOS_INVALID_NOTIFICATIONID;
  EOS_NotificationId overlay_lobby_join_ = EOS_INVALID_NOTIFICATIONID;
  EOS_NotificationId overlay_presence_join_ = EOS_INVALID_NOTIFICATIONID;
  EOS_HPresence overlay_presence_ = nullptr;
  OverlayJoin overlay_pending_;
  unsigned overlay_cancelled_ = 1;
  std::string overlay_session_;
  EOS_UI_EventId overlay_event_ = EOS_UI_EVENTID_INVALID;
  std::chrono::steady_clock::time_point overlay_join_deadline_{};
  bool desktop_crossplay_ready_ = false;
#endif

  bool Fail(const char* step, int error = 0) {
    log_ << "error=" << step << " code=" << error << '\n' << std::flush;
    failed_ = true;
    return false;
  }
  bool Fail(const char* step, EOS_EResult error) { return Fail(step, static_cast<int>(error)); }

  template <typename Ready>
  bool Wait(const char* step, Ready ready, bool cleanup = false, std::chrono::seconds limit = 30s) {
    const auto deadline = std::chrono::steady_clock::now() + (cleanup ? 3s : limit);
    do {
      EOS_Platform_Tick(platform_);
      if (!cleanup && (failed_ || StopRequested())) return false;
      if (ready()) return true;
      std::this_thread::sleep_for(5ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return Fail(step, EOS_TimedOut);
  }

  bool Login() {
    const auto product = Env("SSF2T_EOS_PRODUCT_ID");
    const auto sandbox = Env("SSF2T_EOS_SANDBOX_ID");
    const auto deployment = Env("SSF2T_EOS_DEPLOYMENT_ID");
    const auto client = Env("SSF2T_EOS_CLIENT_ID");
    const auto secret = Env("SSF2T_EOS_CLIENT_SECRET");
    const auto address = Env("SSF2T_EOS_DEV_AUTH_ADDRESS");
    const auto account = Env("SSF2T_EOS_DEV_AUTH_CREDENTIAL");
    // SSF2T_EOS_LOGIN=deviceid: no Epic account and no Dev Auth Tool, the player is this PC's EOS Device ID.
    const bool device = Env("SSF2T_EOS_LOGIN") == "deviceid";
    // SSF2T_EOS_LOGIN=epic: the player's own Epic account (persistent sign-in, else the Account Portal in the browser).
    // The Dev Auth Tool is for development only and is never part of this path.
    const bool epic = Env("SSF2T_EOS_LOGIN") == "epic";
    if (product.empty() || sandbox.empty() || deployment.empty() || client.empty() || secret.empty() ||
        (!device && !epic && (address.empty() || account.empty()))) return Fail("missing local EOS configuration");

    const auto result = InitializeEos();
    if (result != EOS_Success) return Fail("EOS initialize", result);
    initialized_ = true;
    EOS_Logging_SetLogLevel(EOS_LC_ALL_CATEGORIES, EOS_LOG_Off);
    EOS_Platform_Options options{};
    options.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
    options.ProductId = product.c_str();
    product_id_ = product;
    options.SandboxId = sandbox.c_str();
    options.DeploymentId = deployment.c_str();
    options.ClientCredentials = {client.c_str(), secret.c_str()};
    options.Flags = epic ? 0 : EOS_PF_DISABLE_OVERLAY;  // the Account Portal on a desktop needs the overlay components
#if !defined(__ANDROID__)
    EOS_Platform_RTCOptions rtc{};
    rtc.ApiVersion = EOS_PLATFORM_RTCOPTIONS_API_LATEST;
    // SSF2T_EOS_VOICE=0: the player turned voice chat off in the launcher; lobbies then offer no voice room.
    if (!device && Env("SSF2T_EOS_OPEN") == "1" && Env("SSF2T_EOS_MENU") == "casual" && Env("SSF2T_EOS_VOICE") != "0")
      options.RTCOptions = &rtc;
#ifdef _WIN32
    std::array<wchar_t, 32768> bridge_path{};
    HMODULE bridge_module = nullptr;
#if defined(SSF2T_EOS_GAME_BRIDGE)
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&g_native_stop), &bridge_module);
#endif
    const DWORD length = GetModuleFileNameW(bridge_module, bridge_path.data(), DWORD(bridge_path.size()));
    std::string xaudio_path;
    EOS_Windows_RTCOptions windows_rtc{};
    windows_rtc.ApiVersion = EOS_WINDOWS_RTCOPTIONS_API_LATEST;
    if (options.RTCOptions && length && length < bridge_path.size()) {
      const auto dll = fs::path(bridge_path.data()).parent_path() / "xaudio2_9redist.dll";
      std::error_code error;
      if (fs::is_regular_file(dll, error)) {
        const auto text = dll.u8string();
        xaudio_path.assign(reinterpret_cast<const char*>(text.data()), text.size());
        windows_rtc.XAudio29DllPath = xaudio_path.c_str();
        rtc.PlatformSpecificOptions = &windows_rtc;
      } else {
        options.RTCOptions = nullptr;
      }
    }
#endif
#endif
    platform_ = EOS_Platform_Create(&options);
    if (!platform_ && options.RTCOptions) {
      log_ << "voice_platform_unavailable\n" << std::flush;
      options.RTCOptions = nullptr;
      platform_ = EOS_Platform_Create(&options);
    }
    if (!platform_) return Fail("EOS platform create");
#ifdef _WIN32
    if (epic) {
      const EOS_Platform_GetDesktopCrossplayStatusOptions query{EOS_PLATFORM_GETDESKTOPCROSSPLAYSTATUS_API_LATEST};
      EOS_Platform_DesktopCrossplayStatusInfo info{};
      const auto status = EOS_Platform_GetDesktopCrossplayStatus(platform_, &query, &info);
#if defined(SSF2T_EOS_GAME_BRIDGE)
      desktop_crossplay_ready_ = status == EOS_Success && info.Status == EOS_EDesktopCrossplayStatus::EOS_DCS_OK;
#endif
      log_ << "desktop_crossplay code=" << int(status) << " status=" << int(info.Status) << '\n' << std::flush;
    }
#endif
#if defined(SSF2T_EOS_GAME_BRIDGE)
    SignalPlatformStartup(true);
#endif
    EOS_Platform_SetApplicationStatus(platform_, EOS_EApplicationStatus::EOS_AS_Foreground);
    EOS_Platform_SetNetworkStatus(platform_, EOS_ENetworkStatus::EOS_NS_Online);

    const auto auth = EOS_Platform_GetAuthInterface(platform_);
    const auto connect = EOS_Platform_GetConnectInterface(platform_);
    p2p_ = EOS_Platform_GetP2PInterface(platform_);
    if (!auth || !connect || !p2p_) return Fail("EOS Auth, Connect or P2P interface missing");
    if (device) return LoginDevice(connect);
    if (epic) return LoginEpic(auth, connect, sandbox + "/" + deployment);
    EOS_Auth_Credentials credentials{};
    credentials.ApiVersion = EOS_AUTH_CREDENTIALS_API_LATEST;
    credentials.Type = EOS_LCT_Developer;
    credentials.Id = address.c_str();
    credentials.Token = account.c_str();
    EOS_Auth_LoginOptions auth_options{};
    auth_options.ApiVersion = EOS_AUTH_LOGIN_API_LATEST;
    auth_options.Credentials = &credentials;
    auth_options.ScopeFlags = RequestedScopes();
    EOS_Auth_Login(auth, &auth_options, this, OnAuth);
    if (!Wait("Dev Auth login timeout", [&] { return epic_account_ != nullptr; })) return false;
    log_ << "auth_login=ok\n" << std::flush;
    return ConnectWithEpicAccount(auth, connect);
  }

  // Only what the application is permitted to ask for: a scope the portal has not enabled fails the whole sign-in.
  // The portal requires Friends, Online Presence and Country for this application, so they are the default;
  // SSF2T_EOS_SCOPES=basic asks for the basic profile only, and adding `manage` also asks for Friends management
  // (sending and answering friend requests), which the portal must have enabled.
  EOS_EAuthScopeFlags RequestedScopes() {
    const auto configured = Env("SSF2T_EOS_SCOPES");
    const std::string scopes = configured.empty() ? "friends,presence,country" : configured;
    const auto has = [&](const char* word) { return scopes.find(word) != std::string::npos; };
    auto flags = EOS_AS_BasicProfile;
    if (has("friends")) flags |= EOS_AS_FriendsList;
    if (has("presence")) flags |= EOS_AS_Presence;
    if (has("country")) flags |= EOS_AS_Country;
    manage_friends_ = has("manage");
    if (manage_friends_) flags |= EOS_AS_FriendsManagement;
    return flags;
  }

  // Where the sign-in is remembered between sessions: SSF2T_EOS_ACCOUNT_DIR (the game's online/account folder), else
  // this session's own folder.
  fs::path AccountFolder() const {
    const auto configured = Env("SSF2T_EOS_ACCOUNT_DIR");
    return configured.empty() ? own_ : fs::path(configured);
  }

  // Ticks EOS until ready or the limit passes, without failing the session: for optional information.
  template <typename Ready>
  bool Poll(Ready ready, std::chrono::seconds limit) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (std::chrono::steady_clock::now() < deadline && !failed_ && !StopRequested()) {
      EOS_Platform_Tick(platform_);
      if (ready()) return true;
      std::this_thread::sleep_for(5ms);
    }
    return false;
  }

  // Persistent sign-in first, without any window; only when that fails, the Account Portal. A refused or cancelled
  // portal never becomes another account. A stored sign-in is dropped when the sandbox or deployment changed, and
  // when the player signed out in the launcher (the sign-out file in the account folder).
  bool LoginEpic(EOS_HAuth auth, EOS_HConnect connect, const std::string& scope) {
    const fs::path account = AccountFolder();
    std::error_code ignored;
    fs::create_directories(account, ignored);
    const fs::path marker = account / "epic-login-scope.txt";
    std::string stored;
    {
      std::ifstream in(marker);
      std::getline(in, stored);
    }
    const bool sign_out = fs::exists(account / "sign-out", ignored);
    if (sign_out || (!stored.empty() && stored != scope)) {
      const EOS_Auth_DeletePersistentAuthOptions drop{EOS_AUTH_DELETEPERSISTENTAUTH_API_LATEST, nullptr};
      dropped_ = false;
      EOS_Auth_DeletePersistentAuth(auth, &drop, this, [](const EOS_Auth_DeletePersistentAuthCallbackInfo* info) {
        static_cast<EosBridge*>(info->ClientData)->dropped_ = true;
      });
      Poll([&] { return dropped_; }, 10s);
      fs::remove(account / "account.txt", ignored);
      fs::remove(account / "sign-out", ignored);
      log_ << (sign_out ? "epic_login=signed out on request\n" : "epic_login=stored sign-in of another sandbox dropped\n")
           << std::flush;
    }
    for (int attempt = 0; attempt < 2; ++attempt) {
      const bool persistent = attempt == 0;
      EOS_Auth_Credentials credentials{};
      credentials.ApiVersion = EOS_AUTH_CREDENTIALS_API_LATEST;
      credentials.Type = persistent ? EOS_LCT_PersistentAuth : EOS_LCT_AccountPortal;
      EOS_Auth_LoginOptions options{};
      options.ApiVersion = EOS_AUTH_LOGIN_API_LATEST;
      options.Credentials = &credentials;
      options.ScopeFlags = RequestedScopes();
      if (persistent) options.LoginFlags = EOS_LF_NO_USER_INTERFACE;
      auth_result_ = EOS_RequestInProgress;
      epic_account_ = nullptr;
      EOS_Auth_Login(auth, &options, this, OnEpicAuth);
      // The portal waits for a person in a browser: up to five minutes.
      if (!Wait(persistent ? "persistent sign-in timeout" : "Account Portal sign-in timeout",
                [&] { return auth_result_ != EOS_RequestInProgress; }, false, persistent ? 30s : 300s)) return false;
      log_ << "epic_login=" << (persistent ? "persistent" : "portal") << " code=" << int(auth_result_) << '\n' << std::flush;
      if (auth_result_ == EOS_Success) break;
      if (!persistent || auth_result_ == EOS_NoConnection || auth_result_ == EOS_TimedOut)
        return Fail("Epic account sign-in", auth_result_);
    }
    std::ofstream(marker, std::ios::trunc) << scope << '\n';
    if (!ConnectWithEpicAccount(auth, connect)) return false;
    WriteSignedInAccount(account);
    return true;
  }

  // The launcher shows the signed-in account: its display name and Epic account ID, nothing else.
  void WriteSignedInAccount(const fs::path& account) {
    std::array<char, EOS_EPICACCOUNTID_MAX_LENGTH + 1> id{};
    int32_t size = int32_t(id.size());
    if (EOS_EpicAccountId_ToString(epic_account_, id.data(), &size) != EOS_Success) return;
    std::string name;
    const EOS_HUserInfo users = EOS_Platform_GetUserInfoInterface(platform_);
    const EOS_UserInfo_QueryUserInfoOptions query{EOS_USERINFO_QUERYUSERINFO_API_LATEST, epic_account_, epic_account_};
    self_info_ = false;
    EOS_UserInfo_QueryUserInfo(users, &query, this, [](const EOS_UserInfo_QueryUserInfoCallbackInfo* info) {
      static_cast<EosBridge*>(info->ClientData)->self_info_ = true;
    });
    if (Poll([&] { return self_info_; }, 5s)) {
      const EOS_UserInfo_CopyUserInfoOptions copy{EOS_USERINFO_COPYUSERINFO_API_LATEST, epic_account_, epic_account_};
      EOS_UserInfo* info = nullptr;
      if (EOS_UserInfo_CopyUserInfo(users, &copy, &info) == EOS_Success && info) {
        if (info->DisplayName) name = info->DisplayName;
        EOS_UserInfo_Release(info);
      }
    }
    name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return c == '\n' || c == '\r'; }), name.end());
    const fs::path file = account / "account.txt";
    const fs::path temporary = account / "account.txt.tmp";
    {
      std::ofstream out(temporary, std::ios::trunc);
      out << "name=" << name << "\nid=" << id.data() << '\n';
    }
    std::error_code error;
    fs::rename(temporary, file, error);
    log_ << "epic_account=written\n" << std::flush;
  }

  static void EOS_CALL OnEpicAuth(const EOS_Auth_LoginCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->ResultCode == EOS_Success) self.epic_account_ = info->LocalUserId;
    self.auth_result_ = info->ResultCode;
  }

  bool ConnectWithEpicAccount(EOS_HAuth auth, EOS_HConnect connect) {
    EOS_Auth_CopyIdTokenOptions copy{EOS_AUTH_COPYIDTOKEN_API_LATEST, epic_account_};
    EOS_Auth_IdToken* token = nullptr;
    const auto copied = EOS_Auth_CopyIdToken(auth, &copy, &token);
    if (copied != EOS_Success || !token) return Fail("copy Epic ID token", copied);
    const EOS_Connect_Credentials id{EOS_CONNECT_CREDENTIALS_API_LATEST, token->JsonWebToken, EOS_ECT_EPIC_ID_TOKEN};
    const EOS_Connect_LoginOptions connect_options{EOS_CONNECT_LOGIN_API_LATEST, &id, nullptr};
    EOS_Connect_Login(connect, &connect_options, this, OnConnect);
    EOS_Auth_IdToken_Release(token);
    if (!Wait("EOS Connect login timeout", [&] { return local_ != nullptr; })) return false;
    log_ << "connect_login=ok\n" << std::flush;
    return true;
  }

  bool LoginDevice(EOS_HConnect connect) {
    const EOS_Connect_CreateDeviceIdOptions create{EOS_CONNECT_CREATEDEVICEID_API_LATEST, "PC"};
    device_result_ = EOS_RequestInProgress;
    EOS_Connect_CreateDeviceId(connect, &create, this, OnDeviceId);
    if (!Wait("EOS Device ID timeout", [&] { return device_result_ != EOS_RequestInProgress; })) return false;
    // DuplicateNotAllowed: this PC already has its Device ID.
    if (device_result_ != EOS_Success && device_result_ != EOS_DuplicateNotAllowed)
      return Fail("create EOS Device ID", device_result_);
    const EOS_Connect_Credentials id{EOS_CONNECT_CREDENTIALS_API_LATEST, nullptr, EOS_ECT_DEVICEID_ACCESS_TOKEN};
    EOS_Connect_UserLoginInfo user{};
    user.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST;
    user.DisplayName = "SSF2T";
    const EOS_Connect_LoginOptions options{EOS_CONNECT_LOGIN_API_LATEST, &id, &user};
    EOS_Connect_Login(connect, &options, this, OnConnect);
    if (!Wait("EOS Connect login timeout", [&] { return local_ != nullptr; })) return false;
    log_ << "connect_login=ok\n" << std::flush;
    return true;
  }

  static void EOS_CALL OnDeviceId(const EOS_Connect_CreateDeviceIdCallbackInfo* info) {
    static_cast<EosBridge*>(info->ClientData)->device_result_ = info->ResultCode;
  }

  static void EOS_CALL OnAuth(const EOS_Auth_LoginCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->ResultCode == EOS_Success) self.epic_account_ = info->LocalUserId;
    else self.Fail("Dev Auth login", info->ResultCode);
  }

  static void EOS_CALL OnConnect(const EOS_Connect_LoginCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->ResultCode == EOS_Success) {
      self.local_ = info->LocalUserId;
      return;
    }
    if (info->ResultCode == EOS_InvalidUser && info->ContinuanceToken && Env("SSF2T_EOS_PROVISION_MISSING_USERS") == "1") {
      const EOS_Connect_CreateUserOptions options{EOS_CONNECT_CREATEUSER_API_LATEST, info->ContinuanceToken};
      EOS_Connect_CreateUser(EOS_Platform_GetConnectInterface(self.platform_), &options, &self, OnCreateUser);
      return;
    }
    self.Fail(info->ResultCode == EOS_InvalidUser ? "sandbox Product User not provisioned" : "EOS Connect login",
              info->ResultCode);
  }

  static void EOS_CALL OnCreateUser(const EOS_Connect_CreateUserCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->ResultCode == EOS_Success) {
      self.local_ = info->LocalUserId;
      self.log_ << "connect_user=provisioned\n" << std::flush;
    } else {
      self.Fail("EOS Connect create user", info->ResultCode);
    }
  }

  bool Publish(const std::string& name, const char* value) {
    const auto destination = own_ / name;
    const auto pending = own_ / (name + ".tmp");
    std::ofstream out(pending);
    out << value << '\n';
    out.close();
    std::error_code error;
    if (out) fs::rename(pending, destination, error);
    return (out && !error) || Fail("publish local bridge marker");
  }

  bool ConfigureRoute(const std::string& route) {
    if (route.empty()) return true;
    if (route != "direct" && route != "relay" && route != "auto") return Fail("invalid EOS route option");
    const EOS_P2P_SetRelayControlOptions options{EOS_P2P_SETRELAYCONTROL_API_LATEST,
                                               route == "relay" ? EOS_RC_ForceRelays
                                               : route == "auto" ? EOS_RC_AllowRelays : EOS_RC_NoRelays};
    const auto result = EOS_P2P_SetRelayControl(p2p_, &options);
    if (result != EOS_Success) return Fail("configure EOS relay control", result);
    // Read the setting back from the SDK: the log shows what is in force, not what was asked for.
    const EOS_P2P_GetRelayControlOptions query{EOS_P2P_GETRELAYCONTROL_API_LATEST};
    EOS_ERelayControl applied{};
    if (EOS_P2P_GetRelayControl(p2p_, &query, &applied) == EOS_Success)
      log_ << "relay_control="
           << (applied == EOS_RC_ForceRelays ? "force" : applied == EOS_RC_AllowRelays ? "allow" : "none") << '\n'
           << std::flush;
    return true;
  }

  bool ExchangePuid(EOS_ProductUserId& other, bool& first) {
    char id[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
    int32_t length = sizeof(id);
    const auto result = EOS_ProductUserId_ToString(local_, id, &length);
    if (result != EOS_Success) return Fail("serialize local Product User Id", result);
    if (!Publish("puid", id)) return false;
    published_id_ = true;
    return Wait("peer Product User Id timeout", [&] {
          std::string peer_id;
          std::ifstream(peer_ / "puid") >> peer_id;
          if (peer_id.empty()) return false;
          if (peer_id == id) return Fail("two distinct sandbox Product User Ids are required");
          if (peer_id.size() != EOS_PRODUCTUSERID_MAX_LENGTH ||
              peer_id.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
            return Fail("invalid peer Product User Id");
          other = EOS_ProductUserId_FromString(peer_id.c_str());
          first = std::string_view(id) < std::string_view(peer_id);
          return EOS_ProductUserId_IsValid(other) == EOS_TRUE;
        });
  }

  bool OpenPeer() {
    bool first = false;
    const auto route = Env("SSF2T_EOS_ROUTE");
    return ConfigureRoute(route) && ExchangePuid(remote_, first) && ConnectPeer(route.empty() || first, "listening");
  }

  bool ListenForPeer() {
    if (request_ != EOS_INVALID_NOTIFICATIONID) return true;
    const EOS_P2P_AddNotifyPeerConnectionRequestOptions options{
        EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST, local_, &socket_id_};
    request_ = EOS_P2P_AddNotifyPeerConnectionRequest(p2p_, &options, this, OnRequest);
    return request_ != EOS_INVALID_NOTIFICATIONID || Fail("subscribe EOS P2P requests");
  }

  void StopListeningForPeer() {
    if (request_ != EOS_INVALID_NOTIFICATIONID) EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p_, request_);
    request_ = EOS_INVALID_NOTIFICATIONID;
    joining_owner_ = nullptr;
    pending_owner_request_ = false;
  }

  bool ConnectPeer(bool initiate, const std::string& marker, bool background = false) {
    if (open_ && !menu_started_) initiate = true;
    if (!ListenForPeer()) return false;
    const EOS_P2P_AddNotifyPeerConnectionEstablishedOptions established{
        EOS_P2P_ADDNOTIFYPEERCONNECTIONESTABLISHED_API_LATEST, local_, &socket_id_};
    established_ = EOS_P2P_AddNotifyPeerConnectionEstablished(p2p_, &established, this, OnEstablished);
    if (established_ == EOS_INVALID_NOTIFICATIONID) return Fail("subscribe EOS P2P establishment");
    if (!open_ && (!Publish(marker, "1") ||
        !Wait("peer listening timeout", [&] { return fs::exists(peer_ / marker); }))) return false;
    const bool accept_pending = std::exchange(pending_owner_request_, false) && joining_owner_ == remote_;
    joining_owner_ = nullptr;
    if (initiate || accept_pending) {
      if (!Accept()) return false;
      log_ << (initiate ? "connection=initiated\n" : "connection=accepted_pending\n") << std::flush;
    }
    if (background) return true;
    return Wait("EOS P2P connection timeout", [&] { return route_ != EOS_NCT_NoConnection; });
  }

  bool RestoreRotationPolicy() {
    if (!rotation_relay_) return true;
    if (!ConfigureRoute("auto")) return false;
    rotation_relay_ = false;
    return true;
  }

  bool ClosePeer() {
    rotation_waiting_ = false;
    rotation_drain_ = false;
    if (!RestoreRotationPolicy()) return false;
    if (room_relay_) {
      if (!ConfigureRoute("auto")) return false;
      room_relay_ = false;
    }
    StopListeningForPeer();
    if (established_ != EOS_INVALID_NOTIFICATIONID) EOS_P2P_RemoveNotifyPeerConnectionEstablished(p2p_, established_);
    established_ = EOS_INVALID_NOTIFICATIONID;
    ClearPeerPing();
    ping_ggpo_count_ = menu_ggpo_sent_;
    ping_sent_at_ = ping_pong_at_ = ping_ggpo_at_ = {};
    if (!p2p_ || !local_ || !remote_) return true;
    const EOS_P2P_CloseConnectionOptions options{EOS_P2P_CLOSECONNECTION_API_LATEST, local_, remote_, &socket_id_};
    const auto result = EOS_P2P_CloseConnection(p2p_, &options);
    const bool connected = route_ != EOS_NCT_NoConnection;
    remote_ = nullptr;
    route_ = EOS_NCT_NoConnection;
    peer_gone_ = false;
    if (result != EOS_Success) return Fail("close EOS P2P connection", result);
    if (connected && !failed_) log_ << "connection=closed\n" << std::flush;
    return true;
  }

  bool RunLobby() {
    lobby_ = EOS_Platform_GetLobbyInterface(platform_);
    if (!lobby_) return Fail("EOS Lobby interface missing");
    bool first = false;
    if (!ConfigureRoute(Env("SSF2T_EOS_ROUTE")) || !ExchangePuid(invite_peer_, first)) return false;
    if (casual_) {
      casual_bucket_ = socket_id_.SocketName;
      if (!RunCasualProbes()) return false;
    } else if (lobby_owner_) {
      if (!Wait("EOS invite listener timeout", [&] { return fs::exists(peer_ / "invite-listening"); })) return false;
    } else {
      const EOS_Lobby_AddNotifyLobbyInviteReceivedOptions notify{EOS_LOBBY_ADDNOTIFYLOBBYINVITERECEIVED_API_LATEST};
      invite_notify_ = EOS_Lobby_AddNotifyLobbyInviteReceived(lobby_, &notify, this, OnInvite);
      if (invite_notify_ == EOS_INVALID_NOTIFICATIONID) return Fail("subscribe EOS lobby invites");
      if (!Publish("invite-listening", "1")) return false;
    }

    const auto socket_length = std::strlen(socket_id_.SocketName);
    if (socket_length + 1 >= sizeof(socket_id_.SocketName)) return Fail("EOS lobby socket name too long");
    char sequence = '1';
    for (const std::string scenario : {"delayed", "reopened"}) {
      socket_id_.SocketName[socket_length] = sequence++;
      log_ << "lobby_session=" << scenario << '\n' << std::flush;
      const bool entered = casual_ ? EnterCasual(scenario) : lobby_owner_ ? HostLobby() : JoinInvite();
      if (!entered ||
          !Wait("EOS lobby membership timeout", [&] { return ReadLobbyPeer(); })) return false;
      log_ << "lobby_members=2\n" << std::flush;
      Packet stale{};
      while (udp_.Read(stale, game_port_) > 0) {}
      if (!ConnectPeer(lobby_owner_, scenario + "-listening") || !Publish(scenario + "-ready", "1") ||
          !Pump(scenario) || !ClosePeer()) return false;

      const auto lobby_closed = scenario + "-lobby-closed";
      if (lobby_owner_ && !Wait("EOS lobby guest leave timeout", [&] { return fs::exists(peer_ / lobby_closed); }))
        return false;
      if (!CloseLobby() || !Publish(lobby_closed, "1")) return false;
    }
    return true;
  }

  static void EOS_CALL OnMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (!info->LobbyId || self.lobby_id_ != info->LobbyId) return;
    // Ignore spectators, unrelated rooms, promotions and our own leave.
    if ((!self.remote_ || info->TargetUserId != self.remote_) &&
        !(info->TargetUserId == self.local_ && info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_CLOSED)) return;
    const char* reason = nullptr;
    switch (info->CurrentStatus) {
      case EOS_ELobbyMemberStatus::EOS_LMS_LEFT: reason = "left"; break;
      case EOS_ELobbyMemberStatus::EOS_LMS_CLOSED: reason = "closed"; break;
      case EOS_ELobbyMemberStatus::EOS_LMS_DISCONNECTED: reason = "member_disconnected"; break;
      case EOS_ELobbyMemberStatus::EOS_LMS_KICKED: reason = "kicked"; break;
      default: return;
    }
    self.member_end_match_ = GuestSessionId(self.lobby_id_);
    self.member_end_reason_ = reason;
  }

  bool RunMenu(uint16_t bridge_port) {
    lobby_ = EOS_Platform_GetLobbyInterface(platform_);
    if (!lobby_) return Fail("EOS Lobby interface missing");
    const EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions member_status{
        EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST};
    member_status_notify_ = EOS_Lobby_AddNotifyLobbyMemberStatusReceived(lobby_, &member_status, this, OnMemberStatus);
    if (member_status_notify_ == EOS_INVALID_NOTIFICATIONID) return Fail("subscribe lobby member status");
    if (!ConfigureRoute(Env("SSF2T_EOS_ROUTE"))) return false;
    menu_ggpo_port_ = ssf2t::online::EosMenuPort(Env("SSF2T_EOS_GGPO_PORT"));
    const auto ggpo_bridge = ssf2t::online::EosMenuPort(Env("SSF2T_EOS_GGPO_BRIDGE"));
    if (!menu_ggpo_port_ || !ggpo_bridge || !menu_ggpo_udp_.Open(ggpo_bridge))
      return Fail("open EOS menu GGPO loopback socket");
    // SSF2T_EOS_OPEN=1 (casual menu only): like a normal online match. Nothing is exchanged outside EOS: the player
    // who creates the match owns the lobby, the one who searches joins whoever advertises the same bucket.
    open_ = casual_ && Env("SSF2T_EOS_OPEN") == "1";
    bool first = false;
    if (!open_ && !ExchangePuid(invite_peer_, first)) return false;
    casual_bucket_ = socket_id_.SocketName;
    // The image both games run decides what this side advertises and accepts: Base013 and TU023 do not mix. The
    // game's hello carries no guest here (identity stays in the game), so the launcher names it.
    if (const auto guest = Env("SSF2T_EOS_GUEST"); !guest.empty()) {
      if (guest != "base013" && guest != "tu023") return Fail("unsupported EOS menu guest");
      menu_guest_ = guest;
    }
    log_ << "menu_guest=" << menu_guest_ << '\n' << std::flush;
    ranked_ = Env("SSF2T_EOS_RANKED") == "1";
    ranked_ui_ = ranked_ && Env("SSF2T_EOS_RANKED_UI") == "1";
    menu_ranked_ = ranked_ && !ranked_ui_;
    if (ranked_ && !RankedStartup()) return false;
    if (!lobby_owner_ && !casual_) {
      const EOS_Lobby_AddNotifyLobbyInviteReceivedOptions notify{EOS_LOBBY_ADDNOTIFYLOBBYINVITERECEIVED_API_LATEST};
      invite_notify_ = EOS_Lobby_AddNotifyLobbyInviteReceived(lobby_, &notify, this, OnInvite);
      if (invite_notify_ == EOS_INVALID_NOTIFICATIONID) return Fail("subscribe EOS menu invites");
    }
    if (open_ && epic_account_) {
      if (!StartSocial()) return false;
#if defined(SSF2T_EOS_GAME_BRIDGE)
      StartOverlay();
#endif
      voice_.Start(platform_, lobby_, local_, log_);
      if (menu_guest_ == "tu023") {
        casual_room_voice_.Start(platform_, lobby_, local_, log_);
        casual_room_.Configure(lobby_, p2p_, local_, casual_bucket_, casual_room_voice_.Available());
        std::error_code voice_directory;
        fs::create_directories(own_ / "casual-voice", voice_directory);
        if (!voice_directory) casual_voice_mailbox_.emplace(own_ / "casual-voice");
      }
    }
    if (open_ && epic_account_ && menu_guest_ == "tu023") {
      const EOS_Lobby_AddNotifyLobbyInviteReceivedOptions notify{EOS_LOBBY_ADDNOTIFYLOBBYINVITERECEIVED_API_LATEST};
      tournament_invite_notify_ = EOS_Lobby_AddNotifyLobbyInviteReceived(lobby_, &notify, this, OnTournamentInvite);
      if (tournament_invite_notify_ != EOS_INVALID_NOTIFICATIONID)
        tournament_.Configure(lobby_, local_, casual_bucket_, social_privacy_ == social::Privacy::kFull);
    }
    if (!Publish("menu-auth-ready", "1")) return false;
    ssf2t::online::EosMenuMailbox mailbox(own_);
    ssf2t::online::EosMenuMailbox social_mailbox(own_ / "social");
    const IdleWait idle;
    log_ << "menu_wait=" << idle.Kind() << '\n' << std::flush;
    menu_started_ = true;
    const EOS_P2P_SocketId probe_socket = ProbeSocket();
    const EOS_P2P_AddNotifyPeerConnectionRequestOptions probe_options{
        EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST, local_, &probe_socket};
    probe_request_ = EOS_P2P_AddNotifyPeerConnectionRequest(p2p_, &probe_options, this, OnProbeRequest);
    probe_.Start();
    const double cpu_start = ProcessCpuMs();
    const auto menu_start = std::chrono::steady_clock::now();
    while (!StopRequested()) {
      // How often this process really wakes: it asks to sleep 1 ms.
      if (const auto gap = loop_gaps_.Mark(); gap >= 20) events_.Add("loop", gap);
      const auto woke = BridgeStats() ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
      EOS_Platform_Tick(platform_);
      if (failed_) return false;
      if (!member_end_reason_.empty()) {
        const auto reason = std::exchange(member_end_reason_, {});
        const auto match = std::exchange(member_end_match_, {});
        if (!lobby_id_.empty() && match == GuestSessionId(lobby_id_)) {
          log_ << "peer_membership_end=" << reason << '\n' << std::flush;
          if (!MenuEvent(mailbox, "{\"ev\":\"match.ended\",\"match\":" +
              ssf2t::online::social_wire::Quote(match) + ",\"reason\":" +
              ssf2t::online::social_wire::Quote(reason) + "}")) return false;
        }
      }
      std::string request;
      if (ranked_ui_ || tournament_.enabled()) {
        while (mailbox.Take("match-mode", request, menu_mode_received_)) {
          const bool next_ranked = ranked_ui_ && request == "ranked";
          const bool next_tournament = tournament_.enabled() && request == "tournament";
          const bool changing_mode = next_ranked != menu_ranked_ || next_tournament != menu_tournament_;
          // A departed peer can leave the old public room open even after the game returns to its menu.
          // A deliberate switch of mode retires that empty room before hosting or searching in the new mode.
          if (changing_mode && open_ && lobby_owner_ && !lobby_id_.empty() && !remote_ &&
              !ranked_in_fight_ && !tournament_pair_ && !casual_duel_ && ranked_leave_.empty()) {
            if (!CloseLobby()) return false;
            log_ << "menu_lobby=closed_on_mode_change\n" << std::flush;
          }
          if (lobby_id_.empty()) {
            menu_ranked_ = next_ranked;
            menu_tournament_ = next_tournament;
          }
        }
      }
      if (ranked_ui_) {
        while (mailbox.Take("leaderboard-ask", request, menu_board_asked_)) {
          if (!MenuLeaderboard(mailbox, request)) return false;
        }
      }
      // Exercise incompatible searches before the guest begins its timed menu operation.
      if (ranked_ && !lobby_owner_ && !ranked_filters_checked_ && fs::exists(own_ / "ranked-probe")) {
        EOS_HLobbyDetails compatible = nullptr;
        if (!FindCasual(kRankedFilters, &compatible)) return false;
        EOS_LobbyDetails_Release(compatible);
        if (!ProbeRankedFilters() || !Publish("ranked-probe-ready", "1")) return false;
        ranked_filters_checked_ = true;
      }
      if (ranked_ && !TickRanked(mailbox)) return false;
      PumpTournament(mailbox, social_mailbox);
      const auto casual_now = std::chrono::steady_clock::now();
      if (casual_voice_mailbox_) casual_room_.SetDisplayName(PublishedName());
      const std::string stream_match = casual_duel_ && casual_duel_->first && !lobby_id_.empty()
                                          ? GuestSessionId(lobby_id_) : std::string{};
      if (casual_room_.Native() && remote_ && !rotation_waiting_)
        casual_room_.ObserveNativeFight(mailbox, remote_, GuestSessionId(lobby_id_), casual_now);
      casual_room_.Pump(mailbox, casual_now, casual_duel_ ? &*casual_duel_ : nullptr, stream_match);
      if (const auto pair = casual_room_.TakeNativePair(mailbox, casual_now, rotation_waiting_ ? nullptr : remote_)) {
        const bool first = local_ == pair->first;
        const auto next = first ? pair->second : local_ == pair->second ? pair->first : nullptr;
        log_ << "native_order=" << (!pair->first ? "retired" : first ? "first" : next ? "second" : "spectator")
             << '\n' << std::flush;
        if (next != remote_ || (next && first != playing_first_)) {
          log_ << "native_player_match rotation role=" << (first ? "first" : next ? "second" : "spectator") << '\n' << std::flush;
          if (remote_) {
            if (!ClosePeer()) return false;
            if (!MenuEvent(mailbox, "{\"ev\":\"match.ended\",\"match\":\"" + GuestSessionId(lobby_id_) +
                                    "\",\"reason\":\"native_rotation\"}")) return false;
          }
          secret_effective_ = -1;
          secret_peer_.clear();
          secret_next_ = {};
          if (next) {
            remote_ = next;
            if (!MenuConnect(mailbox, bridge_port, first)) {
              failed_ = false;
              if (!ClosePeer()) return false;
              log_ << "native_player_match rotation connection failed\n" << std::flush;
            }
          }
        }
      }
      if (rotation_waiting_) {
        const bool wrong_link = rotation_requires_relay_ && route_ == EOS_NCT_DirectConnection;
        if (rotation_confirmed_ && !wrong_link && route_ != EOS_NCT_NoConnection) {
          log_ << "native_player_match rotation verified\n" << std::flush;
          rotation_waiting_ = false;
          if (!RestoreRotationPolicy() || !AnnounceMenuPeer(mailbox, bridge_port, true)) return false;
        } else if (casual_now >= rotation_until_) {
          log_ << "native_player_match rotation connection timeout\n" << std::flush;
          if (!ClosePeer()) return false;
        } else if (rotation_drain_) {
          if (casual_now >= rotation_probe_) {
            rotation_drain_ = false;
            if (!ConfigureRoute("relay")) return false;
            rotation_relay_ = !rotation_requires_relay_;
            room_relay_ = rotation_requires_relay_ && Env("SSF2T_EOS_ROUTE") != "relay";
            if (!ConnectPeer(true, {}, true)) return false;
          }
        } else if ((rotation_auto_ || rotation_requires_relay_) && !rotation_retried_ &&
                   casual_now >= rotation_fallback_) {
          // The SDK can report a direct connection to one side only. Drop just
          // this pair's socket and let EOS drain it before opening a relay.
          const auto peer = remote_;
          if (!ClosePeer()) return false;
          remote_ = peer;
          rotation_waiting_ = rotation_drain_ = rotation_retried_ = true;
          rotation_confirmed_ = false;
          rotation_token_ = NowUs();
          rotation_probe_ = casual_now + 250ms;
          if (rotation_requires_relay_) {
            if (!ConfigureRoute("relay")) return false;
            room_relay_ = Env("SSF2T_EOS_ROUTE") != "relay";
            casual_room_.DrainRoomLink(peer, rotation_probe_);
          }
          SetMenuSocket(GuestSessionId(lobby_id_), true);
          log_ << "native_player_match rotation retry relay\n" << std::flush;
        } else if (casual_now >= rotation_probe_) {
          // An establishment notification on one machine alone is not proof that
          // both ends have switched. Keep the owner's VDP route until a round trip.
          SendPing(remote_, socket_id_, 3, rotation_token_, true);
          rotation_probe_ = casual_now + 250ms;
        }
      }
      casual_room_.PumpNativeRoutes(mailbox, casual_now, rotation_waiting_ ? nullptr : remote_);
      if ((!casual_room_.Id().empty() || casual_duel_) && !casual_room_.Native()) {
        if (!PumpCasualDuel(mailbox, social_mailbox, casual_now)) return false;
      }
      if (casual_voice_mailbox_ && casual_now >= casual_voice_poll_) {
        casual_room_voice_.PumpGroup(*casual_voice_mailbox_, casual_room_.Id(), casual_room_.Members(), casual_now);
        casual_voice_poll_ = casual_now + 50ms;
      }
      if (!ranked_leave_.empty() && (ranked_finished_ || std::chrono::steady_clock::now() >= ranked_leave_deadline_)) {
        const auto leave = std::exchange(ranked_leave_, {});
        if (!MenuRequest(mailbox, leave)) return false;
      }
      while (mailbox.Take("request", request, menu_received_)) {
        if (!MenuRequest(mailbox, request)) return false;
      }
      if (!invite_id_.empty() && !menu_invite_shown_ && !MenuInvite(mailbox)) return false;
      if (social_ && !PumpSocial(social_mailbox)) return false;
#if defined(SSF2T_EOS_GAME_BRIDGE)
      PumpOverlay(social_mailbox);
#endif
      if (!lobby_id_.empty() && !remote_ && !casual_room_.RoutingNativeRoom() && ReadLobbyPeer()) {
        if (!MenuConnect(mailbox, bridge_port)) {
          if (StopRequested()) return false;
          const bool assigned = tournament_pair_ || casual_duel_;
          const auto join_sequence = menu_join_sequence_;
          failed_ = false;
          if (casual_duel_) InterruptCasualDuel();
          else if (tournament_pair_) TournamentInterrupted();
          const auto match = GuestSessionId(lobby_id_);
          const bool was_owner = lobby_owner_;
          // A route can fail while a disconnected guest is rejoining. Keep
          // the owner's native Casual room searchable, just as after an
          // established peer times out. Ranked and assigned duels still end.
          const bool keep_room = was_owner && open_ && casual_ && NativeCasual() &&
                                 !menu_ranked_ && !menu_tournament_ && !assigned;
          if (keep_room && RetainCasualLobby("connection_failure")) {
            if (!MenuEvent(mailbox, "{\"ev\":\"match.ended\",\"match\":" +
                                         ssf2t::online::social_wire::Quote(match) + ",\"reason\":\"disconnect\"}")) return false;
            continue;
          }
          if (!ClosePeer() || !CloseLobby()) return false;
          if (was_owner) {
            if (!MenuEvent(mailbox, "{\"ev\":\"match.ended\",\"match\":" +
                                         ssf2t::online::social_wire::Quote(match) + ",\"reason\":\"disconnect\"}")) return false;
          } else if (!MenuEvent(mailbox, "{\"re\":" + std::to_string(join_sequence) +
                                             (assigned ? ",\"code\":\"tournament_connection_failed\"}"
                                                       : ",\"code\":\"peer_timeout\"}"))) return false;
        }
      }
      if (!rotation_waiting_ && !PumpSecret(mailbox)) return false;
      if (remote_ && !rotation_waiting_ && (!Forward() || !Forward(menu_ggpo_udp_, menu_ggpo_port_, kMenuGgpoChannel,
                                              menu_ggpo_sent_, menu_ggpo_received_))) return false;
      ServePings();
      PingPeer();
      if (BridgeStats())  // time a datagram can wait behind this iteration's own work
        loop_work_.Add(uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(
                                    std::chrono::steady_clock::now() - woke).count() / 100));
      idle.Wait();
    }
    if (BridgeStats()) {
      const double wall =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - menu_start).count();
      const double used = ProcessCpuMs() - cpu_start;  // includes the router probe thread
      log_ << "menu_cpu cpu_ms=" << int64_t(used) << " wall_ms=" << int64_t(wall)
           << " percent_of_one_core=" << (wall > 0 ? used * 100.0 / wall : 0.0) << '\n';
    }
#if defined(__linux__) && !defined(__ANDROID__)
    if (GameParentExited()) log_ << "menu_stop=parent_exit\n";
#endif
    log_ << "menu_control_datagrams sent=" << sent_ << " received=" << received_ << '\n' << std::flush;
    log_ << "menu_ggpo_datagrams sent=" << menu_ggpo_sent_ << " received=" << menu_ggpo_received_ << '\n';
    log_ << "menu_loop iterations=" << loop_gaps_.count << " p50_ms=" << loop_gaps_.Percentile(50)
         << " p95_ms=" << loop_gaps_.Percentile(95) << " p99_ms=" << loop_gaps_.Percentile(99)
         << " max_ms=" << loop_gaps_.max_ms << " per_s=" << (loop_gaps_.total ? loop_gaps_.count * 1000ull / loop_gaps_.total : 0)
         << " work_p50_us=" << loop_work_.Percentile(50) * 100 << " work_p99_us=" << loop_work_.Percentile(99) * 100
         << " work_max_us=" << loop_work_.max_ms * 100ull << '\n';
    // Datagrams as the local game hands them over, then (arrivals) as they come from the peer: comparing both ends
    // tells a late sender from a late network.
    log_ << "menu_ggpo_departures count=" << ggpo_out_gaps_.count << " gap_p50_ms=" << ggpo_out_gaps_.Percentile(50)
         << " gap_p95_ms=" << ggpo_out_gaps_.Percentile(95) << " gap_p99_ms=" << ggpo_out_gaps_.Percentile(99)
         << " gap_max_ms=" << ggpo_out_gaps_.max_ms << '\n';
    log_ << "menu_ggpo_arrivals count=" << ggpo_gaps_.count << " missing=" << ggpo_missing_ << " late=" << ggpo_late_
         << " gap_p50_ms=" << ggpo_gaps_.Percentile(50) << " gap_p95_ms=" << ggpo_gaps_.Percentile(95)
         << " gap_p99_ms=" << ggpo_gaps_.Percentile(99)
         << " gap_max_ms=" << ggpo_gaps_.max_ms << '\n';
    // Which route each GGPO datagram used, from the connection type EOS reported at that moment.
    log_ << "menu_ggpo_by_route direct_sent=" << route_sent_[0] << " direct_received=" << route_received_[0]
         << " relay_sent=" << route_sent_[1] << " relay_received=" << route_received_[1] << '\n' << std::flush;
    return true;
  }

  // ---- Ranked (docs/ranked.md) ------------------------------------------------------------------------------------
  // Epic keeps the record (stats SSF2T_ELO/WINS/LOSSES/MATCHES, board SSF2T_RANKED) and each client writes only its own,
  // so integrity is by honour. The rules and the ledger that keeps a result from counting twice are in online/ranked.h.

  struct Async { EOS_EResult result = EOS_RequestInProgress; };

  template <typename Info>
  static void EOS_CALL OnAsync(const Info* info) {
    auto* handle = static_cast<std::shared_ptr<Async>*>(info->ClientData);
    (*handle)->result = info->ResultCode;
    delete handle;
  }

  static void* AsyncHandle(const std::shared_ptr<Async>& state) { return new std::shared_ptr<Async>(state); }

  // Waits for an Epic call without failing the bridge when the network is slow: the caller decides what that means.
  bool AwaitSoft(const std::shared_ptr<Async>& state, int seconds) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (state->result == EOS_RequestInProgress && std::chrono::steady_clock::now() < deadline) {
      EOS_Platform_Tick(platform_);
      std::this_thread::sleep_for(5ms);
    }
    return state->result != EOS_RequestInProgress;
  }

  // The four stats of a player (any player: reading is public); one Epic has never seen has the starting record.
  std::optional<rk::Record> ReadRecord(EOS_ProductUserId user) {
    const auto stats = EOS_Platform_GetStatsInterface(platform_);
    const char* names[] = {rk::kStatElo, rk::kStatWins, rk::kStatLosses, rk::kStatMatches};
    const EOS_Stats_QueryStatsOptions query{EOS_STATS_QUERYSTATS_API_LATEST, local_, EOS_STATS_TIME_UNDEFINED,
                                           EOS_STATS_TIME_UNDEFINED, names, 4, user};
    const auto state = std::make_shared<Async>();
    EOS_Stats_QueryStats(stats, &query, AsyncHandle(state), OnAsync<EOS_Stats_OnQueryStatsCompleteCallbackInfo>);
    if (!AwaitSoft(state, 15)) {
      log_ << "ranked read=timeout\n" << std::flush;
      return {};
    }
    if (state->result != EOS_Success && state->result != EOS_NotFound) {
      log_ << "ranked read=error code=" << int(state->result) << '\n' << std::flush;
      return {};
    }
    rk::Record record;
    const auto copy_stat = [&](const char* name, int32_t& out) {
      const EOS_Stats_CopyStatByNameOptions copy{EOS_STATS_COPYSTATBYNAME_API_LATEST, user, name};
      EOS_Stats_Stat* stat = nullptr;
      if (EOS_Stats_CopyStatByName(stats, &copy, &stat) == EOS_Success && stat) {
        out = stat->Value;
        EOS_Stats_Stat_Release(stat);
      }
    };
    copy_stat(rk::kStatElo, record.elo);
    copy_stat(rk::kStatWins, record.wins);
    copy_stat(rk::kStatLosses, record.losses);
    copy_stat(rk::kStatMatches, record.matches);
    return record;
  }

  // Writes only what changed from the record the result was computed on: SUM stats take the difference, ELO the value.
  EOS_EResult IngestResult(const rk::Entry& e) {
    std::array<EOS_Stats_IngestData, 4> data{};
    uint32_t count = 0;
    const auto add = [&](const char* name, int32_t amount) {
      data[count++] = EOS_Stats_IngestData{EOS_STATS_INGESTDATA_API_LATEST, name, amount};
    };
    add(rk::kStatElo, e.target.elo);
    if (const int32_t d = e.target.wins - e.base.wins) add(rk::kStatWins, d);
    if (const int32_t d = e.target.losses - e.base.losses) add(rk::kStatLosses, d);
    if (const int32_t d = e.target.matches - e.base.matches) add(rk::kStatMatches, d);
    const EOS_Stats_IngestStatOptions ingest{EOS_STATS_INGESTSTAT_API_LATEST, local_, data.data(), count, local_};
    const auto state = std::make_shared<Async>();
    EOS_Stats_IngestStat(EOS_Platform_GetStatsInterface(platform_), &ingest, AsyncHandle(state),
                         OnAsync<EOS_Stats_IngestStatCompleteCallbackInfo>);
    return AwaitSoft(state, 15) ? state->result : EOS_TimedOut;
  }

  void LoadLedger() {
    std::ifstream in(ledger_path_, std::ios::binary);
    ledger_.Parse(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
  }

  // Written before every send, through a temporary file, so that a crash never leaves a half-written ledger.
  void SaveLedger() {
    const auto pending = fs::path(ledger_path_).concat(".tmp");
    {
      std::ofstream out(pending, std::ios::binary | std::ios::trunc);
      out << ledger_.Serialize();
    }
    std::error_code ignored;
    fs::rename(pending, ledger_path_, ignored);
  }

  // One step for each result still waiting to show in the stats. Epic has no transaction and no de-duplication, so a
  // send is only repeated when the counters still show the old values, once, and never on a guess.
  void SettleLedger() {
    for (rk::Entry* e : ledger_.Pending()) {
      if (e->state == rk::State::kStarted) continue;
      const auto seen = ReadRecord(local_);
      if (!seen) return;  // offline for now: the entry stays and is looked at again
      switch (rk::NextStep(*e, rk::Reconcile(*e, *seen), UnixNow())) {
        case rk::Next::kDone:
          e->state = rk::State::kApplied;
          log_ << "ranked applied match=" << e->id << " elo=" << seen->elo << " record=" << seen->wins << '/' << seen->losses
               << '/' << seen->matches << '\n' << std::flush;
          break;
        case rk::Next::kGiveUp:
          e->state = rk::State::kUnresolved;
          log_ << "ranked unresolved match=" << e->id << " attempts=" << e->attempts << '\n' << std::flush;
          break;
        case rk::Next::kWait: continue;
        case rk::Next::kSend: {
          ++e->attempts;
          e->state = rk::State::kSubmitted;
          SaveLedger();  // the attempt is on disk before it goes out
          const auto result = IngestResult(*e);
          log_ << "ranked submit match=" << e->id << " attempt=" << e->attempts << " code=" << int(result) << '\n' << std::flush;
          continue;
        }
      }
      SaveLedger();
    }
  }

  void TickLedger() {
    const auto now = std::chrono::steady_clock::now();
    if (!ranked_ || ranked_in_fight_ || now < ledger_next_) return;
    ledger_next_ = now + 3s;
    SettleLedger();
  }

  bool RankedRating() {
    SettleLedger();  // a result still on its way would make the record stale
    const auto record = ReadRecord(local_);
    if (!record) return Fail("read own ranked record");
    my_record_ = *record;
    ranked_elo_ = record->elo;
    return true;
  }

  bool RankedStartup() {
    const std::string scope = rk::MakeScope(Env("SSF2T_EOS_PRODUCT_ID"), Env("SSF2T_EOS_DEPLOYMENT_ID"), PuidText(local_));
    // One file per product, deployment and player; an explicit path is still checked against the same scope.
    ledger_path_ = Env("SSF2T_EOS_RANKED_LEDGER").empty()
        ? own_ / ("ranked-ledger-" + Env("SSF2T_EOS_PRODUCT_ID").substr(0, 8) + "-" + Env("SSF2T_EOS_DEPLOYMENT_ID").substr(0, 8) +
                  "-" + PuidText(local_).substr(0, 12) + ".txt")
        : fs::path(Env("SSF2T_EOS_RANKED_LEDGER"));
    LoadLedger();
    if (!ledger_.Belongs(scope)) {  // a file of another deployment or player: set aside, never merged
      std::error_code ignored;
      fs::rename(ledger_path_, fs::path(ledger_path_).concat(".other-scope"), ignored);
      log_ << "ranked ledger of another scope set aside\n" << std::flush;
      ledger_.Parse("");
    }
    ledger_.SetScope(scope);
    const auto record = ReadRecord(local_);
    if (!record) return Fail("read own ranked record");
    // A fight that began and never got a verdict (crash, killed process) is a fight left: it counts as a loss.
    for (rk::Entry* e : ledger_.Pending()) {
      if (e->state != rk::State::kStarted) continue;
      e->base = *record;
      e->target = rk::Apply(*record, rk::Record{e->opponent_elo, 0, 0, 0}, rk::Result::kLoss);
      e->state = rk::State::kAgreed;
      e->time = UnixNow();
      log_ << "ranked left_unfinished match=" << e->id << '\n' << std::flush;
    }
    SaveLedger();
    return RankedRating();
  }

  // The lobby is complete: both records are read now, outside the fight, and the match gets its id.
  bool RankedStart(const std::string& lobby) {
    (void)lobby;
    ranked_id_ = rk::MatchId(lobby_id_, PuidText(local_), PuidText(remote_), 0);
    ranked_in_fight_ = ranked_finished_ = ranked_done_ = ranked_mine_set_ = ranked_desync_ = false;
    ranked_mine_ = rk::Outcome::kNone;
    ranked_peer_declared_.reset();
    ranked_peer_outcome_.reset();
    ranked_peer_forfeit_ = ranked_peer_desync_ = false;
    ranked_peer_ok_ = true;
    ranked_seen_ggpo_ = menu_ggpo_sent_;
    peer_record_known_ = false;
    if (!RankedRating()) return false;
    if (const auto peer = ReadRecord(remote_)) {
      peer_record_ = *peer;
      peer_record_known_ = true;
    }
    log_ << "ranked match=" << ranked_id_ << " me=" << my_record_.elo << '/' << my_record_.wins << '/' << my_record_.losses
         << '/' << my_record_.matches << " peer=" << (peer_record_known_ ? std::to_string(peer_record_.elo) : "?") << '\n' << std::flush;
    return true;
  }

  void RankedSend(const std::string& text) {
    const EOS_P2P_SendPacketOptions send{EOS_P2P_SENDPACKET_API_LATEST, local_, remote_, &socket_id_, kRankedChannel,
                                        uint32_t(text.size()), text.data(), EOS_TRUE, EOS_PR_ReliableOrdered, EOS_TRUE};
    if (EOS_P2P_SendPacket(p2p_, &send) == EOS_NoConnection) peer_gone_ = true;
  }

  // The other side's facts, over the match connection: "H id elo wins losses matches" (the record it declares),
  // "R id code ok" (its result) and "F id" (it is leaving).
  void ServeRanked() {
    if (!remote_ || ranked_id_.empty()) return;
    const uint8_t wanted = kRankedChannel;
    const EOS_P2P_ReceivePacketOptions receive{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, 256, &wanted};
    std::array<char, 256> data{};
    for (;;) {
      EOS_ProductUserId from = nullptr;
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      uint8_t channel = 0;
      uint32_t bytes = 0;
      if (EOS_P2P_ReceivePacket(p2p_, &receive, &from, &socket, &channel, data.data(), &bytes) != EOS_Success) return;
      if (!Matches(from, &socket) || bytes < 3 || bytes >= data.size()) continue;
      std::istringstream in(std::string(data.data(), bytes));
      std::string kind, id;
      in >> kind >> id;
      if (id != ranked_id_) continue;  // another match, or a stale message
      if (kind == "H") {
        rk::Record r;
        if (in >> r.elo >> r.wins >> r.losses >> r.matches) ranked_peer_declared_ = r;
      } else if (kind == "R") {
        std::string code;
        int ok = 1;
        in >> code >> ok;
        if (code.size() == 1 && code[0] >= '1' && code[0] <= '4') {
          ranked_peer_outcome_ = code[0] == '4' ? rk::Outcome::kNone : rk::OutcomeOf(code[0]);
          ranked_peer_desync_ = code[0] == '4';
          ranked_peer_ok_ = ok != 0;
        }
      } else if (kind == "F") {
        ranked_peer_forfeit_ = true;
      }
    }
  }

  // The first datagrams of the fight tell this side that it began: the ledger gets its "started" line, the other side
  // gets the record this side declares. Nothing here waits on Epic.
  void RankedBegin() {
    ranked_in_fight_ = true;
    ranked_fight_at_ = std::chrono::steady_clock::now();
    rk::Entry started;
    started.id = ranked_id_;
    started.state = rk::State::kStarted;
    started.time = UnixNow();
    started.base = started.target = my_record_;
    started.opponent_elo = peer_record_.elo;
    ledger_.Put(started);
    SaveLedger();
    RankedSend("H " + ranked_id_ + ' ' + std::to_string(my_record_.elo) + ' ' + std::to_string(my_record_.wins) + ' ' +
               std::to_string(my_record_.losses) + ' ' + std::to_string(my_record_.matches));
    log_ << "ranked fight=begin match=" << ranked_id_ << '\n' << std::flush;
  }

  bool RankedBaselineOk() const {
    return peer_record_known_ && ranked_peer_declared_ && *ranked_peer_declared_ == peer_record_;
  }

  // The game's verdict of its own fight: '1'/'2'/'3' a result, '4' a desync, '0' no result (left, dropped, never ended).
  void RankedGameResult(char code) {
    if (!ranked_in_fight_ || ranked_finished_ || ranked_mine_set_) return;
    if (code == '0') {
      RankedSend("F " + ranked_id_);
      RankedFinalize();
      return;
    }
    ranked_mine_set_ = true;
    ranked_mine_at_ = std::chrono::steady_clock::now();
    ranked_desync_ = code == '4';
    ranked_mine_ = ranked_desync_ ? rk::Outcome::kNone : rk::OutcomeOf(code);
    RankedSend("R " + ranked_id_ + ' ' + std::string(1, code >= '1' && code <= '4' ? code : '4') + ' ' + (RankedBaselineOk() ? '1' : '0'));
  }

  void RankedLeave() {
    if (!ranked_in_fight_ || ranked_finished_) return;
    if (!ranked_mine_set_) RankedSend("F " + ranked_id_);
    RankedFinalize();
  }

  void RankedFinalize() {
    rk::FightFacts f;
    f.ranked_lobby = true;
    f.baseline_ok = RankedBaselineOk() && ranked_peer_ok_;
    f.i_am_player1 = lobby_owner_;
    f.mine = ranked_mine_;
    f.desync_local = ranked_desync_;
    f.peer = ranked_peer_outcome_;
    f.peer_desync = ranked_peer_desync_;
    f.peer_forfeit = ranked_peer_forfeit_;
    f.peer_gone = peer_gone_;
    f.seconds = int(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - ranked_fight_at_).count());
    const auto decision = rk::Decide(f);
    rk::Entry* entry = ledger_.Find(ranked_id_);
    if (entry) {
      if (decision.verdict == rk::Verdict::kVoid) {
        entry->state = rk::State::kVoid;
      } else {
        entry->base = my_record_;
        entry->target = rk::Apply(my_record_, peer_record_, decision.result);
        entry->opponent_elo = peer_record_.elo;
        entry->state = rk::State::kAgreed;
        entry->time = UnixNow();
        entry->attempts = 0;
      }
      SaveLedger();
    }
    log_ << "ranked verdict match=" << ranked_id_ << " verdict=" << int(decision.verdict) << " result=" << int(decision.result)
         << " reason=" << decision.reason << '\n' << std::flush;
    ranked_finished_ = true;
    ranked_done_ = true;
    ranked_in_fight_ = false;
    SettleLedger();
  }

  bool TickRanked(ssf2t::online::EosMenuMailbox& mailbox) {
    std::string report;
    while (mailbox.Take("ranked-fight", report, ranked_received_)) {
      if (!menu_ranked_ || ranked_id_.empty() || lobby_id_.empty() || report.size() != 18 || report[16] != ' ' ||
          report.substr(0, 16) != GuestSessionId(lobby_id_)) continue;
      if (!ranked_in_fight_ && !ranked_done_) RankedBegin();  // a result that arrives before the first datagram was seen
      if (Env("SSF2T_EOS_RANKED_DISPUTE") == "1" && !lobby_owner_ && report.back() >= '1' && report.back() <= '2')
        report.back() = report.back() == '1' ? '2' : '1';  // test hook: this side reports the opposite winner
      RankedGameResult(report.back());
    }
    ServeRanked();
    if (menu_ranked_ && remote_ && !ranked_id_.empty() && !ranked_in_fight_ && !ranked_done_ && menu_ggpo_sent_ != ranked_seen_ggpo_)
      RankedBegin();
    if (ranked_in_fight_ && ranked_mine_set_ && !ranked_finished_ &&
        (ranked_peer_outcome_ || ranked_peer_forfeit_ || peer_gone_ ||
         std::chrono::steady_clock::now() - ranked_mine_at_ > 12s))
      RankedFinalize();
    TickLedger();
    return true;
  }

  bool QueryRankedLeaderboard() {
    const auto state = std::make_shared<Async>();
    const EOS_Leaderboards_QueryLeaderboardRanksOptions query{EOS_LEADERBOARDS_QUERYLEADERBOARDRANKS_API_LATEST, rk::kBoard, local_};
    EOS_Leaderboards_QueryLeaderboardRanks(EOS_Platform_GetLeaderboardsInterface(platform_), &query, AsyncHandle(state),
                                           OnAsync<EOS_Leaderboards_OnQueryLeaderboardRanksCompleteCallbackInfo>);
    if (!AwaitSoft(state, 15) || state->result != EOS_Success) {
      log_ << "ranked leaderboard=error code=" << int(state->result) << '\n' << std::flush;
      return false;
    }
    return true;
  }

  // The game's Leaderboard screen asks for "top <first rank> <rows>", "around <rows>" (the rows around this player) or
  // "self". The answer is "<request number>:total|rank elo wins losses me name|..." (me is 1 for this player's own row),
  // or "<request number>:error". Epic's leaderboard orders the rows; each row's wins and losses are stats of their own.
  bool MenuLeaderboard(ssf2t::online::EosMenuMailbox& mailbox, const std::string& request) {
    const std::string ask = std::to_string(menu_board_asked_ - 1);  // Take has already counted this request
    const auto answer = [&](const std::string& body) { return mailbox.Send("leaderboard-data", ask + ":" + body, menu_board_sent_); };
    std::istringstream words(request);
    std::string kind;
    uint32_t first = 1, rows = 0;
    words >> kind;
    if (kind == "top") words >> first >> rows;
    else if (kind == "around") words >> rows;
    else if (kind == "self") rows = 1;
    if (words.fail() || rows == 0 || rows > 100 || first == 0) return answer("error");
    if (!QueryRankedLeaderboard()) return answer("error");
    const auto lb = EOS_Platform_GetLeaderboardsInterface(platform_);
    const EOS_Leaderboards_GetLeaderboardRecordCountOptions options{EOS_LEADERBOARDS_GETLEADERBOARDRECORDCOUNT_API_LATEST};
    const uint32_t count = EOS_Leaderboards_GetLeaderboardRecordCount(lb, &options);
    const std::string mine = PuidText(local_);
    const auto owner = [&](uint32_t index) -> std::string {
      const EOS_Leaderboards_CopyLeaderboardRecordByIndexOptions copy{EOS_LEADERBOARDS_COPYLEADERBOARDRECORDBYINDEX_API_LATEST, index};
      EOS_Leaderboards_LeaderboardRecord* record = nullptr;
      if (EOS_Leaderboards_CopyLeaderboardRecordByIndex(lb, &copy, &record) != EOS_Success || !record) return {};
      std::string user = PuidText(record->UserId);
      EOS_Leaderboards_LeaderboardRecord_Release(record);
      return user;
    };
    uint32_t begin = first - 1;
    if (kind != "top") {  // this player's place on the ladder
      uint32_t at = count;
      for (uint32_t index = 0; index < count && at == count; ++index) {
        if (owner(index) == mine) at = index;
      }
      if (at == count) return answer(std::to_string(count));  // not ranked yet: no rows
      begin = kind == "self" ? at : (at > rows / 2 ? at - rows / 2 : 0);
      if (begin + rows > count) begin = count > rows ? count - rows : 0;
    }
    std::string response = std::to_string(count);
    for (auto index = begin; index < count && index - begin < rows; ++index) {
      const EOS_Leaderboards_CopyLeaderboardRecordByIndexOptions copy{EOS_LEADERBOARDS_COPYLEADERBOARDRECORDBYINDEX_API_LATEST, index};
      EOS_Leaderboards_LeaderboardRecord* record = nullptr;
      if (EOS_Leaderboards_CopyLeaderboardRecordByIndex(lb, &copy, &record) != EOS_Success || !record) return answer("error");
      std::string name = record->UserDisplayName && *record->UserDisplayName ? record->UserDisplayName : "EOS Player";
      name.resize(std::min<size_t>(name.size(), 15));
      for (auto& c : name) if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126 || c == '|') c = '?';
      const auto rank = record->Rank;
      const auto score = record->Score;
      const auto user = record->UserId;
      const bool me = PuidText(user) == mine;
      EOS_Leaderboards_LeaderboardRecord_Release(record);
      const auto counters = ReadRecord(user).value_or(rk::Record{});
      response += '|' + std::to_string(rank) + ' ' + std::to_string(score) + ' ' + std::to_string(counters.wins) + ' ' +
                  std::to_string(counters.losses) + ' ' + (me ? '1' : '0') + ' ' + name;
    }
    log_ << "ranked menu leaderboard request='" << request << "' count=" << count << '\n' << std::flush;
    return answer(response);
  }

  // Distance in rating from this player, in steps of 150 (unknown ratings last). The game lists a lower tier before any
  // higher one whatever the ping (the tier travels in the advertisement), and by ping inside a tier.
  int64_t RatingTier(int64_t elo) const { return elo < 0 ? 1000 : std::abs(elo - ranked_elo_) / 150; }

  static int64_t LobbyElo(EOS_HLobbyDetails details, const char* key = "elo") {
    const EOS_LobbyDetails_CopyAttributeByKeyOptions options{EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, key};
    EOS_Lobby_Attribute* attribute = nullptr;
    int64_t elo = -1;
    if (EOS_LobbyDetails_CopyAttributeByKey(details, &options, &attribute) == EOS_Success && attribute) {
      if (attribute->Data && attribute->Data->ValueType == EOS_AT_INT64) elo = attribute->Data->Value.AsInt64;
      EOS_Lobby_Attribute_Release(attribute);
    }
    return elo;
  }

  using Seats = ssf2t::online::PlayerMatchSlots;
  static Seats ReadSeats(EOS_HLobbyDetails details) {
    const int64_t bits = LobbyElo(details, "tu023_slots");
    if (bits == -1) return {};
    if (bits < 0 || bits > 0xffff) return {0, 0};
    return {uint32_t(bits >> 8), uint32_t(bits & 255)};
  }
  bool NativeCasual() const {
    return open_ && casual_ && !menu_ranked_ && !menu_tournament_ && !tournament_pair_ &&
           !casual_duel_ && menu_guest_ == "tu023";
  }

  bool MenuEvent(ssf2t::online::EosMenuMailbox& mailbox, const std::string& event) {
    return mailbox.Send("event", event, menu_sent_) || Fail("write EOS menu event");
  }

  CasualFilters MenuCasualFilters() const {
    return {menu_guest_ == "tu023" ? "0.0.2.3" : "0.0.1.3", kCasualFilters[1], kCasualFilters[2]};
  }

  // The game derives a player's id from this code, so in an open lobby each PC needs its own.
  std::string PlayerCode(EOS_ProductUserId user, const char* fixed) const {
    return open_ ? "EOS-" + PuidText(user).substr(0, 12) : fixed;
  }

  std::string MenuAd(const std::string& session, EOS_HLobbyDetails details, int ping = -1) const {
    const EOS_LobbyDetails_CopyAttributeByKeyOptions options{EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, "menu_qos"};
    EOS_Lobby_Attribute* attribute = nullptr;
    std::string qos;
    if (EOS_LobbyDetails_CopyAttributeByKey(details, &options, &attribute) == EOS_Success && attribute) {
      if (attribute->Data && attribute->Data->ValueType == EOS_AT_STRING && attribute->Data->Value.AsUtf8)
        qos = attribute->Data->Value.AsUtf8;
      EOS_Lobby_Attribute_Release(attribute);
    }
    if (qos.find_first_not_of("0123456789abcdef") != std::string::npos) qos.clear();
    auto seats = NativeCasual() ? ReadSeats(details) : Seats{};
    if (!seats.Valid()) seats = {};
    uint32_t occupied = 1;
    std::string player = "EOS-P1", name = "EOS P1";
    if (open_) {
      const EOS_LobbyDetails_CopyInfoOptions copy_info{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
      EOS_LobbyDetails_Info* info = nullptr;
      if (EOS_LobbyDetails_CopyInfo(details, &copy_info, &info) == EOS_Success && info) {
        if (info->MaxMembers > info->AvailableSlots && info->MaxMembers <= seats.total)
          occupied = info->MaxMembers - info->AvailableSlots;
        player = name = PlayerCode(info->LobbyOwnerUserId, "EOS-P1");
        EOS_LobbyDetails_Info_Release(info);
      }
      const EOS_LobbyDetails_CopyAttributeByKeyOptions name_key{EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, "name"};
      EOS_Lobby_Attribute* named = nullptr;
      if (EOS_LobbyDetails_CopyAttributeByKey(details, &name_key, &named) == EOS_Success && named) {
        if (named->Data && named->Data->ValueType == EOS_AT_STRING && named->Data->Value.AsUtf8 && *named->Data->Value.AsUtf8)
          name = ssf2t::online::GameName(named->Data->Value.AsUtf8);
        EOS_Lobby_Attribute_Release(named);
      }
    }
    return "{\"session\":\"" + session + "\",\"player\":\"" + player + "\",\"name\":" + ssf2t::online::social_wire::Quote(name) + ","
           "\"guest\":\"" + menu_guest_ + "\",\"build\":3,\"slots\":" + std::to_string(seats.total) +
           ",\"rules\":{\"private_slots\":" + std::to_string(seats.reserved) +
           ",\"occupied\":" + std::to_string(occupied) + "},\"platform\":\"Windows\",\"version\":\"" +
           MenuCasualFilters()[0] + "\",\"qos\":\"" + qos + "\"" +
           (ping >= 0 ? ",\"ping\":" + std::to_string(ping) : std::string()) +
           (menu_ranked_ && LobbyElo(details) >= 0 ? ",\"elo\":" + std::to_string(LobbyElo(details)) : std::string()) +
           (menu_ranked_ ? ",\"tier\":" + std::to_string(RatingTier(LobbyElo(details))) : std::string()) + "}";
  }

  std::string MenuSession(EOS_HLobbyDetails details) {
    const EOS_LobbyDetails_CopyInfoOptions copy{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    const auto result = EOS_LobbyDetails_CopyInfo(details, &copy, &info);
    if (result != EOS_Success || !info) {
      Fail("read EOS lobby for menu", result);
      return {};
    }
    const auto session = info->LobbyId ? GuestSessionId(info->LobbyId) : std::string{};
    EOS_LobbyDetails_Info_Release(info);
    return session;
  }

  bool MenuInvite(ssf2t::online::EosMenuMailbox& mailbox) {
    const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                invite_id_.c_str()};
    EOS_HLobbyDetails details = nullptr;
    const auto result = EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &copy, &details);
    if (result != EOS_Success || !details) return Fail("read EOS menu invite", result);
    menu_invite_session_ = MenuSession(details);
    auto ad = MenuAd(menu_invite_session_, details);
    EOS_LobbyDetails_Release(details);
    if (menu_invite_session_.empty()) return false;
    menu_invite_shown_ = true;
    ad.pop_back();
    return MenuEvent(mailbox, "{\"ev\":\"invite\",\"invite\":" + ad + ",\"id\":\"" + menu_invite_session_ + "\"}}");
  }

  std::optional<tournament::Pair> TournamentInvitation(EOS_HLobbyDetails details) const {
    const auto pair = tournament_.Opponent();
    if (!pair || pair->first || !pair->both_ready) return {};
    const auto info = tournament::GetLobbyInfo(details);
    if (info.owner != pair->peer || info.seats != 2 || info.permissions != EOS_LPL_INVITEONLY ||
        info.bucket != tournament_.FightBucket() || tournament::Attribute(details, "tour_pair") != pair->token)
      return {};
    return pair;
  }

  static void EOS_CALL OnTournamentInvite(const EOS_Lobby_LobbyInviteReceivedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->LocalUserId != self.local_ || !info->InviteId) return;
    const auto enqueue = [&](auto& invites) {
      if (invites.size() >= 16) invites.pop_front();
      invites.emplace_back(info->InviteId, std::chrono::steady_clock::now() + 15s);
    };
    if (!self.tournament_.id().empty()) enqueue(self.tournament_invites_);
    if (!self.casual_room_.Id().empty()) enqueue(self.casual_duel_invites_);
  }

  using CasualDuel = ssf2t::online::EosCasualLobby::Duel;

  std::optional<CasualDuel> CasualDuelInvitation(EOS_HLobbyDetails details) const {
    const auto duel = casual_room_.AssignedDuel();
    if (!duel || duel->first) return {};
    const auto info = tournament::GetLobbyInfo(details);
    if (info.owner != duel->peer || info.seats != 2 || info.permissions != EOS_LPL_INVITEONLY ||
        !casual_room_.OwnsDuel(info) || tournament::Attribute(details, "casual_duel") != duel->Token()) return {};
    return duel;
  }

  void SetCasualDuel(const CasualDuel& duel) {
    casual_duel_ = duel;
    casual_duel_reported_ = false;
    casual_duel_deadline_ = std::chrono::steady_clock::now() + 30s;
  }

  void InterruptCasualDuel() {
    if (casual_duel_ && !casual_duel_reported_) {
      casual_room_.ReportLocal(*casual_duel_, 0);
      casual_duel_reported_ = true;
    }
  }

  bool PumpCasualDuel(ssf2t::online::EosMenuMailbox& mailbox, const ssf2t::online::EosMenuMailbox& social,
                      std::chrono::steady_clock::time_point now) {
    std::string result;
    for (int n = 0; n < 8 && mailbox.Take("casual-duel-result", result, casual_duel_results_); ++n) {
      if (!casual_duel_ || casual_duel_reported_ || lobby_id_.empty() || result.size() != 18 || result[16] != ' ' ||
          result.substr(0, 16) != GuestSessionId(lobby_id_) || result.back() < '0' || result.back() > '4') continue;
      const unsigned winner = result.back() == '4' ? 0 : unsigned(result.back() - '0');
      casual_duel_reported_ = casual_room_.ReportLocal(*casual_duel_, winner);
    }
    if (now < next_casual_duel_invite_) return true;
    next_casual_duel_invite_ = now + 250ms;
    if (casual_duel_ && !lobby_id_.empty()) {
      const auto active = casual_room_.AssignedDuel();
      if (peer_gone_ || (!remote_ && now >= casual_duel_deadline_) || !active || *active != *casual_duel_) {
        InterruptCasualDuel();
        const auto match = GuestSessionId(lobby_id_);
        if (!ClosePeer() || !CloseLobby()) return false;
        if (!MenuEvent(mailbox, "{\"ev\":\"match.ended\",\"match\":" + ssf2t::online::social_wire::Quote(match) +
                                    ",\"reason\":\"disconnect\"}")) return false;
      }
    }
    while (!casual_duel_invites_.empty() && now >= casual_duel_invites_.front().second) casual_duel_invites_.pop_front();
    const auto duel = casual_room_.AssignedDuel();
    if (!lobby_id_.empty() || !duel || duel->first || menu_tournament_ || menu_ranked_) return true;
    for (auto it = casual_duel_invites_.begin(); it != casual_duel_invites_.end(); ++it) {
      const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                  it->first.c_str()};
      EOS_HLobbyDetails raw = nullptr;
      if (EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &copy, &raw) != EOS_Success || !raw) continue;
      tournament::Details details(raw);
      if (!CasualDuelInvitation(raw)) continue;
      if (social_) social_->ForgetLobbyInvite(it->first);
      const auto ad = RegisterRoom(details.release());
      if (!ad.empty()) social.Send("event", "{\"ev\":\"overlay.join\",\"ad\":" + ad + '}', social_sent_);
      casual_duel_invites_.erase(it);
      break;
    }
    return true;
  }

  bool OpenTournamentFight(const tournament::Pair& pair) {
    tournament_pair_ = pair;
    tournament_game_number_ = 0;
    tournament_report_pending_ = false;
    menu_ranked_ = false;
    tournament_route_deadline_ = std::chrono::steady_clock::now() + 30s;
    const auto bucket = tournament_.FightBucket();
    const auto filters = MenuCasualFilters();
    return CreateLobby(EOS_LPL_INVITEONLY, bucket.c_str()) &&
           SetLobbyAttributes({{"tour_pair", pair.token.c_str()}, {kCasualKeys[0], filters[0]}, {kCasualKeys[1], filters[1]},
                               {kCasualKeys[2], filters[2]}});
  }

  void TournamentInterrupted() {
    if (tournament_pair_ && !tournament_report_pending_) {
      tournament_.ReportOutcome(*tournament_pair_, tournament_game_number_, tournament::Verdict::kInterrupted);
      tournament_report_pending_ = true;
    }
  }

  void PumpTournament(ssf2t::online::EosMenuMailbox& mailbox, const ssf2t::online::EosMenuMailbox& social) {
    if (!tournament_.enabled()) return;
    std::string result;
    for (int n = 0; n < 8 && mailbox.Take("tournament-fight", result, tournament_results_); ++n) {
      if (!tournament_pair_ || lobby_id_.empty() || result.size() != 18 || result[16] != ' ' ||
          result.substr(0, 16) != GuestSessionId(lobby_id_)) continue;
      const char winner = result.back();
      if (winner == '0' || winner == '4') {
        TournamentInterrupted();
      } else if (winner >= '1' && winner <= '3') {
        const auto verdict = winner == '3' ? tournament::Verdict::kDraw :
                            winner == '1' ? tournament::Verdict::kFirst : tournament::Verdict::kSecond;
        tournament_.ReportOutcome(*tournament_pair_, tournament_game_number_++, verdict);
        tournament_report_pending_ = true;
      }
    }
    if (tournament_pair_ && tournament_report_pending_) {
      const auto current = tournament_.Opponent();
      if (current && current->series == tournament_pair_->series && current->attempt == tournament_pair_->attempt &&
          current->game >= tournament_pair_->game + tournament_game_number_) tournament_report_pending_ = false;
    }
    if (peer_gone_ || (tournament_pair_ && !remote_ && std::chrono::steady_clock::now() >= tournament_route_deadline_))
      TournamentInterrupted();
    const auto now = std::chrono::steady_clock::now();
    tournament_.Pump(mailbox, !lobby_id_.empty(), tournament_pair_ && tournament_.SeriesClosed(*tournament_pair_), PublishedName(), now);
#if defined(SSF2T_EOS_GAME_BRIDGE)
    if (const auto outcome = tournament_.TakeOverlayCompletion()) AcknowledgeOverlay(outcome->first, outcome->second);
#endif
    if (now < next_tournament_invite_) return;
    next_tournament_invite_ = now + 250ms;
    while (!tournament_invites_.empty() && now >= tournament_invites_.front().second) tournament_invites_.pop_front();
    const auto pair = tournament_.Opponent();
    if (!lobby_id_.empty() || !pair || pair->first || !pair->both_ready || tournament_invites_.empty()) return;
    for (auto it = tournament_invites_.begin(); it != tournament_invites_.end();) {
      const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                  it->first.c_str()};
      EOS_HLobbyDetails raw = nullptr;
      if (EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &copy, &raw) != EOS_Success || !raw) {
        ++it;
        continue;
      }
      tournament::Details details(raw);
      if (TournamentInvitation(raw)) {
        if (social_) social_->ForgetLobbyInvite(it->first);
        const auto ad = RegisterRoom(details.release());
        if (!ad.empty()) social.Send("event", "{\"ev\":\"overlay.join\",\"ad\":" + ad + '}', social_sent_);
        tournament_invites_.erase(it);
        return;
      }
      ++it;
    }
  }

  bool MenuRequest(ssf2t::online::EosMenuMailbox& mailbox, const std::string& text) {
    const auto request = json::Parse(text);
    const auto* sequence = request ? request->Find("seq") : nullptr;
    if (!sequence || !sequence->AsInt64()) return Fail("invalid EOS menu request");
    const auto operation = RequestString(*request, "op");
    const auto reply = [&](const std::string& fields = {}, const char* code = "ok") {
      return MenuEvent(mailbox, "{\"re\":" + std::to_string(*sequence->AsInt64()) + ",\"code\":\"" + code + "\"" + fields + "}");
    };
    if (operation == "hello" || operation == "secret.update") ReadSecretRequest(*request);
    if (operation == "hello")  // the opponent's secret characters travel on the EOS lobby: this service negotiates them
      return reply(",\"friend_code\":\"" + PlayerCode(local_, lobby_owner_ ? "EOS-P1" : "EOS-P2") + "\"" +
                   (PublishedName().empty() ? std::string() : ",\"name\":" + ssf2t::online::social_wire::Quote(PublishedName())) +
                   ",\"capabilities\":{\"secret_characters\":true,\"social\":" + (social_ ? "true" : "false") +
                   ",\"tournament\":" + (tournament_.enabled() ? "true" : "false") + "}");
    if (operation == "friends.list") {
      // One known sandbox opponent for the existing invitation picker. No EOS Friends interface is used.
      if (!lobby_owner_ || casual_) return reply(",\"friends\":[]");
      return reply(",\"friends\":[{\"player\":\"EOS-P2\",\"name\":\"EOS P2\",\"online\":true,\"guest\":\"" +
                   menu_guest_ + "\"}]");
    }
    if (open_ && lobby_id_.empty() && (operation == "pm.host" || operation == "pm.search" || operation == "pm.join"))
      lobby_owner_ = operation == "pm.host";
    if (operation == "pm.host") {
      if (!lobby_owner_) return reply({}, "not_host");
      if (lobby_id_.empty()) {
        if (!casual_room_.Id().empty()) {
          const auto duel = casual_room_.AssignedDuel();
          if (menu_tournament_ || menu_ranked_ || !duel || !duel->first) return reply({}, "not_ready");
          SetCasualDuel(*duel);
          const auto token = duel->Token();
          const auto filters = MenuCasualFilters();
          if (!CreateLobby(EOS_LPL_INVITEONLY, casual_room_.FightBucket().c_str()) ||
              !SetLobbyAttributes({{"casual_duel", token.c_str()}, {kCasualKeys[0], filters[0]},
                                   {kCasualKeys[1], filters[1]}, {kCasualKeys[2], filters[2]}})) {
            failed_ = false;
            InterruptCasualDuel();
            if (!lobby_id_.empty() && (!ClosePeer() || !CloseLobby())) return false;
            casual_duel_.reset();
            return reply({}, "no_player_match");
          }
        } else if (menu_tournament_) {
          const auto pair = tournament_.Opponent();
          if (!pair || !pair->first || !pair->both_ready) return reply({}, "tournament_not_ready");
          if (!OpenTournamentFight(*pair)) {
            failed_ = false;
            TournamentInterrupted();
            if (!lobby_id_.empty() && (!ClosePeer() || !CloseLobby())) return false;
            tournament_pair_.reset();
            return reply({}, "tournament_connection_failed");
          }
        } else {
          if (menu_ranked_ && !RankedRating()) return false;
          Seats seats;
          if (NativeCasual()) {
            const auto* total = request->Find("slots");
            const auto* reserved = request->Find("private_slots");
            const auto size = total ? total->AsInt64().value_or(0) : 2;
            const auto hidden = reserved ? reserved->AsInt64().value_or(-1) : 0;
            if (size < 2 || size > Seats::kMaximum || hidden < 0 || hidden >= size)
              return reply({}, "invalid_slots");
            seats = {uint32_t(size), uint32_t(hidden)};
          }
          const bool hosted = casual_ ? AdvertiseCasual(EOS_LPL_PUBLICADVERTISED, menu_ranked_ ? kRankedFilters : MenuCasualFilters(), seats)
                                      : CreateLobby(EOS_LPL_INVITEONLY, casual_bucket_.c_str());
          if (!hosted) return false;
        }
        const std::string name = PublishedName();
        if (!name.empty() && (!SetLobbyAttributes({{"name", name.c_str()}}) || !PublishMemberName(name))) return false;
        menu_host_qos_.clear();
        log_ << "menu_lobby=created\n" << std::flush;
      }
      const auto qos = RequestString(*request, "qos");
      if (qos != menu_host_qos_ && !qos.empty() && qos.size() <= 1000 && qos.size() % 2 == 0 &&
          qos.find_first_not_of("0123456789abcdef") == std::string::npos) {
        // TU023 probes the invite for slot information before it creates its local session.
        // The invitation must carry the published QoS bytes, including for an invite-only lobby.
        const bool first_assigned_qos = (tournament_pair_ || casual_duel_) && menu_host_qos_.empty();
        if (!SetLobbyAttributes({{"menu_qos", qos.c_str()}})) return false;
        menu_host_qos_ = qos;
        if (first_assigned_qos) {
          const auto opponent = casual_duel_ ? casual_duel_->peer : tournament_pair_->peer;
          const EOS_Lobby_SendInviteOptions invite{EOS_LOBBY_SENDINVITE_API_LATEST, lobby_id_.c_str(), local_,
                                                   opponent};
          lobby_result_ = EOS_RequestInProgress;
          EOS_Lobby_SendInvite(lobby_, &invite, this, OnLobbyResult<EOS_Lobby_SendInviteCallbackInfo>);
          if (!WaitLobby("invite assigned opponent")) {
            failed_ = false;
            const bool casual = casual_duel_.has_value();
            if (casual) InterruptCasualDuel();
            else TournamentInterrupted();
            if (!ClosePeer() || !CloseLobby()) return false;
            return reply({}, casual ? "no_player_match" : "tournament_connection_failed");
          }
          log_ << (casual_duel_ ? "casual_duel_invite=sent\n" : "tournament_fight_invite=sent\n") << std::flush;
        }
      }
      return reply(",\"session\":\"" + GuestSessionId(lobby_id_) + "\"");
    }
    if (operation == "invite.send") {
      if (!lobby_owner_ || casual_ || casual_duel_ || lobby_id_.empty() || RequestString(*request, "player") != "EOS-P2")
        return reply({}, "no_player_match");
      const EOS_Lobby_SendInviteOptions invite{EOS_LOBBY_SENDINVITE_API_LATEST, lobby_id_.c_str(), local_, invite_peer_};
      lobby_result_ = EOS_RequestInProgress;
      EOS_Lobby_SendInvite(lobby_, &invite, this, OnLobbyResult<EOS_Lobby_SendInviteCallbackInfo>);
      if (!WaitLobby("send EOS invite from menu")) return false;
      log_ << "menu_invite=sent\n" << std::flush;
      return reply(",\"invite\":\"" + GuestSessionId(lobby_id_) + "\"");
    }
    if (operation == "pm.search") {
      if (menu_tournament_ || !casual_room_.Id().empty()) return reply(",\"sessions\":[]");
      if (lobby_owner_ || !casual_ || !lobby_id_.empty()) return reply(",\"sessions\":[]");
      if (menu_ranked_ && !RankedRating()) return false;
      const auto probe_deadline = std::chrono::steady_clock::now() + 4s;
      if (!SearchRooms(menu_ranked_ ? kRankedFilters : MenuCasualFilters())) return false;
      if (rooms_.empty()) return reply(",\"sessions\":[]");
      ProbeRooms(probe_deadline);
      if (menu_ranked_) {  // similar rating first, then the better connection
        const auto key = [&](const Room& r) {
          return std::pair<int64_t, int>{RatingTier(LobbyElo(r.details)), r.ping < 0 ? 100000 : r.ping};
        };
        std::stable_sort(rooms_.begin(), rooms_.end(), [&](const Room& a, const Room& b) { return key(a) < key(b); });
      }
      std::string sessions;
      for (const auto& room : rooms_) {
        if (!sessions.empty()) sessions += ',';
        sessions += MenuAd(room.session, room.details, room.ping);
      }
      log_ << "menu_search=found\n" << std::flush;
      return reply(",\"sessions\":[" + sessions + "]");
    }
    if (operation == "pm.join") {
      const auto session = RequestString(*request, "session");
      if (lobby_owner_ || !lobby_id_.empty() || session.empty()) return reply({}, "no_player_match");
      if (offered_room_.details && session == offered_room_.session) {
        if (std::chrono::steady_clock::now() >= offered_until_) return reply({}, "no_player_match");
        ReleaseRooms();
        rooms_.push_back(std::exchange(offered_room_, {}));
      }
      if (!casual_ && session == menu_invite_session_) {
        if (!JoinInvite()) return false;
        menu_invite_shown_ = false;
        menu_invite_session_.clear();
      } else if (const auto room = std::find_if(rooms_.begin(), rooms_.end(),
                                                [&](const Room& r) { return r.session == session; });
                 (casual_ || !casual_room_.Id().empty()) && room != rooms_.end()) {
        auto details = std::exchange(room->details, nullptr);
        ReleaseRooms();
        if (!details) return reply({}, "no_player_match");
        const auto info = tournament::GetLobbyInfo(details);
        if (casual_room_.OwnsDuel(info)) {
          const auto duel = CasualDuelInvitation(details);
          if (!duel || menu_tournament_ || menu_ranked_) {
            EOS_LobbyDetails_Release(details);
            return reply({}, "no_player_match");
          }
          SetCasualDuel(*duel);
          if (!JoinLobby(details, "join assigned Casual fight", true)) {
            failed_ = false;
            InterruptCasualDuel();
            casual_duel_.reset();
            return reply({}, "no_player_match");
          }
        } else if (!casual_room_.Id().empty()) {
          EOS_LobbyDetails_Release(details);
          return reply({}, "no_player_match");
        } else if (tournament_.enabled() && info.bucket == tournament_.FightBucket()) {
          const auto pair = TournamentInvitation(details);
          if (!pair) {
            EOS_LobbyDetails_Release(details);
            return reply({}, "tournament_not_ready");
          }
          tournament_pair_ = pair;
          tournament_game_number_ = 0;
          tournament_report_pending_ = false;
          tournament_route_deadline_ = std::chrono::steady_clock::now() + 30s;
          menu_ranked_ = false;
          menu_tournament_ = true;
          if (!JoinLobby(details, "join Tournament fight", true)) {
            TournamentInterrupted();
            tournament_pair_.reset();
#if defined(SSF2T_EOS_GAME_BRIDGE)
            if (session == overlay_session_) FinishTournamentOverlayJoin();
#endif
            return reply({}, "tournament_connection_failed");
          }
#if defined(SSF2T_EOS_GAME_BRIDGE)
          if (session == overlay_session_) FinishTournamentOverlayJoin();
#endif
        } else {
#if defined(SSF2T_EOS_GAME_BRIDGE)
        if (session == overlay_session_) {
          menu_ranked_ = false;
          if (!JoinLobby(details, "join EOS lobby from overlay", true)) {
            FinishOverlayJoin(lobby_result_);
            return reply({}, "no_player_match");
          }
          FinishOverlayJoin(EOS_Success);
        } else
#endif
          if (!JoinLobby(details, "join EOS casual lobby from menu", true))
            return reply({}, "no_player_match");
        }
      } else {
        return reply({}, "no_player_match");
      }
      const std::string name = PublishedName();
      if (!name.empty() && !PublishMemberName(name)) return false;
      log_ << "menu_lobby=joined\n" << std::flush;
      menu_join_sequence_ = *sequence->AsInt64();
      if (casual_room_.Native()) {
        const EOS_Lobby_CopyLobbyDetailsHandleOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST,
                                                          lobby_id_.c_str(), local_};
        EOS_HLobbyDetails joined = nullptr;
        if (EOS_Lobby_CopyLobbyDetailsHandle(lobby_, &copy, &joined) == EOS_Success && joined) {
          const EOS_LobbyDetails_GetMemberCountOptions count{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
          const auto size = EOS_LobbyDetails_GetMemberCount(joined, &count);
          EOS_LobbyDetails_Release(joined);
          if (size > 2) {
            log_ << "native_player_match waiting seat members=" << size << '\n' << std::flush;
            return reply({}, "room_member");
          }
        }
      }
      return true;
    }
    if (operation == "pm.cancel" || operation == "match.leave") {
      if (menu_ranked_ && ranked_in_fight_ && !ranked_finished_ && ranked_leave_deadline_ == decltype(ranked_leave_deadline_){}) {
        // The game may leave before its fight-end hook reports, and the other result may still be on its way.
        ranked_leave_ = text;
        ranked_leave_deadline_ = std::chrono::steady_clock::now() + 12s;
        return true;
      }
      if (!ranked_leave_.empty()) return reply();
      InterruptCasualDuel();
      if (tournament_pair_ && !tournament_.SeriesClosed(*tournament_pair_)) TournamentInterrupted();
      RankedLeave();
      ranked_leave_deadline_ = {};
      const auto* keep = request->Find("keep_casual_room");
      if (operation == "match.leave" && keep && keep->IsBool() && keep->AsBool() && casual_ && lobby_owner_ &&
          !menu_ranked_ && !menu_tournament_ && !casual_duel_ && !lobby_id_.empty()) {
        if (RetainCasualLobby()) return reply();
        if (failed_) return false;
      }
      if (!lobby_id_.empty() && (!ClosePeer() || !CloseLobby())) return false;
      return reply();
    }
    return reply();
  }

  // ---- secret characters: each player's member attribute on the EOS lobby, "<supports>/<enabled>" as bit sets ----

  static int SecretBitsOf(const json::Value* set) {
    int bits = 0;
    int bit = 1;
    for (const char* key : {"akuma", "evil_ryu", "violent_ken"}) {
      const auto* value = set ? set->Find(key) : nullptr;
      if (value && value->IsBool() && value->AsBool()) bits |= bit;
      bit <<= 1;
    }
    return bits;
  }

  static std::string SecretSetJson(int bits) {
    return std::string("{\"akuma\":") + ((bits & 1) ? "true" : "false") + ",\"evil_ryu\":" + ((bits & 2) ? "true" : "false") +
           ",\"violent_ken\":" + ((bits & 4) ? "true" : "false") + "}";
  }

  void ReadSecretRequest(const json::Value& request) {
    const auto* secret = request.Find("secret");
    if (!secret || !secret->IsObject()) return;
    secret_supports_ = SecretBitsOf(secret->Find("supports")) & 7;
    secret_enabled_ = SecretBitsOf(secret->Find("enabled")) & secret_supports_;
    secret_known_ = true;
  }

  bool PublishMemberAttribute(const char* key, const std::string& value, const char* operation) {
    const EOS_Lobby_UpdateLobbyModificationOptions update_options{EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST, local_,
                                                                 lobby_id_.c_str()};
    EOS_HLobbyModification modification = nullptr;
    if (EOS_Lobby_UpdateLobbyModification(lobby_, &update_options, &modification) != EOS_Success || !modification) return false;
    const auto attribute = StringAttribute(key, value.c_str());
    const EOS_LobbyModification_AddMemberAttributeOptions add{EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST, &attribute,
                                                              EOS_LAT_PUBLIC};
    bool ok = EOS_LobbyModification_AddMemberAttribute(modification, &add) == EOS_Success;
    if (ok && NativeCasual() && std::string_view(key) == "name") {
      const auto route = Env("SSF2T_EOS_ROUTE");
      const auto policy = StringAttribute("menu_route", route.empty() ? "auto" : route.c_str());
      const EOS_LobbyModification_AddMemberAttributeOptions setting{
          EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST, &policy, EOS_LAT_PUBLIC};
      ok = EOS_LobbyModification_AddMemberAttribute(modification, &setting) == EOS_Success;
    }
    if (ok) {
      const EOS_Lobby_UpdateLobbyOptions update{EOS_LOBBY_UPDATELOBBY_API_LATEST, modification};
      lobby_result_ = EOS_RequestInProgress;
      EOS_Lobby_UpdateLobby(lobby_, &update, this, OnLobbyResult<EOS_Lobby_UpdateLobbyCallbackInfo>);
      ok = WaitLobby(operation);
    }
    EOS_LobbyModification_Release(modification);
    return ok;
  }

  bool PublishMemberName(const std::string& name) {
    // Publish before connecting, independently of secret-character negotiation.
    return PublishMemberAttribute("name", name, "publish EOS display name");
  }

  bool PublishSecret(const std::string& value) {
    if (!PublishMemberAttribute("secret", value, "publish EOS secret characters")) return false;
    secret_published_ = value;
    return true;
  }

  // The opponent's value, empty until it is on the lobby.
  std::string ReadPeerSecret() { return ReadPeerAttribute("secret"); }

  std::string ReadPeerAttribute(const char* name) {
    const EOS_Lobby_CopyLobbyDetailsHandleOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST, lobby_id_.c_str(), local_};
    EOS_HLobbyDetails details = nullptr;
    if (EOS_Lobby_CopyLobbyDetailsHandle(lobby_, &copy, &details) != EOS_Success || !details) return {};
    const EOS_LobbyDetails_CopyMemberAttributeByKeyOptions key{EOS_LOBBYDETAILS_COPYMEMBERATTRIBUTEBYKEY_API_LATEST, remote_,
                                                               name};
    EOS_Lobby_Attribute* attribute = nullptr;
    std::string value;
    if (EOS_LobbyDetails_CopyMemberAttributeByKey(details, &key, &attribute) == EOS_Success && attribute && attribute->Data &&
        attribute->Data->ValueType == EOS_AT_STRING && attribute->Data->Value.AsUtf8) {
      value = attribute->Data->Value.AsUtf8;
    }
    if (attribute) EOS_Lobby_Attribute_Release(attribute);
    EOS_LobbyDetails_Release(details);
    return value;
  }

  // Once per lobby and whenever either side changes: put this player's set on the lobby, tell the game the opponent's.
  // A failure here only means the secret characters stay off: nothing else depends on it.
  bool PumpSecret(ssf2t::online::EosMenuMailbox& mailbox) {
    if (lobby_id_ != secret_lobby_) {
      secret_lobby_ = lobby_id_;
      secret_published_.clear();
      secret_peer_.clear();
      secret_effective_ = -1;
      secret_next_ = {};
    }
    const auto now = std::chrono::steady_clock::now();
    if (lobby_id_.empty() || !secret_known_ || now < secret_next_) return true;
    secret_next_ = now + 400ms;
    const int enabled_here = menu_ranked_ ? 0 : secret_enabled_;
    const std::string value = std::to_string(secret_supports_) + "/" + std::to_string(enabled_here);
    if (secret_published_ != value && !PublishSecret(value)) {
      log_ << "secret_publish=failed\n" << std::flush;
      return !failed_;
    }
    if (!remote_ || peer_gone_) {
      secret_peer_.clear();
      secret_effective_ = -1;
      return true;
    }
    const std::string peer = ReadPeerSecret();
    int supports = 0, enabled = 0;
    char slash = 0;
    std::istringstream parse(peer);
    if (!(parse >> supports >> slash >> enabled) || slash != '/') return true;
    supports &= 7;
    enabled &= supports;
    const int effective = secret_supports_ & enabled_here & enabled;
    if (peer == secret_peer_ && effective == secret_effective_) return true;
    secret_peer_ = peer;
    secret_effective_ = effective;
    log_ << "secret_peer=" << peer << " effective=" << effective << '\n' << std::flush;
    return MenuEvent(mailbox, "{\"ev\":\"match.secret\",\"match\":\"" + GuestSessionId(lobby_id_) + "\",\"secret\":{\"peer\":{\"supports\":" +
                                  SecretSetJson(supports) + ",\"enabled\":" + SecretSetJson(enabled) + "},\"effective\":" +
                                  SecretSetJson(effective) + "}}");
  }

  // ---- social: display names, friends, presence, invitations (src/online/social.h is the wire) ----

  // The name other players see: the Epic display name as the game draws it. Empty when it is unknown or hidden.
  std::string PublishedName() const {
    if (!social_ || social_privacy_ == social::Privacy::kOff) return {};
    return ssf2t::online::GameName(social_->name());
  }

  // The opponent's name from its lobby attribute, waiting a moment for it; the account code when it never arrives.
  std::string PeerDisplayName(const std::string& fallback) {
    const auto until = std::chrono::steady_clock::now() + 2500ms;
    do {
      const std::string name = ReadPeerAttribute("name");
      if (!name.empty()) return ssf2t::online::GameName(name);
      EOS_Platform_Tick(platform_);
      std::this_thread::sleep_for(20ms);
    } while (std::chrono::steady_clock::now() < until && !failed_);
    return fallback;
  }

  bool StartSocial() {
    social_privacy_ = social::PrivacyFrom(Env("SSF2T_SOCIAL_PRIVACY"));
    std::error_code ignored;
    fs::create_directories(own_ / "social", ignored);
    social::Service::Hooks hooks;
    hooks.tournament_invite = [&](EOS_HLobbyDetails details) {
      return tournament_.enabled() && tournament_.Owns(tournament::GetLobbyInfo(details));
    };
    hooks.room_token = GuestSessionId;
    hooks.can_invite = [&](std::string_view lobby, EOS_ProductUserId player) {
      return lobby != tournament_.id() || tournament_.CanInvite(player);
    };
    hooks.accept_invite = [this](const std::string& invite) { return RoomFromInvite(invite); };
    hooks.join_lobby = [this](const std::string& lobby) { return RoomFromLobbyId(lobby); };
    social_ = std::make_unique<social::Service>(platform_, epic_account_, local_, product_id_, social_privacy_, manage_friends_,
                                                [this](const std::string& line) { log_ << line << '\n' << std::flush; },
                                                std::move(hooks));
    social_->Start();
    const auto until = std::chrono::steady_clock::now() + 5s;
    while (!social_->name_ready() && std::chrono::steady_clock::now() < until) {
      EOS_Platform_Tick(platform_);
      std::this_thread::sleep_for(5ms);
    }
    log_ << "social=started name=" << (social_->name_ready() ? "ok" : "missing") << " privacy="
         << (social_privacy_ == social::Privacy::kOff ? "off" : social_privacy_ == social::Privacy::kLimited ? "limited" : "full")
         << '\n' << std::flush;
    return true;
  }

  // Clients' requests in, replies and snapshots out. The activity is read from this bridge's own state: nothing the game
  // says can make it show something else.
  bool PumpSocial(ssf2t::online::EosMenuMailbox& mailbox) {
    std::string request;
    while (mailbox.Take("request", request, social_received_)) {
      if (const auto parsed = json::Parse(request)) social_->Handle(*parsed);
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < next_social_) return true;
    next_social_ = now + 100ms;
    social::Service::Activity activity;
    activity.ranked = menu_ranked_;
    activity.lobby_presence = !lobby_id_.empty() && LobbyPresenceEnabled();
    activity.state = remote_ ? social::SocialState::kMatch
                             : !lobby_id_.empty() ? social::SocialState::kLobby : social::SocialState::kMenu;
    if (!casual_room_.Id().empty() && tournament_.id().empty()) {
      activity.lobby_presence = false;
      activity.state = social::SocialState::kLobby;
      activity.lobby_id = casual_room_.Id();
      if (casual_room_.Public() && social_privacy_ == social::Privacy::kFull) activity.join_info = casual_room_.Id();
    } else if (!tournament_.id().empty()) {
      activity.lobby_presence = social_privacy_ == social::Privacy::kFull;
      if (!remote_) activity.state = social::SocialState::kLobby;
      if (tournament_.CanInvite()) activity.lobby_id = tournament_.id();
    } else if (lobby_owner_ && !lobby_id_.empty() && !remote_) {
      activity.lobby_id = lobby_id_;
      if (!menu_ranked_) activity.join_info = lobby_id_;
    }
    social_->ForgetJoinedInvites(lobby_id_, tournament_.id());
    social_->ForgetJoinedInvites(casual_room_.Id(), {});
    // The invite may stay in the EOS cache after the owner destroys its lobby.
    // Publish closed room tokens so only invitations for those rooms are retired.
    social_->SetOwnedRooms(lobby_owner_ ? std::string_view(lobby_id_) : std::string_view{},
                          tournament_.owns_room() ? std::string_view(tournament_.id()) : std::string_view{});
    social_->SetActivity(activity);
    for (const std::string& event : social_->Tick()) {
      if (!mailbox.Send("event", event, social_sent_)) return Fail("write EOS social event");
    }
    PumpLobbyChat(mailbox, now);
    voice_.Pump(mailbox, menu_ranked_ || casual_duel_ || menu_guest_ != "tu023" || peer_gone_ ? std::string{} : lobby_id_,
                remote_, now);
    return true;
  }

  void PumpLobbyChat(ssf2t::online::EosMenuMailbox& mailbox, std::chrono::steady_clock::time_point now) {
    using namespace ssf2t::online;
    const std::string room = remote_ && !lobby_id_.empty() && !peer_gone_ && route_ != EOS_NCT_NoConnection
                                 ? GuestSessionId(lobby_id_) : std::string{};
    const auto emit = [&](std::string_view kind, std::string_view data) {
      return mailbox.Send("chat-event", std::string(kind) + ' ' + social_wire::Quote(data), chat_events_);
    };
    if (room != chat_room_) {
      if (!emit("room", room)) return;
      chat_room_ = room;
      chat_incoming_rate_ = {};
      chat_outgoing_rate_ = {};
    }
    std::string wire;
    for (unsigned i = 0; i < 8 && mailbox.Take("chat-send", wire, chat_requests_); ++i) {
      const auto separator = wire.find(' ');
      if (separator == std::string::npos || room.empty() || wire.compare(0, separator, room) != 0) {
        emit("status", "disconnected");
        continue;
      }
      const std::string_view payload = std::string_view(wire).substr(separator + 1);
      const auto text = DecodeLobbyChatText(payload);
      if (!text) {
        emit("status", "invalid");
      } else if (!chat_outgoing_rate_.Allow(now)) {
        emit("status", "slow_down");
      } else {
        const EOS_P2P_SendPacketOptions send{EOS_P2P_SENDPACKET_API_LATEST, local_, remote_, &socket_id_,
                                           kLobbyChatChannel, uint32_t(payload.size()), payload.data(),
                                           EOS_FALSE, EOS_PR_ReliableOrdered, EOS_TRUE};
        if (EOS_P2P_SendPacket(p2p_, &send) == EOS_Success) emit("local", *text);
        else emit("status", "failed");
      }
    }
    if (room.empty()) return;
    // Receive bounded work on its own channel, without touching GGPO traffic or counters.
    std::array<char, EOS_P2P_MAX_PACKET_SIZE> packet{};
    const uint8_t wanted = kLobbyChatChannel;
    const EOS_P2P_ReceivePacketOptions receive{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, uint32_t(packet.size()), &wanted};
    for (unsigned i = 0; i < 8; ++i) {
      EOS_ProductUserId from = nullptr;
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      uint8_t channel = 0;
      uint32_t bytes = 0;
      if (EOS_P2P_ReceivePacket(p2p_, &receive, &from, &socket, &channel, packet.data(), &bytes) != EOS_Success) break;
      if (!Matches(from, &socket) || channel != wanted || bytes > kLobbyChatWireBytes) continue;
      if (const auto text = DecodeLobbyChatText({packet.data(), bytes}); text && chat_incoming_rate_.Allow(now))
        emit("peer", *text);
    }
  }

  // A lobby the game can join as if it had found it itself: kept as the only room, its ad returned.
  std::string RegisterRoom(EOS_HLobbyDetails details, bool official_overlay = false, bool invited = false) {
    if (official_overlay && !Compatible(details, MenuCasualFilters(), invited)) {
      EOS_LobbyDetails_Release(details);
      return {};
    }
    Room room;
    room.details = details;
    const EOS_LobbyDetails_CopyInfoOptions options{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    if (EOS_LobbyDetails_CopyInfo(details, &options, &info) == EOS_Success && info) {
      room.owner = info->LobbyOwnerUserId;
      if (info->LobbyId) room.session = GuestSessionId(info->LobbyId);
      EOS_LobbyDetails_Info_Release(info);
    }
    if (room.session.empty() || (!lobby_id_.empty() && room.session == GuestSessionId(lobby_id_))) {
      EOS_LobbyDetails_Release(details);
      return {};
    }
    std::string ad = MenuAd(room.session, details, -1);
    // A pm.search already queued by the guest can replace rooms_ before TU023
    // finishes leaving. Keep the one accepted handle out of those search results.
    if (offered_room_.details) EOS_LobbyDetails_Release(offered_room_.details);
    offered_room_ = std::move(room);
    offered_until_ = std::chrono::steady_clock::now() + 10min;
    return ad;
  }

  std::string RoomFromInvite(const std::string& invite_id) {
    const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                invite_id.c_str()};
    EOS_HLobbyDetails details = nullptr;
    if (EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &copy, &details) != EOS_Success || !details) return {};
    if (casual_room_.IsRoom(tournament::GetLobbyInfo(details))) {
      return casual_room_.JoinInvited(tournament::Details(details)) ? "null" : "";
    }
    if (tournament_.Owns(tournament::GetLobbyInfo(details))) {
      return tournament_.Join(tournament::Details(details)) ? "null" : "";
    }
    const auto info = tournament::GetLobbyInfo(details);
    if (casual_room_.OwnsDuel(info) || (tournament_.enabled() && info.bucket == tournament_.FightBucket())) {
      EOS_LobbyDetails_Release(details);
      return {};
    }
    return RegisterRoom(details, true, true);
  }

  std::string RoomFromLobbyId(const std::string& lobby_id, bool official_overlay = false) {
    if (lobby_id.empty() || lobby_id == lobby_id_) return {};
    const EOS_Lobby_CreateLobbySearchOptions create{EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST, 1};
    EOS_HLobbySearch search = nullptr;
    if (EOS_Lobby_CreateLobbySearch(lobby_, &create, &search) != EOS_Success || !search) return {};
    const EOS_LobbySearch_SetLobbyIdOptions by_id{EOS_LOBBYSEARCH_SETLOBBYID_API_LATEST, lobby_id.c_str()};
    std::string ad;
    if (EOS_LobbySearch_SetLobbyId(search, &by_id) == EOS_Success) {
      const EOS_LobbySearch_FindOptions find{EOS_LOBBYSEARCH_FIND_API_LATEST, local_};
      lobby_result_ = EOS_RequestInProgress;
      EOS_LobbySearch_Find(search, &find, this, OnLobbyResult<EOS_LobbySearch_FindCallbackInfo>);
      const auto until = std::chrono::steady_clock::now() + 5s;
      while (lobby_result_ == EOS_RequestInProgress && std::chrono::steady_clock::now() < until && !failed_) {
        EOS_Platform_Tick(platform_);
        std::this_thread::sleep_for(5ms);
      }
      if (lobby_result_ == EOS_Success) {
        const EOS_LobbySearch_CopySearchResultByIndexOptions copy{EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST, 0};
        EOS_HLobbyDetails details = nullptr;
        if (EOS_LobbySearch_CopySearchResultByIndex(search, &copy, &details) == EOS_Success && details) {
          if (!official_overlay && casual_room_.IsRoom(tournament::GetLobbyInfo(details)))
            ad = casual_room_.JoinInvited(tournament::Details(details)) ? "null" : "";
          else
            ad = RegisterRoom(details, official_overlay);
        }
      }
    }
    if (lobby_result_ != EOS_RequestInProgress) EOS_LobbySearch_Release(search);  // never while its answer is still due
    return ad;
  }

  void SetMenuSocket(std::string_view match, bool retry = false) {
    const std::string socket_name = (retry ? "SF2RTRY" : "SF2MENU") + std::string(match);
    std::memset(socket_id_.SocketName, 0, sizeof(socket_id_.SocketName));
    std::memcpy(socket_id_.SocketName, socket_name.data(), socket_name.size());
  }

  bool PrepareMenuJoin(EOS_HLobbyDetails details, std::string& expected_lobby) {
    const EOS_LobbyDetails_CopyInfoOptions options{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    const auto copied = EOS_LobbyDetails_CopyInfo(details, &options, &info);
    if (copied != EOS_Success || !info) return Fail("read EOS lobby before connecting", copied);
    joining_owner_ = info->LobbyOwnerUserId;
    if (info->LobbyId) expected_lobby = info->LobbyId;
    EOS_LobbyDetails_Info_Release(info);
    if (expected_lobby.empty()) return Fail("read EOS lobby id before joining");
    SetMenuSocket(GuestSessionId(expected_lobby));
    // The host can initiate as soon as EOS reports the new member. Bind before joining and
    // accept any early request only after ReadLobbyPeer verifies the membership.
    return ListenForPeer();
  }

  bool MenuConnect(ssf2t::online::EosMenuMailbox& mailbox, uint16_t bridge_port,
                   std::optional<bool> rotation = {}) {
    playing_first_ = rotation.value_or(lobby_owner_);
    const auto match = GuestSessionId(lobby_id_);
    SetMenuSocket(match);
    if (rotation && open_) {
      // The native room expires participants long before EOS gives up on NAT traversal.
      // Keep forwarding its VDP traffic through the owner until the new route is ready.
      const auto requested = Env("SSF2T_EOS_ROUTE");
      const auto partner = ReadPeerAttribute("menu_route");
      if ((requested == "relay" && partner == "direct") || (requested == "direct" && partner == "relay"))
        return false;
      rotation_requires_relay_ = requested == "relay" || partner == "relay";
      rotation_retried_ = false;
      if (rotation_requires_relay_) {
        if (!ConfigureRoute("relay")) return false;
        room_relay_ = requested != "relay";
      }
      if (!ConnectPeer(true, match + "-listening", true)) return false;
      rotation_waiting_ = true;
      rotation_confirmed_ = false;
      rotation_token_ = NowUs();
      const auto policy = Env("SSF2T_EOS_ROUTE");
      rotation_auto_ = (policy.empty() || policy == "auto") && partner != "direct";
      const auto now = std::chrono::steady_clock::now();
      rotation_fallback_ = now + 4s;
      rotation_until_ = now + 30s;
      rotation_probe_ = {};
      return true;
    }
    if (!rotation && open_ && NativeCasual() && !menu_ranked_ && !menu_tournament_ && !casual_duel_) {
      if (!ConnectCasualPeer(match)) return false;
    } else if (!ConnectPeer(rotation.has_value() || playing_first_, match + "-listening")) return false;
    if (!AnnounceMenuPeer(mailbox, bridge_port, rotation.has_value())) return false;
    if (!rotation)
      casual_room_.RememberNativeDuel(playing_first_ ? local_ : remote_, playing_first_ ? remote_ : local_);
    return true;
  }

  // EOS reports establishment before the first datagram can traverse a route.
  // Correlate an echo on this socket before handing it to TU023. The probe is
  // already understood by older clients. No game or rollback frames are sent.
  bool ConnectCasualPeer(const std::string& match) {
    const auto policy = Env("SSF2T_EOS_ROUTE");
    const bool automatic = policy.empty() || policy == "auto";
    auto other = ReadPeerAttribute("menu_route");
    if (playing_first_ && other.empty()) {
      const auto limit = std::chrono::steady_clock::now() + 1200ms;
      while (other.empty() && std::chrono::steady_clock::now() < limit && !StopRequested()) {
        EOS_Platform_Tick(platform_);
        std::this_thread::sleep_for(15ms);
        other = ReadPeerAttribute("menu_route");
      }
    }
    if ((other == "direct" && policy == "relay") || (other == "relay" && policy == "direct")) {
      log_ << "menu_route=incompatible_policy\n" << std::flush;
      return false;
    }
    const bool relay = policy == "relay" || other == "relay";
    const bool direct = policy == "direct" || other == "direct";
    const bool can_retry = !direct && (other == "relay" || other == "auto");
    for (int attempt = 0; attempt < 2; ++attempt) {
      const bool require_relay = relay || attempt;
      if (require_relay && automatic) {
        if (!ConfigureRoute("relay")) return false;
        room_relay_ = true;
      }
      if (!ConnectPeer(playing_first_ || attempt, match + "-listening", true)) return false;
      const auto until = std::chrono::steady_clock::now() + (!attempt && can_retry ? 4s : 8s);
      auto next = std::chrono::steady_clock::now();
      verify_stamp_ = NowUs();
      verified_ = false;
      while (!failed_ && !StopRequested() && std::chrono::steady_clock::now() < until) {
        EOS_Platform_Tick(platform_);
        ServePings();
        if (route_ != EOS_NCT_NoConnection) {
          if ((require_relay && route_ != EOS_NCT_RelayedConnection) ||
              (direct && route_ != EOS_NCT_DirectConnection)) break;
          if (verified_) {
            verify_stamp_ = 0;
            log_ << "menu_route=verified\n" << std::flush;
            return true;
          }
          if (std::chrono::steady_clock::now() >= next) {
            SendPing(remote_, socket_id_, 1, verify_stamp_, false);
            next = std::chrono::steady_clock::now() + 100ms;
          }
        }
        std::this_thread::sleep_for(3ms);
      }
      verify_stamp_ = 0;
      if (attempt || !can_retry || failed_ || StopRequested()) break;
      log_ << "menu_route=retry_relay\n" << std::flush;
      const auto peer = remote_;
      if (!ClosePeer()) return false;
      remote_ = peer;
      SetMenuSocket(match, true);
      const auto drain = std::chrono::steady_clock::now() + 250ms;
      while (std::chrono::steady_clock::now() < drain) {
        EOS_Platform_Tick(platform_);
        std::this_thread::sleep_for(5ms);
      }
    }
    log_ << "menu_route=unavailable\n" << std::flush;
    return false;
  }

  bool AnnounceMenuPeer(ssf2t::online::EosMenuMailbox& mailbox, uint16_t bridge_port, bool rotation) {
    const auto match = GuestSessionId(lobby_id_);
    const auto expected_route = Env("SSF2T_EOS_ROUTE");
    if (!expected_route.empty() && expected_route != "auto" &&
        route_ != (expected_route == "relay" ? EOS_NCT_RelayedConnection : EOS_NCT_DirectConnection))
      return Fail("unexpected EOS menu route");
    const std::string role = playing_first_ ? "host" : "join";
    const std::string other_role = playing_first_ ? "join" : "host";
    const std::string other_id = PlayerCode(remote_, playing_first_ ? "EOS-P2" : "EOS-P1");
    const std::string other_name = open_ ? PeerDisplayName(other_id) : other_id;
    log_ << "menu_lobby_members=2\n" << std::flush;
    const std::string envelope = (playing_first_ || rotation) ? "{\"ev\":\"match.created\"" :
        "{\"re\":" + std::to_string(menu_join_sequence_) + ",\"code\":\"ok\"";
    const std::string assignment = envelope + ",\"match\":\"" + match + "\",\"session\":\"" + match +
        "\",\"role\":\"" + role + "\",\"guest\":\"" + menu_guest_ + "\",\"build\":3" +
        (tournament_pair_ ? ",\"tournament\":true" : "") + (casual_duel_ ? ",\"casual_duel\":true" : "") +
        ",\"peer\":{\"player\":\"" + other_id + "\",\"name\":" + ssf2t::online::social_wire::Quote(other_name) + "}}";
    const std::string peer = "{\"ev\":\"match.peer\",\"match\":\"" + match + "\",\"player\":\"" + other_id +
        "\",\"name\":" + ssf2t::online::social_wire::Quote(other_name) + ",\"role\":\"" + other_role + "\",\"ip\":\"127.0.0.1\",\"port\":" + std::to_string(bridge_port) + "}";
    return MenuEvent(mailbox, assignment) && MenuEvent(mailbox, peer) && (!menu_ranked_ || RankedStart(match));
  }

  bool LobbyPresenceEnabled() const {
    return open_ && epic_account_ && !menu_ranked_ && social_privacy_ == social::Privacy::kFull;
  }

  bool CreateLobby(EOS_ELobbyPermissionLevel permission, const char* bucket, uint32_t limit = 2) {
    EOS_Lobby_CreateLobbyOptions create{};
    create.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    create.LocalUserId = local_;
    create.MaxLobbyMembers = limit;
    create.PermissionLevel = permission;
    create.bAllowInvites = (permission == EOS_LPL_INVITEONLY || (open_ && !menu_ranked_)) ? EOS_TRUE : EOS_FALSE;
    create.bDisableHostMigration = EOS_TRUE;
    create.bPresenceEnabled = !tournament_pair_ && !casual_duel_ && LobbyPresenceEnabled() ? EOS_TRUE : EOS_FALSE;
    create.BucketId = bucket;
    create.bEnableRTCRoom = voice_.Available() && !menu_ranked_ && !casual_duel_ && menu_guest_ == "tu023" ? EOS_TRUE : EOS_FALSE;
    const auto local_rtc = ssf2t::online::MutedLobbyAudio();
    if (create.bEnableRTCRoom) create.LocalRTCOptions = &local_rtc;
    create.RTCRoomJoinActionType = EOS_ELobbyRTCRoomJoinActionType::EOS_LRRJAT_ManualJoin;
    const auto create_lobby = [&] {
      lobby_result_ = EOS_RequestInProgress;
      EOS_Lobby_CreateLobby(lobby_, &create, this, OnLobbyResult<EOS_Lobby_CreateLobbyCallbackInfo>);
    };
    create_lobby();
    if (create.bEnableRTCRoom) {
      if (!Wait("create EOS lobby with voice", [&] { return lobby_result_ != EOS_RequestInProgress; })) return false;
      if (lobby_result_ == EOS_ClientPolicyMissingAction || lobby_result_ == EOS_AccessDenied ||
          lobby_result_ == EOS_Disabled || lobby_result_ == EOS_NotImplemented) {
        log_ << "voice_room_unavailable=" << EOS_EResult_ToString(lobby_result_) << '\n' << std::flush;
        create.bEnableRTCRoom = EOS_FALSE;
        create.LocalRTCOptions = nullptr;
        create_lobby();
      }
    }
    if (!WaitLobby("create EOS lobby")) return false;
    return CheckNewLobby();
  }

  bool HostLobby() {
    if (!CreateLobby(EOS_LPL_INVITEONLY, "ssf2t-phase4a")) return false;
    log_ << "lobby=created-private\n" << std::flush;
    const EOS_Lobby_SendInviteOptions invite{EOS_LOBBY_SENDINVITE_API_LATEST, lobby_id_.c_str(), local_, invite_peer_};
    lobby_result_ = EOS_RequestInProgress;
    EOS_Lobby_SendInvite(lobby_, &invite, this, OnLobbyResult<EOS_Lobby_SendInviteCallbackInfo>);
    if (!WaitLobby("send EOS lobby invite")) return false;
    log_ << "invite=sent\n" << std::flush;
    return true;
  }

  bool JoinInvite() {
    if (!Wait("EOS lobby invite timeout", [&] { return !invite_id_.empty(); })) return false;
    const EOS_Lobby_CopyLobbyDetailsHandleByInviteIdOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYINVITEID_API_LATEST,
                                                                invite_id_.c_str()};
    EOS_HLobbyDetails details = nullptr;
    const auto result = EOS_Lobby_CopyLobbyDetailsHandleByInviteId(lobby_, &copy, &details);
    if (result != EOS_Success || !details) return Fail("copy EOS lobby invite details", result);
    if (!JoinLobby(details, "accept EOS lobby invite")) return false;
    previous_invite_.swap(invite_id_);
    invite_id_.clear();
    log_ << "invite=accepted\n" << std::flush;
    return true;
  }

  bool JoinLobby(EOS_HLobbyDetails details, const char* operation, bool overlay = false) {
    const bool menu_join = open_ && menu_started_;
    const Seats seats = menu_join && NativeCasual() ? ReadSeats(details) : Seats{};
    if (!seats.Valid()) {
      EOS_LobbyDetails_Release(details);
      return false;
    }
    std::string expected_lobby;
    if (menu_join && !PrepareMenuJoin(details, expected_lobby)) {
      EOS_LobbyDetails_Release(details);
      return false;
    }
    const bool listen_room = menu_join && (seats.total > 2 || seats.reserved);
    if (listen_room && !casual_room_.ListenPlayerMatch(expected_lobby, joining_owner_)) {
      EOS_LobbyDetails_Release(details);
      StopListeningForPeer();
      return false;
    }
    EOS_Lobby_JoinLobbyOptions join{};
    join.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
    join.LobbyDetailsHandle = details;
    join.LocalUserId = local_;
    join.bPresenceEnabled = !tournament_pair_ && !casual_duel_ && LobbyPresenceEnabled() ? EOS_TRUE : EOS_FALSE;
    const auto local_rtc = ssf2t::online::MutedLobbyAudio();
    if (voice_.Available() && !casual_duel_) join.LocalRTCOptions = &local_rtc;
    join.RTCRoomJoinActionType = EOS_ELobbyRTCRoomJoinActionType::EOS_LRRJAT_ManualJoin;
    lobby_result_ = EOS_RequestInProgress;
    EOS_Lobby_JoinLobby(lobby_, &join, this, OnLobbyResult<EOS_Lobby_JoinLobbyCallbackInfo>);
    const bool joined = overlay
        ? Wait(operation, [&] { return lobby_result_ != EOS_RequestInProgress; }) && lobby_result_ == EOS_Success
        : WaitLobby(operation);
    EOS_LobbyDetails_Release(details);
    if (joined && menu_join) {
      // The selected room already passed its search, invite, or Tournament check.
      // EOS may return the same lobby after a guest leaves and its owner keeps it.
      if (lobby_id_ == expected_lobby) {
        if (listen_room && !casual_room_.AttachPlayerMatch(lobby_id_, casual_bucket_, seats, false)) {
          casual_room_.StopTransport();
          StopListeningForPeer();
          return false;
        }
        if (lobby_id_ == previous_lobby_) log_ << "menu_lobby=rejoined\n" << std::flush;
        return true;
      }
      Fail("EOS joined a different lobby");
    } else if (joined && CheckNewLobby()) {
      return true;
    }
    if (listen_room) casual_room_.StopTransport();
    if (open_ && menu_started_) StopListeningForPeer();
    return false;
  }

  bool CheckNewLobby() {
    return (!lobby_id_.empty() && lobby_id_ != previous_lobby_) || Fail("expected a new EOS lobby");
  }

  bool AdvertiseCasual(EOS_ELobbyPermissionLevel permission, const CasualFilters& filters, Seats seats = {}) {
    if (NativeCasual() && (seats.total != 2 || seats.reserved)) {
      const auto access = seats.InviteOnly(1) ? EOS_LPL_INVITEONLY : permission;
      if (!CreateLobby(access, casual_bucket_.c_str(), seats.MemberLimit(1))) return false;
      if (!SetLobbyAttributes({{kCasualKeys[0], filters[0]}, {kCasualKeys[1], filters[1]}, {kCasualKeys[2], filters[2]}},
                              "tu023_slots", (seats.total << 8) | seats.reserved)) return false;
      if (!casual_room_.AttachPlayerMatch(lobby_id_, casual_bucket_, seats, true)) return false;
      log_ << "native_player_match capacity=" << seats.total << " reserved=" << seats.reserved
           << " public_limit=" << seats.PublicCapacity() << '\n' << std::flush;
      return true;
    }
    if (menu_ranked_) {
      return CreateLobby(permission, casual_bucket_.c_str()) &&
          SetLobbyAttributes({{kCasualKeys[0], filters[0]}, {kCasualKeys[1], filters[1]},
                              {kCasualKeys[2], filters[2]}}, "elo", ranked_elo_);
    }
    return CreateLobby(permission, casual_bucket_.c_str()) &&
           SetLobbyAttributes({{kCasualKeys[0], filters[0]}, {kCasualKeys[1], filters[1]}, {kCasualKeys[2], filters[2]}});
  }

  bool SetLobbyAttributes(std::initializer_list<std::pair<const char*, const char*>> attributes,
                          const char* number_key = nullptr, int64_t number = 0) {
    const EOS_Lobby_UpdateLobbyModificationOptions update_options{EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST,
                                                                 local_, lobby_id_.c_str()};
    EOS_HLobbyModification modification = nullptr;
    const auto opened = EOS_Lobby_UpdateLobbyModification(lobby_, &update_options, &modification);
    if (opened != EOS_Success || !modification) return Fail("open EOS lobby attribute update", opened);
    for (const auto& [key, value] : attributes) {
      const auto attribute = StringAttribute(key, value);
      const EOS_LobbyModification_AddAttributeOptions add{EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST,
                                                         &attribute, EOS_LAT_PUBLIC};
      const auto result = EOS_LobbyModification_AddAttribute(modification, &add);
      if (result != EOS_Success) {
        EOS_LobbyModification_Release(modification);
        return Fail("set EOS lobby attributes", result);
      }
    }
    if (number_key) {
      EOS_Lobby_AttributeData attribute{};
      attribute.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
      attribute.Key = number_key;
      attribute.Value.AsInt64 = number;
      attribute.ValueType = EOS_AT_INT64;
      const EOS_LobbyModification_AddAttributeOptions add{EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST, &attribute, EOS_LAT_PUBLIC};
      const auto result = EOS_LobbyModification_AddAttribute(modification, &add);
      if (result != EOS_Success) {
        EOS_LobbyModification_Release(modification);
        return Fail("set EOS lobby number", result);
      }
    }
    const EOS_Lobby_UpdateLobbyOptions update{EOS_LOBBY_UPDATELOBBY_API_LATEST, modification};
    lobby_result_ = EOS_RequestInProgress;
    EOS_Lobby_UpdateLobby(lobby_, &update, this, OnLobbyResult<EOS_Lobby_UpdateLobbyCallbackInfo>);
    const bool updated = WaitLobby("publish EOS lobby attributes");
    EOS_LobbyModification_Release(modification);
    return updated;
  }

  bool RunCasualProbes() {
    struct Probe { const char* name; int field; const char* value; };
    for (const Probe probe : {Probe{"private", -1, nullptr}, Probe{"game-version", 0, "0.0.1.2"},
                              Probe{"protocol-version", 1, "ggpo-next-0.6.0"}, Probe{"mode", 2, "other"}}) {
      CasualFilters filters = kCasualFilters;
      const bool private_lobby = probe.field < 0;
      if (!private_lobby) filters[size_t(probe.field)] = probe.value;
      const auto published = std::string(probe.name) + "-published";
      const auto checked = std::string(probe.name) + "-checked";
      if (lobby_owner_) {
        const auto permission = private_lobby ? EOS_LPL_INVITEONLY : EOS_LPL_PUBLICADVERTISED;
        if (!AdvertiseCasual(permission, filters)) return false;
        log_ << "search_probe=" << probe.name << '\n' << std::flush;
        if (!Publish(published, "1") ||
            !Wait("EOS search probe result timeout", [&] { return fs::exists(peer_ / checked); }) || !CloseLobby())
          return false;
      } else {
        if (!Wait("EOS search probe publication timeout", [&] { return fs::exists(peer_ / published); })) return false;
        if (!private_lobby) {
          EOS_HLobbyDetails decoy = nullptr;
          if (!FindCasual(filters, &decoy)) return false;
          EOS_LobbyDetails_Release(decoy);
        }
        if (!FindCasual(kCasualFilters, nullptr) || !Publish(checked, "1")) return false;
        log_ << "search_excluded=" << probe.name << '\n' << std::flush;
      }
    }
    return true;
  }

  bool EnterCasual(const std::string& scenario) {
    const auto empty = scenario + "-search-empty";
    if (lobby_owner_) {
      if (!Wait("EOS empty casual search timeout", [&] { return fs::exists(peer_ / empty); }) ||
          !AdvertiseCasual(EOS_LPL_PUBLICADVERTISED, kCasualFilters)) return false;
      log_ << "lobby=created-casual\n" << std::flush;
      return Publish(scenario + "-advertised", "1");
    }
    if (!FindCasual(kCasualFilters, nullptr, scenario == "reopened") || !Publish(empty, "1")) return false;
    log_ << "search=empty\n" << std::flush;
    if (!Wait("EOS casual lobby advertisement timeout", [&] { return fs::exists(peer_ / (scenario + "-advertised")); }))
      return false;
    EOS_HLobbyDetails match = nullptr;
    if (!FindCasual(kCasualFilters, &match)) return false;
    log_ << "search=compatible\n" << std::flush;
    if (!JoinLobby(match, "join EOS lobby from search")) return false;
    log_ << "lobby=joined-by-search\n" << std::flush;
    return true;
  }

  struct Room {
    std::string session;
    EOS_HLobbyDetails details = nullptr;
    EOS_ProductUserId owner = nullptr;
    int ping = -1, replies = 0;  // ping: lowest of all replies; replies: those to pings sent once the relay was up
    int steady = -1;  // lowest round trip among the replies to pings sent after the first reply arrived
    bool connected = false;
    uint32_t connected_us = 0;
  };

  void ReleaseRooms() {
    for (auto& room : rooms_) {
      if (room.details) EOS_LobbyDetails_Release(room.details);
    }
    rooms_.clear();
  }

  bool ConfigureSearch(EOS_HLobbySearch search, const CasualFilters& filters) {
    const auto set = [&](const char* key, const char* value) {
      const auto parameter = StringAttribute(key, value);
      const EOS_LobbySearch_SetParameterOptions options{EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST, &parameter, EOS_CO_EQUAL};
      const auto result = EOS_LobbySearch_SetParameter(search, &options);
      return result == EOS_Success || Fail("set EOS lobby search filter", result);
    };
    bool configured = set(EOS_LOBBY_SEARCH_BUCKET_ID, casual_bucket_.c_str());
    for (size_t i = 0; configured && i < filters.size(); ++i) configured = set(kCasualKeys[i], filters[i]);
    if (configured && menu_ranked_) {
      // Closest rating first: Epic sorts the answer by distance from this value.
      EOS_Lobby_AttributeData elo{};
      elo.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
      elo.Key = "elo";
      elo.Value.AsInt64 = ranked_elo_;
      elo.ValueType = EOS_AT_INT64;
      const EOS_LobbySearch_SetParameterOptions options{EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST, &elo, EOS_CO_DISTANCE};
      const auto result = EOS_LobbySearch_SetParameter(search, &options);
      configured = result == EOS_Success || Fail("set EOS lobby search rating", result);
    }
    return configured;
  }

  bool SearchRooms(const CasualFilters& filters) {
    ReleaseRooms();
    const EOS_Lobby_CreateLobbySearchOptions create{EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST, kMaxRooms};
    EOS_HLobbySearch search = nullptr;
    const auto opened = EOS_Lobby_CreateLobbySearch(lobby_, &create, &search);
    if (opened != EOS_Success || !search) return Fail("create EOS room search", opened);
    bool done = ConfigureSearch(search, filters);
    if (done) {
      const EOS_LobbySearch_FindOptions find{EOS_LOBBYSEARCH_FIND_API_LATEST, local_};
      lobby_result_ = EOS_RequestInProgress;
      EOS_LobbySearch_Find(search, &find, this, OnLobbyResult<EOS_LobbySearch_FindCallbackInfo>);
      done = Wait("EOS room search timeout", [&] { return lobby_result_ != EOS_RequestInProgress; });
    }
    if (done && lobby_result_ != EOS_Success && lobby_result_ != EOS_NotFound)
      done = Fail("find EOS rooms", lobby_result_);
    if (done && lobby_result_ == EOS_Success) {
      const EOS_LobbySearch_GetSearchResultCountOptions count{EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST};
      const auto found = std::min(EOS_LobbySearch_GetSearchResultCount(search, &count), kMaxRooms);
      for (uint32_t i = 0; i < found; ++i) {
        const EOS_LobbySearch_CopySearchResultByIndexOptions copy{EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST, i};
        Room room;
        if (EOS_LobbySearch_CopySearchResultByIndex(search, &copy, &room.details) != EOS_Success || !room.details)
          continue;
        const EOS_LobbyDetails_CopyInfoOptions options{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
        EOS_LobbyDetails_Info* info = nullptr;
        if (Compatible(room.details, filters) &&
            EOS_LobbyDetails_CopyInfo(room.details, &options, &info) == EOS_Success && info) {
          room.owner = info->LobbyOwnerUserId;
          if (info->LobbyId) room.session = GuestSessionId(info->LobbyId);
          EOS_LobbyDetails_Info_Release(info);
        }
        if (room.session.empty()) EOS_LobbyDetails_Release(room.details);
        else rooms_.push_back(std::move(room));
      }
    }
    EOS_LobbySearch_Release(search);
    return done;
  }

  static EOS_P2P_SocketId ProbeSocket() {
    EOS_P2P_SocketId socket{};
    socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    std::memcpy(socket.SocketName, kProbeSocket, sizeof(kProbeSocket));
    return socket;
  }

  // Only a host with an open room answers probes.
  static void EOS_CALL OnProbeRequest(const EOS_P2P_OnIncomingConnectionRequestInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (!self.lobby_owner_ || self.lobby_id_.empty()) return;
    const EOS_P2P_AcceptConnectionOptions options{EOS_P2P_ACCEPTCONNECTION_API_LATEST, self.local_, info->RemoteUserId,
                                                  info->SocketId};
    EOS_P2P_AcceptConnection(self.p2p_, &options);
  }

  // Our own 8-byte echo on its own channel, apart from GGPO: "P", type 1 ping or 2 pong, then the sender's clock.
  using PingPacket = std::array<uint8_t, 8>;

  static uint32_t NowUs() {
    return uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
  }

  void SendPing(EOS_ProductUserId to, const EOS_P2P_SocketId& socket, uint8_t type, uint32_t stamp, bool open) {
    PingPacket packet{'P', type};
    std::memcpy(packet.data() + 4, &stamp, sizeof(stamp));
    const EOS_P2P_SendPacketOptions send{EOS_P2P_SENDPACKET_API_LATEST, local_, to, &socket, kPingChannel,
                                        uint32_t(packet.size()), packet.data(), open ? EOS_TRUE : EOS_FALSE,
                                        EOS_PR_UnreliableUnordered, open ? EOS_FALSE : EOS_TRUE};
    EOS_P2P_SendPacket(p2p_, &send);  // a lost ping is just not measured
  }

  void ServePings() {
    const uint8_t channel_wanted = kPingChannel;
    const EOS_P2P_ReceivePacketOptions receive{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, EOS_P2P_MAX_PACKET_SIZE,
                                              &channel_wanted};
    std::array<uint8_t, EOS_P2P_MAX_PACKET_SIZE> data;
    for (;;) {
      EOS_ProductUserId from = nullptr;
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      uint8_t channel = 0;
      uint32_t bytes = 0;
      if (EOS_P2P_ReceivePacket(p2p_, &receive, &from, &socket, &channel, data.data(), &bytes) != EOS_Success) return;
      if (bytes != sizeof(PingPacket) || data[0] != 'P') continue;
      uint32_t stamp = 0;
      std::memcpy(&stamp, data.data() + 4, sizeof(stamp));
      const bool probe = std::strncmp(socket.SocketName, kProbeSocket, sizeof(socket.SocketName)) == 0;
      const bool match = remote_ && Matches(from, &socket);
      if (match && data[1] == 3 && route_ != EOS_NCT_NoConnection && casual_room_.Native()) {
        // Do not let the other end commit to a socket we must reopen.
        if (rotation_waiting_ && rotation_requires_relay_ && route_ != EOS_NCT_RelayedConnection) continue;
        SendPing(from, socket, 4, stamp, false);
        continue;
      }
      if (match && data[1] == 4 && rotation_waiting_ && stamp == rotation_token_) {
        rotation_confirmed_ = true;
        continue;
      }
      if (data[1] == 1) {
        if (match || (probe && lobby_owner_ && !lobby_id_.empty())) SendPing(from, socket, 2, stamp, false);
        continue;
      }
      if (data[1] != 2) continue;
      const int ms = int((NowUs() - stamp + 500) / 1000);
      if (match) {
        if (verify_stamp_) {
          if (stamp == verify_stamp_) verified_ = true;
          continue;  // retries share a token and are not RTT samples
        }
        PeerPing(ms);
      } else if (probe) {
        for (auto& room : rooms_) {
          if (room.owner != from) continue;
          if (room.ping < 0 || ms < room.ping) room.ping = ms;  // fallback: includes the relay set-up (about a second)
          if (!room.connected) {
            room.connected = true;
            room.connected_us = NowUs();
          } else if (int32_t(stamp - room.connected_us) > 0) {  // sent after the relay was up: the real round trip
            ++room.replies;
            if (room.steady < 0 || ms < room.steady) room.steady = ms;
          }
        }
      }
    }
  }

  // Ping of each listed room, over a relay so that browsing shows nobody's address. Bounded to 2.5 s, kept for 15 s
  // (the game repeats its search every few seconds). A host that does not answer stays unmeasured.
  void ProbeRooms(std::chrono::steady_clock::time_point deadline) {
    if (!open_) return;
    const auto now = std::chrono::steady_clock::now();
    bool wanted = false;
    for (auto& room : rooms_) {
      const auto known = pings_.find(room.session);
      if (known != pings_.end() && now - known->second.first < 15s) room.ping = known->second.second, room.replies = 3;
      else wanted = true;
    }
    // Reserve time for closing probe sockets before replying to the guest's five-second search.
    const auto until = std::min(now + 2500ms, deadline - 150ms);
    if (!wanted || until <= now) return;
    const EOS_P2P_GetRelayControlOptions query{EOS_P2P_GETRELAYCONTROL_API_LATEST};
    EOS_ERelayControl before = EOS_RC_AllowRelays;
    const EOS_P2P_SetRelayControlOptions force{EOS_P2P_SETRELAYCONTROL_API_LATEST, EOS_RC_ForceRelays};
    if (EOS_P2P_GetRelayControl(p2p_, &query, &before) != EOS_Success ||
        EOS_P2P_SetRelayControl(p2p_, &force) != EOS_Success)
      return;  // never probe in a way that could show an address
    const EOS_P2P_SocketId socket = ProbeSocket();
    auto next = now;
    while (std::chrono::steady_clock::now() < until) {
      EOS_Platform_Tick(platform_);
      if (std::chrono::steady_clock::now() >= next) {
        next = std::chrono::steady_clock::now() + 150ms;
        for (const auto& room : rooms_) {
          if (room.replies < 3) SendPing(room.owner, socket, 1, NowUs(), true);
        }
      }
      ServePings();
      if (std::all_of(rooms_.begin(), rooms_.end(), [](const Room& r) { return r.replies >= 3; })) break;
      std::this_thread::sleep_for(1ms);
    }
    const EOS_P2P_CloseConnectionsOptions close{EOS_P2P_CLOSECONNECTIONS_API_LATEST, local_, &socket};
    EOS_P2P_CloseConnections(p2p_, &close);
    // Let the probe connections go before a join opens the match connection.
    for (int i = 0; i < 100; ++i) {
      EOS_Platform_Tick(platform_);
      std::this_thread::sleep_for(1ms);
    }
    const EOS_P2P_SetRelayControlOptions restore{EOS_P2P_SETRELAYCONTROL_API_LATEST, before};
    EOS_P2P_SetRelayControl(p2p_, &restore);
    int answered = 0;
    for (auto& room : rooms_) {
      if (room.steady >= 0) room.ping = room.steady;
      if (room.ping < 0) continue;
      ++answered;
      pings_[room.session] = {now, room.ping};
    }
    log_ << "room_probe rooms=" << rooms_.size() << " answered=" << answered << '\n' << std::flush;
  }

  // The room's ping to the connected peer, for the game to show: twice a second, paused while a fight sends GGPO.
  void PingPeer() {
    const auto now = std::chrono::steady_clock::now();
    if (menu_ggpo_sent_ != ping_ggpo_count_) ping_ggpo_count_ = menu_ggpo_sent_, ping_ggpo_at_ = now;
    if (!remote_ || peer_gone_ || route_ == EOS_NCT_NoConnection) return;
    if (!ping_samples_.empty() && now - ping_pong_at_ > 3s) ClearPeerPing();
    if (now - ping_ggpo_at_ < 3s || now - ping_sent_at_ < 500ms) return;
    ping_sent_at_ = now;
    SendPing(remote_, socket_id_, 1, NowUs(), false);
  }

  void PeerPing(int ms) {
    ping_pong_at_ = std::chrono::steady_clock::now();
    ping_samples_.push_back(ms);
    if (ping_samples_.size() > 5) ping_samples_.erase(ping_samples_.begin());
    if (ping_samples_.size() < 2) return;  // the first answer carries the connection set-up
    const auto pending = own_ / "peer-ping.tmp";
    std::ofstream(pending) << *std::min_element(ping_samples_.begin(), ping_samples_.end()) << '\n';
    std::error_code ignored;
    fs::rename(pending, own_ / "peer-ping", ignored);
  }

  void ClearPeerPing() {
    ping_samples_.clear();
    std::error_code ignored;
    fs::remove(own_ / "peer-ping", ignored);
  }

  bool FindCasual(const CasualFilters& filters, EOS_HLobbyDetails* match, bool wait_for_empty = false, bool optional_match = false) {
    const EOS_Lobby_CreateLobbySearchOptions create{EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST, 2};
    EOS_HLobbySearch search = nullptr;
    const auto opened = EOS_Lobby_CreateLobbySearch(lobby_, &create, &search);
    if (opened != EOS_Success || !search) return Fail("create EOS casual search", opened);
    const bool found = ConfigureSearch(search, filters) && SearchCasual(search, filters, match, wait_for_empty, optional_match);
    EOS_LobbySearch_Release(search);
    return found;
  }

  bool ProbeRankedFilters() {
    auto filters = kRankedFilters;
    filters[0] = "0.0.1.2";
    if (!FindCasual(filters, nullptr)) return false;
    filters = kRankedFilters;
    filters[1] = "ggpo-next-0.6.0";
    if (!FindCasual(filters, nullptr)) return false;
    log_ << "ranked filters version=pass protocol=pass\n" << std::flush;
    return true;
  }

  bool SearchCasual(EOS_HLobbySearch search, const CasualFilters& filters, EOS_HLobbyDetails* match,
                    bool wait_for_empty, bool optional_match) {
    const EOS_LobbySearch_FindOptions find{EOS_LOBBYSEARCH_FIND_API_LATEST, local_};
    const EOS_LobbySearch_GetSearchResultCountOptions count_options{EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST};
    const uint32_t expected = match ? 1 : 0;
    for (int attempt = 0; attempt < 5; ++attempt) {
      lobby_result_ = EOS_RequestInProgress;
      EOS_LobbySearch_Find(search, &find, this, OnLobbyResult<EOS_LobbySearch_FindCallbackInfo>);
      if (!Wait("EOS casual search timeout", [&] { return lobby_result_ != EOS_RequestInProgress; })) return false;
      if (lobby_result_ != EOS_Success && lobby_result_ != EOS_NotFound) return Fail("find EOS casual lobby", lobby_result_);
      const auto count = lobby_result_ == EOS_NotFound ? 0 : EOS_LobbySearch_GetSearchResultCount(search, &count_options);
      if (optional_match && count == 0) return true;
      if (count == expected || (open_ && match && count > 1)) {
        if (!match) return true;
        const EOS_LobbySearch_CopySearchResultByIndexOptions copy{EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST, 0};
        const auto result = EOS_LobbySearch_CopySearchResultByIndex(search, &copy, match);
        if (result != EOS_Success || !*match) return Fail("copy EOS casual search result", result);
        if (CheckSearchResult(*match, filters)) return true;
        EOS_LobbyDetails_Release(*match);
        *match = nullptr;
        return false;
      }
      if (count > 1 || (!match && !wait_for_empty)) return Fail("unexpected results in EOS casual search");
      std::this_thread::sleep_for(1500ms);
    }
    return Fail(match ? "EOS casual lobby was not indexed" : "closed EOS casual lobby still searchable");
  }

  bool CheckSearchResult(EOS_HLobbyDetails details, const CasualFilters& filters) {
    return Compatible(details, filters) || Fail("unexpected EOS casual lobby details or attributes");
  }

  bool Compatible(EOS_HLobbyDetails details, const CasualFilters& filters, bool invited = false) {
    const EOS_LobbyDetails_CopyInfoOptions options{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    const auto result = EOS_LobbyDetails_CopyInfo(details, &options, &info);
    if (result != EOS_Success || !info) return false;
    // Only the closed test flow requires a newly created lobby each time.
    const bool allow_previous = open_ && menu_started_;
    const auto seats = NativeCasual() ? ReadSeats(details) : Seats{};
    // Only the EOS invite callback supplies an InviteId-backed handle. A
    // presence join or search result must still use publicly advertised slots.
    const bool public_slot = info->PermissionLevel == EOS_LPL_PUBLICADVERTISED &&
                             info->MaxMembers == seats.PublicCapacity();
    const bool private_slot = invited && seats.reserved && info->PermissionLevel == EOS_LPL_INVITEONLY &&
                              info->MaxMembers == seats.total;
    const bool expected = info->LobbyId && (allow_previous || info->LobbyId != previous_lobby_) && info->BucketId &&
                          info->BucketId == casual_bucket_ &&
                          (open_ ? info->LobbyOwnerUserId != local_ : info->LobbyOwnerUserId == invite_peer_) &&
                          seats.Valid() && (public_slot || private_slot) && info->AvailableSlots > 0 &&
                          info->AvailableSlots < info->MaxMembers;
    EOS_LobbyDetails_Info_Release(info);
    if (!expected) return false;
    for (size_t i = 0; i < filters.size(); ++i) {
      const EOS_LobbyDetails_CopyAttributeByKeyOptions copy{EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, kCasualKeys[i]};
      EOS_Lobby_Attribute* attribute = nullptr;
      const auto copied = EOS_LobbyDetails_CopyAttributeByKey(details, &copy, &attribute);
      if (copied != EOS_Success || !attribute) return false;
      const auto* data = attribute->Data;
      const bool equal = data && data->ValueType == EOS_AT_STRING && data->Value.AsUtf8 &&
                         std::string_view(data->Value.AsUtf8) == filters[i];
      EOS_Lobby_Attribute_Release(attribute);
      if (!equal) return false;
    }
    return true;
  }

  bool ReadLobbyPeer() {
    const EOS_Lobby_CopyLobbyDetailsHandleOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST,
                                                       lobby_id_.c_str(), local_};
    EOS_HLobbyDetails details = nullptr;
    const auto result = EOS_Lobby_CopyLobbyDetailsHandle(lobby_, &copy, &details);
    if (result == EOS_NotFound) return false;
    if (result != EOS_Success || !details) return Fail("copy EOS lobby membership", result);
    const EOS_LobbyDetails_GetMemberCountOptions count{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
    const auto members = EOS_LobbyDetails_GetMemberCount(details, &count);
    if (members != 2) {
      EOS_LobbyDetails_Release(details);
      if (members < 2) retiring_peer_ = nullptr;
      // Room membership is not a GGPO player list.
      if (casual_room_.Native() && members <= Seats::kMaximum) return false;
      return members > 2 && Fail("unexpected EOS lobby member count");
    }
    EOS_LobbyDetails_GetMemberByIndexOptions member{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, 0};
    const auto first = EOS_LobbyDetails_GetMemberByIndex(details, &member);
    member.MemberIndex = 1;
    const auto second = EOS_LobbyDetails_GetMemberByIndex(details, &member);
    const EOS_LobbyDetails_CopyInfoOptions info_options{EOS_LOBBYDETAILS_COPYINFO_API_LATEST};
    EOS_LobbyDetails_Info* info = nullptr;
    const auto copied = EOS_LobbyDetails_CopyInfo(details, &info_options, &info);
    EOS_LobbyDetails_Release(details);
    if (copied != EOS_Success || !info) return Fail("copy EOS lobby settings", copied);
    const auto permission = casual_ && !tournament_pair_ && !casual_duel_ ? EOS_LPL_PUBLICADVERTISED : EOS_LPL_INVITEONLY;
    const bool owner_ok = lobby_owner_ ? info->LobbyOwnerUserId == local_
                          : open_ ? info->LobbyOwnerUserId != local_ : info->LobbyOwnerUserId == invite_peer_;
    const bool expected = owner_ok && (casual_room_.Native()
        ? info->MaxMembers >= 2 && info->MaxMembers <= Seats::kMaximum
        : info->PermissionLevel == permission && info->MaxMembers == 2);
    EOS_LobbyDetails_Info_Release(info);
    const auto other = first == local_ ? second : second == local_ ? first : nullptr;
    if (other && other == retiring_peer_) return false;
    if (tournament_pair_ && other != tournament_pair_->peer) return false;
    if (casual_duel_ && other != casual_duel_->peer) return false;
    if (!expected || !other || (!open_ && other != invite_peer_)) return Fail("unexpected EOS lobby membership");
    retiring_peer_ = nullptr;
    remote_ = other;
    return true;
  }

  bool RetainCasualLobby(std::string_view reason = "peer_disconnect") {
    const EOS_Lobby_CopyLobbyDetailsHandleOptions copy{EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST,
                                                       lobby_id_.c_str(), local_};
    EOS_HLobbyDetails details = nullptr;
    if (EOS_Lobby_CopyLobbyDetailsHandle(lobby_, &copy, &details) != EOS_Success || !details) return false;
    const EOS_LobbyDetails_GetMemberCountOptions count{EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST};
    const uint32_t members = EOS_LobbyDetails_GetMemberCount(details, &count);
    bool peer_still_in_lobby = false;
    for (uint32_t index = 0; remote_ && index < members; ++index) {
      const EOS_LobbyDetails_GetMemberByIndexOptions member{EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST, index};
      if (EOS_LobbyDetails_GetMemberByIndex(details, &member) == remote_) peer_still_in_lobby = true;
    }
    EOS_LobbyDetails_Release(details);
    if (peer_still_in_lobby) {
      // A guest can lose P2P before EOS removes their membership. Free that slot before accepting another connection.
      const EOS_Lobby_KickMemberOptions kick{EOS_LOBBY_KICKMEMBER_API_LATEST, lobby_id_.c_str(), local_, remote_};
      lobby_result_ = EOS_RequestInProgress;
      EOS_Lobby_KickMember(lobby_, &kick, this, OnLobbyResult<EOS_Lobby_KickMemberCallbackInfo>);
      if (!Wait("remove disconnected Casual lobby member", [&] { return lobby_result_ != EOS_RequestInProgress; }))
        return false;
      if (lobby_result_ != EOS_Success && lobby_result_ != EOS_NotFound) return false;
    }
    retiring_peer_ = remote_;
    if (!ClosePeer()) return false;
    voice_.Stop();
    secret_peer_.clear();
    secret_effective_ = -1;
    secret_next_ = {};
    log_ << "menu_lobby=retained_after_" << reason << '\n' << std::flush;
    return true;
  }

  bool CloseLobby(bool cleanup = false) {
    voice_.Stop();
    lobby_result_ = EOS_RequestInProgress;
    if (lobby_owner_) {
      const EOS_Lobby_DestroyLobbyOptions destroy{EOS_LOBBY_DESTROYLOBBY_API_LATEST, local_, lobby_id_.c_str()};
      EOS_Lobby_DestroyLobby(lobby_, &destroy, this, OnLobbyResult<EOS_Lobby_DestroyLobbyCallbackInfo>);
    } else {
      const EOS_Lobby_LeaveLobbyOptions leave{EOS_LOBBY_LEAVELOBBY_API_LATEST, local_, lobby_id_.c_str()};
      EOS_Lobby_LeaveLobby(lobby_, &leave, this, OnLobbyResult<EOS_Lobby_LeaveLobbyCallbackInfo>);
    }
    const auto* step = lobby_owner_ ? "destroy EOS lobby" : "leave EOS lobby";
    if (!Wait(step, [&] { return lobby_result_ != EOS_RequestInProgress; }, cleanup)) return false;
    // NotFound on leave: the owner closed first and destroyed the lobby, so there is nothing left to leave.
    if (lobby_result_ != EOS_Success && !((ranked_ui_ || casual_duel_ || !lobby_owner_) && lobby_result_ == EOS_NotFound))
      return Fail(step, lobby_result_);
    casual_room_.DetachPlayerMatch();
    menu_host_qos_.clear();
    menu_join_sequence_ = 0;
    previous_lobby_.swap(lobby_id_);
    lobby_id_.clear();
    retiring_peer_ = nullptr;
    tournament_pair_.reset();
    tournament_report_pending_ = false;
    casual_duel_.reset();
    casual_duel_reported_ = false;
    log_ << (lobby_owner_ ? "lobby=destroyed\n" : "lobby=left\n") << std::flush;
    return true;
  }

  bool WaitLobby(const char* step, bool cleanup = false) {
    if (!Wait(step, [&] { return lobby_result_ != EOS_RequestInProgress; }, cleanup)) return false;
    return lobby_result_ == EOS_Success || Fail(step, lobby_result_);
  }

  template <typename Info>
  static void EOS_CALL OnLobbyResult(const Info* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    self.lobby_result_ = info->ResultCode;
    if constexpr (requires { info->LobbyId; }) {
      if (info->ResultCode == EOS_Success && info->LobbyId && self.lobby_id_.empty()) self.lobby_id_ = info->LobbyId;
    }
  }

  static void EOS_CALL OnInvite(const EOS_Lobby_LobbyInviteReceivedCallbackInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (info->LocalUserId != self.local_ || info->TargetUserId != self.invite_peer_ || !info->InviteId ||
        info->InviteId == self.previous_invite_ || !self.invite_id_.empty()) return;
    self.invite_id_ = info->InviteId;
    self.log_ << "invite=received\n" << std::flush;
  }

  bool Pump(const std::string& scenario = {}) {
    const auto local_closed = own_.parent_path() / scenario / "closed";
    const auto remote_closed = peer_.parent_path() / scenario / "closed";
    const IdleWait idle;
    while (!StopRequested()) {
      EOS_Platform_Tick(platform_);
      if (failed_ || (remote_ && !Forward())) return false;
      if (!scenario.empty() && fs::exists(local_closed) && fs::exists(remote_closed)) return true;
      idle.Wait();
    }
    return scenario.empty();
  }

  bool Matches(EOS_ProductUserId peer, const EOS_P2P_SocketId* socket) const {
    return peer == remote_ && socket &&
           std::strncmp(socket->SocketName, socket_id_.SocketName, sizeof(socket_id_.SocketName)) == 0;
  }

  bool Accept() {
    const EOS_P2P_AcceptConnectionOptions options{EOS_P2P_ACCEPTCONNECTION_API_LATEST, local_, remote_, &socket_id_};
    const auto result = EOS_P2P_AcceptConnection(p2p_, &options);
    return result == EOS_Success || Fail("accept EOS P2P", result);
  }

  static void EOS_CALL OnRequest(const EOS_P2P_OnIncomingConnectionRequestInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (self.Matches(info->RemoteUserId, info->SocketId)) {
      if (self.Accept()) self.log_ << "connection=accepted\n" << std::flush;
    } else if (self.joining_owner_ && self.joining_owner_ == info->RemoteUserId && info->SocketId &&
               std::strncmp(info->SocketId->SocketName, self.socket_id_.SocketName, sizeof(self.socket_id_.SocketName)) == 0) {
      self.pending_owner_request_ = true;
    }
  }

  static void EOS_CALL OnEstablished(const EOS_P2P_OnPeerConnectionEstablishedInfo* info) {
    auto& self = *static_cast<EosBridge*>(info->ClientData);
    if (!self.Matches(info->RemoteUserId, info->SocketId)) return;
    if (info->NetworkType == EOS_NCT_DirectConnection || info->NetworkType == EOS_NCT_RelayedConnection) {
      self.route_ = info->NetworkType;
      self.events_.Add("route", info->NetworkType == EOS_NCT_RelayedConnection ? 2 : 1);
      if (info->ConnectionType == EOS_EConnectionEstablishedType::EOS_CET_NewConnection)
        self.log_ << "connection=new\n";
      self.log_ << "route=" << (self.route_ == EOS_NCT_DirectConnection ? "direct" : "relay") << '\n' << std::flush;
    }
  }

  bool Forward() {
    return Forward(udp_, game_port_, kChannel, sent_, received_);
  }

  bool Forward(LocalUdp& udp, uint16_t port, uint8_t eos_channel, uint32_t& sent, uint32_t& received) {
    Packet packet{};
    for (int bytes; (bytes = udp.Read(packet, port)) != 0;) {
      if (bytes < 0) return Fail("read GGPO loopback datagram or EOS size limit", WSAGetLastError());
      if (eos_channel == kMenuGgpoChannel)
        if (const auto gap = ggpo_out_gaps_.Mark(); gap >= 40) events_.Add("out", gap);
      const EOS_P2P_SendPacketOptions send{EOS_P2P_SENDPACKET_API_LATEST, local_, remote_, &socket_id_, eos_channel,
                                          uint32_t(bytes), packet.data(), EOS_FALSE, EOS_PR_UnreliableUnordered, EOS_TRUE};
      const auto result = EOS_P2P_SendPacket(p2p_, &send);
      // The peer closed first (left the match or quit). Datagrams may be lost anyway: drop this one and keep running,
      // so the game ends the match itself and can start another.
      if (result == EOS_NoConnection) {
        if (!std::exchange(peer_gone_, true)) log_ << "connection=lost\n" << std::flush;
        continue;
      }
      if (result != EOS_Success) return Fail("send EOS datagram", result);
      ++sent;
      if (eos_channel == kMenuGgpoChannel) ++route_sent_[route_ == EOS_NCT_RelayedConnection];
    }
    const EOS_P2P_ReceivePacketOptions receive{EOS_P2P_RECEIVEPACKET_API_LATEST, local_, uint32_t(packet.size()), &eos_channel};
    for (;;) {
      EOS_ProductUserId from = nullptr;
      EOS_P2P_SocketId socket{};
      socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
      uint8_t channel = 0;
      uint32_t bytes = 0;
      const auto result = EOS_P2P_ReceivePacket(p2p_, &receive, &from, &socket, &channel, packet.data(), &bytes);
      if (result == EOS_NotFound) return true;
      if (result != EOS_Success) return Fail("receive EOS datagram", result);
      if (!Matches(from, &socket) || channel != eos_channel || bytes == 0 || bytes > packet.size()) continue;
      if (!udp.Send(packet, int(bytes), port)) return Fail("deliver GGPO loopback datagram", WSAGetLastError());
      ++received;
      if (eos_channel == kMenuGgpoChannel) ++route_received_[route_ == EOS_NCT_RelayedConnection];
      if (eos_channel == kMenuGgpoChannel && bytes >= 5) CountGgpoArrival(packet);
    }
  }

  // GGPO's packet header is magic, then a sequence number per packet sent (little endian).
  void CountGgpoArrival(const Packet& packet) {
    if (const auto gap = ggpo_gaps_.Mark(); gap >= 40) events_.Add("in", gap);
    const auto sequence = uint16_t(uint8_t(packet[2]) | uint8_t(packet[3]) << 8);
    const auto ahead = int16_t(uint16_t(sequence - ggpo_expected_));
    if (!ggpo_seen_ || ahead >= 0 || ahead < -1000) {  // a new GGPO session restarts the count
      if (ggpo_seen_ && ahead > 0 && ahead < 1000) ggpo_missing_ += uint32_t(ahead);
      ggpo_expected_ = uint16_t(sequence + 1);
      ggpo_seen_ = true;
    } else {
      ++ggpo_late_;  // arrived after a newer one: it had been counted as missing
      if (ggpo_missing_) --ggpo_missing_;
    }
  }

  GapHistogram loop_gaps_, loop_work_, ggpo_gaps_, ggpo_out_gaps_;
  LinkEvents events_;
  RouterProbe probe_;
  bool menu_started_ = false;
  uint32_t route_sent_[2]{}, route_received_[2]{};  // GGPO datagrams: [0] direct, [1] relay
  uint16_t ggpo_expected_ = 0;
  uint32_t ggpo_missing_ = 0, ggpo_late_ = 0;
  bool ggpo_seen_ = false;
  const fs::path own_, peer_;
  const uint16_t game_port_;
  std::ofstream log_;

  LocalUdp udp_;
  bool initialized_ = false, failed_ = false, published_id_ = false;
  EOS_HPlatform platform_ = nullptr;
  EOS_HP2P p2p_ = nullptr;
  EOS_EpicAccountId epic_account_ = nullptr;
  EOS_EResult device_result_{};
  bool open_ = false;
  EOS_ProductUserId local_ = nullptr, remote_ = nullptr, retiring_peer_ = nullptr;
  EOS_P2P_SocketId socket_id_{};
  EOS_NotificationId request_ = EOS_INVALID_NOTIFICATIONID, established_ = EOS_INVALID_NOTIFICATIONID;
  EOS_ProductUserId joining_owner_ = nullptr;
  bool pending_owner_request_ = false;
  EOS_HLobby lobby_ = nullptr;
  EOS_NotificationId invite_notify_ = EOS_INVALID_NOTIFICATIONID;
  EOS_ProductUserId invite_peer_ = nullptr;
  EOS_EResult lobby_result_ = EOS_Success;
  bool lobby_owner_ = false, casual_ = false, playing_first_ = false;
  std::string lobby_id_, previous_lobby_, invite_id_, previous_invite_;
  std::string casual_bucket_;
  Room offered_room_;
  std::chrono::steady_clock::time_point offered_until_{};
  std::vector<Room> rooms_;
  std::map<std::string, std::pair<std::chrono::steady_clock::time_point, int>> pings_;
  EOS_NotificationId probe_request_ = EOS_INVALID_NOTIFICATIONID;
  std::vector<int> ping_samples_;
  std::chrono::steady_clock::time_point ping_sent_at_{}, ping_pong_at_{}, ping_ggpo_at_{};
  uint32_t ping_ggpo_count_ = 0;
  std::string menu_invite_session_, menu_host_qos_;
  std::string menu_guest_ = "base013";
  unsigned menu_sent_ = 1, menu_received_ = 1;
  ssf2t::online::EosLobbyVoice voice_;
  std::unique_ptr<social::Service> social_;  // the Epic friends, presence and invitations (open sessions only)
  unsigned social_received_ = 1, social_sent_ = 1;
  unsigned chat_requests_ = 1, chat_events_ = 1;
  std::string chat_room_;
  ssf2t::online::LobbyChatRate chat_incoming_rate_, chat_outgoing_rate_;
  std::chrono::steady_clock::time_point next_social_{};
  std::string product_id_;
  bool manage_friends_ = false;
  social::Privacy social_privacy_ = social::Privacy::kFull;
  unsigned menu_mode_received_ = 1, menu_board_asked_ = 1, menu_board_sent_ = 1;
  int secret_supports_ = 0, secret_enabled_ = 0;
  int secret_effective_ = -1;
  bool secret_known_ = false;
  std::string secret_lobby_, secret_published_, secret_peer_;
  std::chrono::steady_clock::time_point secret_next_{};
  bool ranked_ = false, ranked_ui_ = false, menu_ranked_ = false;  // on at all / driven by the game's menu / this lobby
  unsigned ranked_received_ = 1;
  int64_t ranked_elo_ = rk::kStartElo;
  std::string ranked_id_, ranked_leave_;
  std::chrono::steady_clock::time_point ranked_leave_deadline_{};
  bool ranked_in_fight_ = false, ranked_finished_ = false, ranked_done_ = false, ranked_filters_checked_ = false;
  bool ranked_mine_set_ = false, ranked_desync_ = false, ranked_peer_forfeit_ = false, ranked_peer_desync_ = false;
  bool ranked_peer_ok_ = true, peer_record_known_ = false;
  EOS_EResult auth_result_ = EOS_RequestInProgress;
  bool dropped_ = false, self_info_ = false;
  rk::Outcome ranked_mine_ = rk::Outcome::kNone;
  std::optional<rk::Outcome> ranked_peer_outcome_;
  std::optional<rk::Record> ranked_peer_declared_;
  rk::Record my_record_, peer_record_;
  rk::Ledger ledger_;
  fs::path ledger_path_;
  uint32_t ranked_seen_ggpo_ = 0;
  std::chrono::steady_clock::time_point ranked_fight_at_{}, ranked_mine_at_{}, ledger_next_{};
  int64_t menu_join_sequence_ = 0;
  bool menu_invite_shown_ = false;
  LocalUdp menu_ggpo_udp_;
  uint16_t menu_ggpo_port_ = 0;
  bool room_relay_ = false, verified_ = false;
  uint64_t verify_stamp_ = 0;
  uint32_t menu_ggpo_sent_ = 0, menu_ggpo_received_ = 0;
  EOS_ENetworkConnectionType route_ = EOS_NCT_NoConnection;
  tournament::Lobby tournament_;
  ssf2t::online::EosCasualLobby casual_room_;
  ssf2t::online::EosLobbyVoice casual_room_voice_;
  std::optional<ssf2t::online::EosMenuMailbox> casual_voice_mailbox_;
  std::chrono::steady_clock::time_point casual_voice_poll_{};
  std::optional<CasualDuel> casual_duel_;
  std::deque<std::pair<std::string, std::chrono::steady_clock::time_point>> casual_duel_invites_;
  std::chrono::steady_clock::time_point next_casual_duel_invite_{}, casual_duel_deadline_{};
  bool casual_duel_reported_ = false;
  unsigned casual_duel_results_ = 1;
  std::optional<tournament::Pair> tournament_pair_;
  std::deque<std::pair<std::string, std::chrono::steady_clock::time_point>> tournament_invites_;
  std::chrono::steady_clock::time_point next_tournament_invite_{};
  std::chrono::steady_clock::time_point tournament_route_deadline_{};
  EOS_NotificationId tournament_invite_notify_ = EOS_INVALID_NOTIFICATIONID;
  bool menu_tournament_ = false;
  bool tournament_report_pending_ = false;
  int tournament_game_number_ = 0;
  unsigned tournament_results_ = 1;
  EOS_NotificationId member_status_notify_ = EOS_INVALID_NOTIFICATIONID;
  std::string member_end_match_, member_end_reason_;
  bool peer_gone_ = false;
  bool rotation_waiting_ = false, rotation_confirmed_ = false;
  uint32_t rotation_token_ = 0;
  bool rotation_relay_ = false, rotation_drain_ = false, rotation_auto_ = false;
  bool rotation_requires_relay_ = false, rotation_retried_ = false;
  std::chrono::steady_clock::time_point rotation_until_{}, rotation_probe_{}, rotation_fallback_{};

  uint32_t sent_ = 0, received_ = 0;
};

bool SelfTest() {
  LocalUdp game, bridge, unwanted;
  if (!game.Open(0) || !bridge.Open(0) || !unwanted.Open(0)) return false;
  Packet payload{}, received{};
  for (size_t i = 0; i < payload.size(); ++i) payload[i] = char(i & 0xFF);
  const auto read = [&](const LocalUdp& destination, uint16_t source) {
    for (int i = 0; i < 100; ++i) {
      const int bytes = destination.Read(received, source);
      if (bytes != 0) return bytes == int(payload.size()) && received == payload;
      std::this_thread::sleep_for(1ms);
    }
    return false;
  };
  return unwanted.Send(Packet{}, int(payload.size()), bridge.Port()) &&
         game.Send(payload, int(payload.size()), bridge.Port()) && read(bridge, game.Port()) &&
         bridge.Send(received, int(received.size()), game.Port()) && read(game, bridge.Port());
}

uint16_t Port(std::string_view text) {
  unsigned value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} && end == text.data() + text.size() && value <= 65535 ? uint16_t(value) : 0;
}
}  // namespace

[[maybe_unused]] static int BridgeMain(int argc, char** argv) {
#ifdef _WIN32
  WSADATA winsock{};
  if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) return 1;
#endif
  bool ok = false;
  if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
    const auto init = InitializeEos();
    ok = init == EOS_Success && EOS_Shutdown() == EOS_Success && SelfTest();
    std::printf("EOS SDK %s | initialize, shutdown and loopback datagram bridge %s\n", EOS_VERSION_STRING,
                ok ? "passed" : "failed");
  } else if (argc == 2 && std::string_view(argv[1]) == "--timer-test") {
    const IdleWait idle;
    std::printf("Espera da ponte neste PC (3 s cada), modo novo: %s\n", idle.Kind());
    ReportWait("antes: sleep_for(1ms)", [] { std::this_thread::sleep_for(1ms); });
    ReportWait("depois: espera nova", [&] { idle.Wait(); });
    ok = true;
  } else if (argc == 6) {
    const auto bridge = Port(argv[1]);
    const auto game = Port(argv[2]);
    if (bridge && game && bridge != game) ok = EosBridge(argv[3], argv[4], game, argv[5]).Run(bridge);
  }
#ifdef _WIN32
  WSACleanup();
#endif
  return ok ? 0 : 1;
}

#if defined(SSF2T_EOS_GAME_BRIDGE)
static std::wstring NativeEnvironment(const wchar_t* name) {
  const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
  if (!size) return {};
  std::wstring value(size, L'\0');
  const DWORD written = GetEnvironmentVariableW(name, value.data(), size);
  if (!written || written >= size) return {};
  value.resize(written);
  return value;
}

extern "C" __declspec(dllexport) bool Ssf2tEosStart() {
  if (g_native_worker) return false;
  const auto bridge = Port(Env("SSF2T_EOS_NATIVE_PORT"));
  const auto game = Port(Env("SSF2T_EOS_MENU_PORT"));
  const auto bucket = Env("SSF2T_EOS_NATIVE_BUCKET");
  const auto own = NativeEnvironment(L"SSF2T_EOS_MENU_CONTROL");
  const auto peer = NativeEnvironment(L"SSF2T_EOS_NATIVE_PEER");
  if (!bridge || !game || bridge == game || own.empty() || peer.empty() || bucket.empty()) return false;

  g_native_stop.store(false);
  std::promise<bool> startup;
  auto result = startup.get_future();
  try {
    g_native_worker = new std::thread([bridge, game, own = fs::path(own), peer = fs::path(peer), bucket,
                                       startup = std::move(startup)]() mutable {
      WSADATA winsock{};
      if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) return;
      try {
        EosBridge service(own, peer, game, bucket);
        service.SetPlatformStartup(startup);
        service.Run(bridge);
      } catch (...) {
        std::ofstream(LogTarget(own), std::ios::app) << "error=native bridge worker failed\n";
      }
      WSACleanup();
    });
    return result.get();
  } catch (...) {
    return false;
  }
}

extern "C" __declspec(dllexport) void Ssf2tEosStop() {
  if (!g_native_worker) return;
  g_native_stop.store(true);
  g_native_worker->join();
  delete std::exchange(g_native_worker, nullptr);
}

extern "C" __declspec(dllexport) bool Ssf2tEosOverlayAvailable() {
  return g_overlay_available.load();
}

extern "C" __declspec(dllexport) bool Ssf2tEosOverlayCaptured() {
  return g_overlay_captured.load();
}

extern "C" __declspec(dllexport) bool Ssf2tEosShowFriends() {
  if (!g_overlay_available.load()) return false;
  g_overlay_show_requested.store(true);
  return true;
}

extern "C" __declspec(dllexport) bool Ssf2tEosFriendsCaptured() {
  return g_overlay_friends_captured.load();
}

extern "C" __declspec(dllexport) bool Ssf2tEosHideFriends() {
  if (!g_overlay_friends_captured.load()) return false;
  g_overlay_hide_requested.store(true);
  return true;
}
#elif defined(__ANDROID__)
// Runs inside the app process: EOS on Android needs the app's JavaVM, so there is no stand-alone executable.
extern "C" __attribute__((visibility("default"))) int ssf2t_eos_bridge_main(int argc, char** argv) {
  return BridgeMain(argc, argv);
}

// Java hands over "KEY=VALUE" environment lines and the bridge arguments; credentials never live in the APK.
static jint RunFromJava(JNIEnv* env, jobjectArray environment, jobjectArray arguments) {
  const auto strings = [&](jobjectArray list) {
    std::vector<std::string> values;
    for (jsize i = 0, n = list ? env->GetArrayLength(list) : 0; i < n; ++i) {
      const auto item = static_cast<jstring>(env->GetObjectArrayElement(list, i));
      const char* text = env->GetStringUTFChars(item, nullptr);
      values.emplace_back(text);
      env->ReleaseStringUTFChars(item, text);
      env->DeleteLocalRef(item);
    }
    return values;
  };
  for (const auto& line : strings(environment)) {
    const auto split = line.find('=');
    if (split != std::string::npos && split > 0) setenv(line.substr(0, split).c_str(), line.c_str() + split + 1, 1);
  }
  auto values = strings(arguments);
  std::vector<char*> argv{const_cast<char*>("eos-bridge")};
  for (auto& value : values) argv.push_back(value.data());
  return BridgeMain(int(argv.size()), argv.data());
}

// The Dev game APK and the stand-alone EOS test APK each host the bridge through their own Java class.
extern "C" JNIEXPORT jint JNICALL Java_org_ssf2t_hdremix_dev_EosBridgeHost_nativeRun(
    JNIEnv* env, jclass, jobjectArray environment, jobjectArray arguments) {
  return RunFromJava(env, environment, arguments);
}
extern "C" JNIEXPORT jint JNICALL Java_org_ssf2t_hdremix_eostest_EosTestActivity_nativeRun(
    JNIEnv* env, jclass, jobjectArray environment, jobjectArray arguments) {
  return RunFromJava(env, environment, arguments);
}
#else
int main(int argc, char** argv) { return BridgeMain(argc, argv); }
#endif
