#include "save_states/archive.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <fstream>
#include <limits>
#include <system_error>

#include "updater/sha256.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ssf2t::save_states {
namespace {
constexpr std::array<uint8_t, 8> kMagic{'H','D','R','S','T','A','T','E'};
struct Writer {
  std::vector<uint8_t> bytes;
  void U8(uint8_t x) { bytes.push_back(x); }
  void U16(uint16_t x) { U8(uint8_t(x >> 8)); U8(uint8_t(x)); }
  void U32(uint32_t x) { U16(uint16_t(x >> 16)); U16(uint16_t(x)); }
  void U64(uint64_t x) { U32(uint32_t(x >> 32)); U32(uint32_t(x)); }
  void Data(std::span<const uint8_t> x) { bytes.insert(bytes.end(), x.begin(), x.end()); }
};
struct Reader {
  std::span<const uint8_t> bytes;
  size_t at = 0;
  bool good = true;
  uint8_t U8() { if (at == bytes.size()) { good = false; return 0; } return bytes[at++]; }
  uint16_t U16() { const auto a = U8(); return uint16_t((uint16_t(a) << 8) | U8()); }
  uint32_t U32() { const auto a = U16(); return (uint32_t(a) << 16) | U16(); }
  uint64_t U64() { const auto a = U32(); return (uint64_t(a) << 32) | U32(); }
  void Data(std::span<uint8_t> x) { for (auto& byte : x) byte = U8(); }
};
Digest Hash(std::span<const uint8_t> bytes) {
  trg::update::Sha256 hash;
  hash.Update(bytes.data(), bytes.size());
  return hash.Final();
}
bool Valid(const Archive& a) {
  const auto& m = a.metadata;
  if ((m.architecture != Architecture::kX64 && m.architecture != Architecture::kArm64) ||
      uint8_t(m.mode) > uint8_t(Mode::kLocalVersus) || m.style > 1 || m.difficulty > 7 ||
      m.character[0] > 18 || m.character[1] > 18 || m.colour[0] > 10 || m.colour[1] > 10 ||
      m.stage > 15 || m.campaign > 16 || !m.frames || m.frames > kMaxFrames ||
      a.inputs.empty() || a.inputs.size() > m.frames || a.repeats.size() > m.frames ||
      a.asset_barriers.size() > m.frames || a.checkpoints.size() > m.frames) return false;
  uint64_t frames = 0;
  for (const auto& run : a.inputs) { if (!run.frames) return false; frames += run.frames; }
  if (frames != m.frames) return false;
  auto ordered = [frames = m.frames](const auto& list, auto get_frame) {
    uint32_t previous = 0;
    for (const auto& item : list) {
      const auto frame = get_frame(item);
      if (!frame || frame > frames || frame <= previous) return false;
      previous = frame;
    }
    return true;
  };
  return ordered(a.repeats, [](const auto& x) { return x.frame; }) &&
         ordered(a.asset_barriers, [](auto x) { return x; }) &&
         ordered(a.checkpoints, [](const auto& x) { return x.frame; });
}

// A new sibling is fully flushed before replacement; an interruption before
// the rename leaves the previous slot intact. Temporary names are exclusive.
bool WriteAtomic(const std::filesystem::path& destination, std::span<const uint8_t> bytes, std::string& error) {
  static std::atomic<uint64_t> sequence{0};
  std::error_code ec;
  std::filesystem::create_directories(destination.parent_path(), ec);
  if (ec) { error = "Cannot create save-state directory"; return false; }
  std::filesystem::path temp;
  bool ok = false;
#ifdef _WIN32
  HANDLE file = INVALID_HANDLE_VALUE;
  for (unsigned attempt = 0; attempt < 32 && file == INVALID_HANDLE_VALUE; ++attempt) {
    temp = destination;
    temp += ".pending-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++sequence);
    file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) break;
  }
  if (file == INVALID_HANDLE_VALUE) { error = "Cannot create temporary save state"; return false; }
  DWORD written = 0;
  ok = WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr) && written == bytes.size() &&
       FlushFileBuffers(file);
  const bool closed = CloseHandle(file) != 0;
  ok = ok && closed;
  if (ok) ok = MoveFileExW(temp.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  int file = -1;
  for (unsigned attempt = 0; attempt < 32 && file < 0; ++attempt) {
    temp = destination;
    temp += ".pending-" + std::to_string(getpid()) + "-" + std::to_string(++sequence);
    file = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (file < 0 && errno != EEXIST) break;
  }
  if (file < 0) { error = "Cannot create temporary save state"; return false; }
  size_t at = 0;
  while (at < bytes.size()) {
    const ssize_t count = write(file, bytes.data() + at, bytes.size() - at);
    if (count < 0 && errno == EINTR) continue;
    if (count <= 0) break;
    at += size_t(count);
  }
  ok = at == bytes.size() && fsync(file) == 0;
  const bool closed = close(file) == 0;
  ok = ok && closed;
  if (ok) ok = rename(temp.c_str(), destination.c_str()) == 0;
  if (ok) {
    const int directory = open(destination.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directory < 0) ok = false;
    else { ok = fsync(directory) == 0; close(directory); }
  }
#endif
  if (!ok) {
    std::filesystem::remove(temp, ec);
    error = "Cannot commit save state to storage";
  }
  return ok;
}
}  // namespace

std::vector<uint8_t> Encode(const Archive& a, std::string& error) {
  error.clear();
  if (!Valid(a)) { error = "Invalid save-state journal"; return {}; }
  const uint64_t size = 348 + uint64_t(a.inputs.size()) * 8 + uint64_t(a.repeats.size()) * 8 +
                        uint64_t(a.asset_barriers.size()) * 4 + uint64_t(a.checkpoints.size()) * 36 + 32;
  if (size > kMaxFileBytes) { error = "Save-state journal exceeds the size limit"; return {}; }
  Writer w;
  w.bytes.reserve(size_t(size));
  w.Data(kMagic); w.U32(kFormatVersion);
  const auto& m = a.metadata;
  w.U8(uint8_t(m.architecture)); w.U8(uint8_t(m.mode)); w.U8(m.style); w.U8(m.difficulty);
  w.Data(m.character); w.Data(m.colour); w.U8(m.stage); w.U8(m.campaign); w.U16(0);
  w.U32(m.score); w.U64(m.utc_seconds); w.U32(m.frames);
  for (const auto* digest : {&m.implementation, &m.game, &m.configuration, &m.initial_state, &m.final_state}) w.Data(*digest);
  for (auto value : a.random_state) w.U32(value);
  w.U32(uint32_t(a.inputs.size())); w.U32(uint32_t(a.repeats.size()));
  w.U32(uint32_t(a.asset_barriers.size())); w.U32(uint32_t(a.checkpoints.size()));
  for (const auto& x : a.inputs) { w.U32(x.frames); w.U16(x.buttons[0]); w.U16(x.buttons[1]); }
  for (const auto& x : a.repeats) { w.U32(x.frame); w.U16(x.counters[0]); w.U16(x.counters[1]); }
  for (auto frame : a.asset_barriers) w.U32(frame);
  for (const auto& x : a.checkpoints) { w.U32(x.frame); w.Data(x.state); }
  w.Data(Hash(w.bytes));
  return std::move(w.bytes);
}

std::optional<Archive> Decode(std::span<const uint8_t> bytes, std::string& error) {
  error.clear();
  if (bytes.size() < 388 || bytes.size() > kMaxFileBytes) { error = "Invalid save-state size"; return {}; }
  const auto payload = bytes.first(bytes.size() - 32);
  const auto hash = Hash(payload);
  if (!std::equal(hash.begin(), hash.end(), bytes.end() - 32)) { error = "Save-state integrity check failed"; return {}; }
  Reader r{payload};
  for (auto byte : kMagic) if (r.U8() != byte) { error = "Not an Enhanced save state"; return {}; }
  if (r.U32() != kFormatVersion) { error = "Unsupported save-state format"; return {}; }
  Archive a;
  auto& m = a.metadata;
  m.architecture = Architecture(r.U8()); m.mode = Mode(r.U8()); m.style = r.U8(); m.difficulty = r.U8();
  r.Data(m.character); r.Data(m.colour); m.stage = r.U8(); m.campaign = r.U8();
  if (r.U16()) { error = "Unsupported save-state flags"; return {}; }
  m.score = r.U32(); m.utc_seconds = r.U64(); m.frames = r.U32();
  for (auto* digest : {&m.implementation, &m.game, &m.configuration, &m.initial_state, &m.final_state}) r.Data(*digest);
  for (auto& value : a.random_state) value = r.U32();
  const uint32_t inputs = r.U32(), repeats = r.U32(), barriers = r.U32(), checks = r.U32();
  const uint64_t remaining = uint64_t(inputs) * 8 + uint64_t(repeats) * 8 + uint64_t(barriers) * 4 + uint64_t(checks) * 36;
  if (!r.good || !m.frames || m.frames > kMaxFrames || inputs > m.frames || repeats > m.frames ||
      barriers > m.frames || checks > m.frames || remaining != payload.size() - r.at) {
    error = "Invalid save-state record lengths"; return {};
  }
  a.inputs.resize(inputs); a.repeats.resize(repeats); a.asset_barriers.resize(barriers); a.checkpoints.resize(checks);
  for (auto& x : a.inputs) { x.frames = r.U32(); x.buttons = {r.U16(), r.U16()}; }
  for (auto& x : a.repeats) { x.frame = r.U32(); x.counters = {r.U16(), r.U16()}; }
  for (auto& frame : a.asset_barriers) frame = r.U32();
  for (auto& x : a.checkpoints) { x.frame = r.U32(); r.Data(x.state); }
  if (!r.good || !Valid(a)) { error = "Invalid save-state journal"; return {}; }
  return a;
}

bool Compatible(const Metadata& a, const Metadata& b) {
  return a.architecture == b.architecture && a.implementation == b.implementation &&
         a.game == b.game && a.configuration == b.configuration && a.mode == b.mode;
}
std::filesystem::path Store::Path(uint32_t slot) const {
  return slot < kSlotCount ? root_ / ("slot-" + std::to_string(slot) + ".hdrstate") : std::filesystem::path();
}
bool Store::Save(uint32_t slot, const Archive& a, const Context& context, std::string& error) const {
  error.clear();
  if (!Allowed(context)) { error = "Save States are unavailable in this context"; return false; }
  if (slot >= kSlotCount) { error = "Invalid save-state slot"; return false; }
  auto bytes = Encode(a, error);
  return !bytes.empty() && WriteAtomic(Path(slot), bytes, error);
}
std::optional<Archive> Store::Load(uint32_t slot, const Context& context, std::string& error) const {
  error.clear();
  if (!Allowed(context)) { error = "Save States are unavailable in this context"; return {}; }
  if (slot >= kSlotCount) { error = "Invalid save-state slot"; return {}; }
  std::ifstream file(Path(slot), std::ios::binary | std::ios::ate);
  if (!file) { error = "Save-state slot is empty or unreadable"; return {}; }
  const auto size = file.tellg();
  if (size < 0 || uint64_t(size) > kMaxFileBytes) { error = "Invalid save-state size"; return {}; }
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  file.seekg(0); file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()));
  if (!file) { error = "Cannot read save-state slot"; return {}; }
  return Decode(bytes, error);
}
}  // namespace ssf2t::save_states
