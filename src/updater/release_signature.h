// Signed release manifests: SHA256SUMS.txt lists every release file's SHA-256, and SHA256SUMS.txt.sig is the Ed25519
// signature of its exact bytes (tools/release/sign_release.py). The updater trusts a download only through a manifest
// signed by the key the build carries.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace trg::update {

inline constexpr char kReleaseSumsName[] = "SHA256SUMS.txt";
inline constexpr char kReleaseSignatureName[] = "SHA256SUMS.txt.sig";

// "<64 hex>  <file name>" per line (the sha256sum format; "*" before the name is accepted). File name -> lowercase hash.
std::optional<std::map<std::string, std::string>> ParseSha256Sums(std::string_view text, std::string* error = nullptr);

// signature_text and public_key_hex are hex (128 and 64 digits).
bool VerifyReleaseManifest(std::string_view sums, std::string_view signature_text, std::string_view public_key_hex,
                           std::string* error = nullptr);

}  // namespace trg::update
