// Ed25519 signature verification (RFC 8032) and the SHA-512 it needs, for signed release manifests. Verification only:
// the private key never exists on a player's machine. The arithmetic follows TweetNaCl (public domain).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace trg::update {

std::array<std::uint8_t, 64> Sha512(const std::uint8_t* data, std::size_t size);

bool Ed25519Verify(const std::array<std::uint8_t, 64>& signature, const std::uint8_t* message, std::size_t size,
                   const std::array<std::uint8_t, 32>& public_key);

// Hex text (whitespace around it ignored) of exactly N bytes.
template <std::size_t N>
std::optional<std::array<std::uint8_t, N>> ParseHexBytes(std::string_view text) {
  while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r' || text.front() == '\n'))
    text.remove_prefix(1);
  while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n'))
    text.remove_suffix(1);
  if (text.size() != N * 2) return std::nullopt;
  auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  std::array<std::uint8_t, N> out{};
  for (std::size_t i = 0; i < N; ++i) {
    const int high = nibble(text[2 * i]), low = nibble(text[2 * i + 1]);
    if (high < 0 || low < 0) return std::nullopt;
    out[i] = std::uint8_t(high * 16 + low);
  }
  return out;
}

}  // namespace trg::update
