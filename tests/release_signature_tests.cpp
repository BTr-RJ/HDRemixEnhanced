// Signed release manifests: SHA-512 (FIPS 180-4 vectors), Ed25519 (RFC 8032 vector 1 and signatures made by the
// independent Python implementation in tools/release/sign_release.py) and SHA256SUMS.txt parsing.
#include <cstdio>
#include <string>
#include <vector>

#include "updater/ed25519.h"
#include "updater/release_signature.h"

namespace {

using namespace trg::update;

int g_checks = 0;
int g_failures = 0;

void Check(bool ok, const char* what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::printf("FAIL %s\n", what);
  }
}

std::string Hex(const std::array<std::uint8_t, 64>& bytes) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  for (std::uint8_t b : bytes) {
    out += digits[b >> 4];
    out += digits[b & 15];
  }
  return out;
}

std::string Sha512Hex(const std::vector<std::uint8_t>& data) { return Hex(Sha512(data.data(), data.size())); }

void TestSha512() {
  const std::string abc = "abc";
  Check(Sha512Hex({abc.begin(), abc.end()}) ==
            "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f",
        "SHA-512 of abc");
  std::vector<std::uint8_t> counting(200);
  for (size_t i = 0; i < counting.size(); ++i) counting[i] = std::uint8_t(i);
  Check(Sha512Hex(counting) ==
            "986058e9895e2c2ab8f9e8cbdf801db12a44842a56a91d5a4e87b1fc98b293722c4664142e42c3c551ff898646268cd92b84ed230b8c94bed7798d4f27cd7465",
        "SHA-512 over two blocks");
  Check(Sha512Hex(std::vector<std::uint8_t>(112)) ==
            "2be2e788c8a8adeaa9c89a7f78904cacea6e39297d75e0573a73c756234534d6627ab4156b48a6657b29ab8beb73334040ad39ead81446bb09c70704ec707952",
        "SHA-512 when the length spills into a second padding block");
}

void TestEd25519() {
  const auto rfc_key = *ParseHexBytes<32>("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
  const auto rfc_signature = *ParseHexBytes<64>(
      "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
  Check(Ed25519Verify(rfc_signature, nullptr, 0, rfc_key), "RFC 8032 test vector 1 verifies");
  const std::uint8_t x = 'x';
  Check(!Ed25519Verify(rfc_signature, &x, 1, rfc_key), "the RFC signature does not cover another message");
  auto bent = rfc_signature;
  bent[10] ^= 1;
  Check(!Ed25519Verify(bent, nullptr, 0, rfc_key), "a changed R is refused");
  bent = rfc_signature;
  bent[40] ^= 1;
  Check(!Ed25519Verify(bent, nullptr, 0, rfc_key), "a changed S is refused");
  bent = rfc_signature;
  bent[63] |= 0xf0;
  Check(!Ed25519Verify(bent, nullptr, 0, rfc_key), "a non-canonical S is refused");
  Check(!ParseHexBytes<32>("d75a98").has_value(), "a short key is refused");
  Check(!ParseHexBytes<32>("zz5a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a").has_value(),
        "a key that is not hex is refused");
}

constexpr char kSums[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  SSF2THDRemixEnhanced-v1.0.0-windows-x64.zip\n";
constexpr char kPythonKey[] = "03a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b8";
constexpr char kPythonSignature[] =
    "2018d7f6a497dc4fb630841a005ddf79814f3dbea39d49bba21e13a4866cfc3e8b8a55ff7a7ca3fc5f9985db1a86e62261ca6ee82a74beae2158b03a3e04e600\n";

void TestManifest() {
  std::string error;
  Check(VerifyReleaseManifest(kSums, kPythonSignature, kPythonKey, &error), "a manifest signed by sign_release.py");
  std::string changed = kSums;
  changed[0] = '1';
  Check(!VerifyReleaseManifest(changed, kPythonSignature, kPythonKey, &error), "a changed manifest is refused");
  Check(error.find("not signed") != std::string::npos, "and the error says so");
  Check(!VerifyReleaseManifest(kSums, kPythonSignature, "", &error), "no key in the build: nothing is trusted");
  Check(!VerifyReleaseManifest(kSums, "abcd", kPythonKey, &error), "a truncated signature is refused");
  Check(!VerifyReleaseManifest(kSums, kPythonSignature,
                               "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", &error),
        "another key's manifest is refused");

  auto sums = ParseSha256Sums(std::string(kSums) + "ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef0123456789 *SHA256SUMS-extra.json\r\n");
  Check(sums.has_value() && sums->size() == 2, "two entries, CRLF and binary marker accepted");
  if (sums) {
    Check(sums->at("SSF2THDRemixEnhanced-v1.0.0-windows-x64.zip").size() == 64, "hash of the package");
    Check(sums->at("SHA256SUMS-extra.json").substr(0, 6) == "abcdef", "hashes are lowercased");
  }
  Check(!ParseSha256Sums("").has_value(), "an empty manifest is refused");
  Check(!ParseSha256Sums("0123  file\n").has_value(), "a short hash is refused");
  Check(!ParseSha256Sums(std::string(64, 'a') + "  ../escape.zip\n").has_value(), "a path outside is refused");
  Check(!ParseSha256Sums(std::string(64, 'a') + "  a.zip\n" + std::string(64, 'b') + "  a.zip\n").has_value(),
        "a file listed twice is refused");
}

}  // namespace

int main() {
  TestSha512();
  TestEd25519();
  TestManifest();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
