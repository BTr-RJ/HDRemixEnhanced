#pragma once

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace ssf2t::online {

inline uint16_t EosMenuPort(std::string_view text) {
  uint16_t port = 0;
  if (text.empty()) return 0;
  const auto end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, port);
  return result.ec == std::errc{} && result.ptr == end ? port : 0;
}

// Each direction has one writer. Publish a new file rather than overwriting a file being read on Windows.
class EosMenuMailbox {
 public:
  explicit EosMenuMailbox(std::filesystem::path directory) : directory_(std::move(directory)) {}

  bool Send(std::string_view kind, std::string_view message, unsigned& sequence) const {
    const auto destination = Path(kind, sequence);
    auto pending = destination;
    pending += ".tmp";
    std::ofstream out(pending, std::ios::binary);
    out.write(message.data(), std::streamsize(message.size()));
    out.close();
    if (!out) return false;
    std::error_code error;
    std::filesystem::rename(pending, destination, error);
    if (error) return false;
    ++sequence;
    return true;
  }

  bool CanSend(std::string_view kind, unsigned sequence, unsigned pending_limit) const {
    if (!pending_limit) return false;
    if (sequence <= pending_limit) return true;
    std::error_code error;
    return !std::filesystem::exists(Path(kind, sequence - pending_limit), error) && !error;
  }

  bool Take(std::string_view kind, std::string& message, unsigned& sequence) const {
    const auto path = Path(kind, sequence);
    std::ifstream input(path, std::ios::binary);
    if (!input || !std::getline(input, message)) return false;
    input.close();
    ++sequence;
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return true;
  }

  bool TakeBytes(std::string_view kind, std::string& message, unsigned& sequence, size_t limit) const {
    const auto path = Path(kind, sequence);
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    message.resize(limit);
    input.read(message.data(), std::streamsize(limit));
    const auto count = input.gcount();
    if (input.bad() || (input && input.peek() != std::char_traits<char>::eof())) message.clear();
    else message.resize(size_t(count));
    input.close();
    ++sequence;
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return true;
  }

 private:
  std::filesystem::path Path(std::string_view kind, unsigned sequence) const {
    return directory_ / (std::string(kind) + '-' + std::to_string(sequence));
  }

  std::filesystem::path directory_;
};

}  // namespace ssf2t::online
