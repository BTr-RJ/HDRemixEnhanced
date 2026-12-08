#include "updater/release_signature.h"

#include <cctype>

#include "updater/ed25519.h"

namespace trg::update {

std::optional<std::map<std::string, std::string>> ParseSha256Sums(std::string_view text, std::string* error) {
  std::map<std::string, std::string> sums;
  auto fail = [&](const char* what) -> std::optional<std::map<std::string, std::string>> {
    if (error) *error = what;
    return std::nullopt;
  };
  while (!text.empty()) {
    const size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    if (line.size() < 67 || line[64] != ' ' || (line[65] != ' ' && line[65] != '*')) {
      return fail("a line of the release manifest is not \"<sha256>  <file>\"");
    }
    std::string hash(line.substr(0, 64));
    for (char& c : hash) {
      if (!std::isxdigit(static_cast<unsigned char>(c))) return fail("the release manifest has an invalid SHA-256");
      c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    const std::string name(line.substr(66));
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos ||
        name == "." || name == "..") {
      return fail("the release manifest names a file outside the release");
    }
    if (!sums.emplace(name, hash).second) return fail("the release manifest lists a file twice");
  }
  if (sums.empty()) return fail("the release manifest lists no file");
  return sums;
}

bool VerifyReleaseManifest(std::string_view sums, std::string_view signature_text, std::string_view public_key_hex,
                           std::string* error) {
  const auto key = ParseHexBytes<32>(public_key_hex);
  if (!key) {
    if (error) *error = "this build carries no valid update signing key";
    return false;
  }
  const auto signature = ParseHexBytes<64>(signature_text);
  if (!signature) {
    if (error) *error = "the release manifest signature is malformed";
    return false;
  }
  if (!Ed25519Verify(*signature, reinterpret_cast<const std::uint8_t*>(sums.data()), sums.size(), *key)) {
    if (error) *error = "the release manifest is not signed by this game's release key";
    return false;
  }
  return true;
}

}  // namespace trg::update
