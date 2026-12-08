// Everything two peers exchange is byte-for-byte the same on every platform: each encoder must reproduce
// tests/wire-vectors.txt exactly and each decoder must read it back, so Windows and Linux agree on one layout.
//
//   ssf2t_wire_parity_tests           compare with tests/wire-vectors.txt
//   ssf2t_wire_parity_tests --print   print the vectors this build produces
//   ssf2t_wire_parity_tests --peer F  compare with the vectors another platform printed into F, and decode them

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "netplay/determinism.h"
#include "netplay/frame_zero.h"
#include "netplay/guest_netplay.h"
#include "netplay/packet.h"
#include "netplay/relay_frame.h"

#ifndef SSF2T_SOURCE_DIR
#error SSF2T_SOURCE_DIR must name the repository root
#endif

using namespace ssf2t::netplay;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool ok, const std::string& what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::printf("  PARITY FAIL: %s\n", what.c_str());
  }
}

using Bytes = std::vector<uint8_t>;

std::string ToHex(const Bytes& bytes) {
  std::string out;
  char two[3];
  for (const uint8_t b : bytes) {
    std::snprintf(two, sizeof two, "%02x", b);
    out += two;
  }
  return out;
}

Bytes FromHex(const std::string& text) {
  Bytes out;
  for (size_t i = 0; i + 1 < text.size(); i += 2) out.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
  return out;
}

Bytes BigEndian(uint64_t value, int bytes) {
  Bytes out;
  for (int i = bytes - 1; i >= 0; --i) out.push_back(uint8_t(value >> (i * 8)));
  return out;
}

Bytes Packet(const Header& header, const Body& body) {
  uint8_t buffer[kMaxPacketSize];
  const size_t n = Encode(header, body, buffer, sizeof buffer);
  return Bytes(buffer, buffer + n);
}

Bytes Pattern(size_t size, uint32_t seed) {
  Bytes out(size);
  uint32_t x = seed;
  for (uint8_t& b : out) {
    x = x * 1664525u + 1013904223u;
    b = uint8_t(x >> 24);
  }
  return out;
}

// The sender side of every vector: what this build puts on the wire.
std::map<std::string, Bytes> Produce() {
  std::map<std::string, Bytes> v;
  const Header header{0x1A2B3C4D, 0x0102, 0x0304, 2};
  v["netplay.hello.tu023"] = Packet(header, Hello{GuestId::kTitleUpdate023, kNetplayBuild, 0xCAFEF00D});
  v["netplay.hello.base013"] = Packet(header, Hello{GuestId::kBase013, kNetplayBuild, 0x01020304});
  HelloAck ack;
  ack.reject = RejectReason::kGuestMismatch;
  ack.joiner_slot = 1;
  ack.input_delay = 2;
  ack.nonce = 0x11223344;
  ack.start_frame = 0x00000100;
  v["netplay.hello_ack"] = Packet(header, ack);
  Input input;
  input.next_wanted = 0x00000040;
  input.first = 0x0000003C;
  input.words = {0x0001, 0x8000, 0x0F0F, 0xFFFF};
  v["netplay.input"] = Packet(header, input);
  v["netplay.checksum"] = Packet(header, Checksum{0x00000E10, 0xDEADBEEF});
  v["netplay.bye.desync"] = Packet(header, Bye{ByeReason::kDesync});
  v["netplay.ready.start"] = Packet(header, Ready{true, true, 0x00000020});
  v["netplay.ready.waiting"] = Packet(header, Ready{true, false, 0});
  StateDigest digest;
  digest.fight = 3;
  for (size_t i = 0; i < kStateRegions; ++i) digest.regions[i] = 0x10000000u * uint32_t(i + 1) + uint32_t(i);
  SetupFields setup;
  setup.mode = 3;
  setup.phase[0] = 1;
  setup.phase[1] = 2;
  setup.phase[2] = 3;
  setup.phase[3] = 4;
  setup.stage = 0x0000000B;
  for (int s = 0; s < 2; ++s) {
    for (size_t b = 0; b < kButtonConfigBytes; ++b) setup.buttons[s][b] = uint8_t(0x10 * (s + 1) + b);
  }
  digest.setup = SetupWords(setup);
  digest.round = 1;
  v["netplay.state_digest"] = Packet(header, digest);
  v["netplay.setup_words"] = [&] {
    Bytes out;
    for (const uint32_t word : digest.setup) {
      const Bytes be = BigEndian(word, 4);
      out.insert(out.end(), be.begin(), be.end());
    }
    return out;
  }();
  StateBlocks blocks;
  blocks.fight = 3;
  blocks.first = 0x0102;
  blocks.hashes = {0xA1A2A3A4, 0xB1B2B3B4, 0xC1C2C3C4};
  blocks.round = 0;
  v["netplay.state_blocks"] = Packet(header, blocks);
  StateBytes bytes;
  bytes.fight = 3;
  bytes.offset = 0x00012300;
  bytes.bytes = {0x00, 0x01, 0xFE, 0xFF, 0x7F, 0x80};
  bytes.round = 1;
  v["netplay.state_bytes"] = Packet(header, bytes);

  const Bytes payload = {'l', 'o', 'b', 'b', 'y'};
  v["relay.data"] = EncodeRelayFrame(0x89ABCDEF, 0x00000007, payload.data(), payload.size());
  const Bytes rollback = Packet(header, Checksum{0x00000E10, 0xDEADBEEF});
  v["relay.rollback"] = EncodeRelayFrame(0x00000001, 0xFFFFFFFF, rollback.data(), rollback.size());

  const Bytes empty;
  const Bytes a = {'a'};
  const Bytes fixed = Pattern(1000, 7);
  v["hash.fnv1a64.empty"] = BigEndian(Fnv1a64(empty.data(), 0), 8);
  v["hash.fnv1a64.a"] = BigEndian(Fnv1a64(a.data(), a.size()), 8);
  v["hash.fnv1a64.pattern"] = BigEndian(Fnv1a64(fixed.data(), fixed.size()), 8);
  v["hash.state_blocks"] = [&] {
    Bytes out;
    for (const uint32_t h : StateBlockHashes(Pattern(kStateBlockBytes * 3 + 17, 11))) {
      const Bytes be = BigEndian(h, 4);
      out.insert(out.end(), be.begin(), be.end());
    }
    return out;
  }();
  v["hash.state_regions"] = [&] {
    Bytes out;
    for (const uint32_t h : StateRegionHashes(Pattern(kSimBlobSize, 13))) {
      const Bytes be = BigEndian(h, 4);
      out.insert(out.end(), be.begin(), be.end());
    }
    return out;
  }();
  return v;
}

std::map<std::string, Bytes> ReadVectors(const std::string& path) {
  std::map<std::string, Bytes> v;
  std::ifstream in(path);
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    std::istringstream fields(line);
    std::string name, hex;
    fields >> name >> hex;
    v[name] = FromHex(hex);
  }
  return v;
}

// Decoders read the recorded bytes, so a peer on another platform is understood whatever this one encodes.
void TestReceiversReadTheRecordedBytes(const std::map<std::string, Bytes>& recorded) {
  const auto get = [&](const char* name) {
    const auto it = recorded.find(name);
    return it == recorded.end() ? Bytes() : it->second;
  };
  {
    const Bytes b = get("netplay.hello.tu023");
    const auto p = Decode(b.data(), b.size());
    const Hello* hello = p ? std::get_if<Hello>(&p->body) : nullptr;
    Check(hello && hello->guest == GuestId::kTitleUpdate023 && hello->nonce == 0xCAFEF00D &&
              p->header.session == 0x1A2B3C4D && p->header.fight == 2,
          "netplay Hello from the recorded bytes decodes to other fields");
  }
  {
    const Bytes b = get("netplay.input");
    const auto p = Decode(b.data(), b.size());
    const Input* in = p ? std::get_if<Input>(&p->body) : nullptr;
    Check(in && in->first == 0x3C && in->next_wanted == 0x40 && in->words == std::vector<uint16_t>{1, 0x8000, 0x0F0F, 0xFFFF},
          "netplay Input words decode differently from the recorded bytes");
  }
  {
    const Bytes b = get("netplay.state_digest");
    const auto p = Decode(b.data(), b.size());
    const StateDigest* d = p ? std::get_if<StateDigest>(&p->body) : nullptr;
    Check(d && d->fight == 3 && d->round == 1 && d->setup.size() == kSetupWordCount && d->regions[6] == 0x70000006,
          "netplay StateDigest (Frame Zero digest and setup words) decodes differently from the recorded bytes");
  }
  for (const char* name : {"netplay.hello.base013", "netplay.hello_ack", "netplay.checksum", "netplay.bye.desync",
                           "netplay.ready.start", "netplay.ready.waiting", "netplay.state_blocks",
                           "netplay.state_bytes"}) {
    const Bytes b = get(name);
    const auto p = Decode(b.data(), b.size());
    Check(p && Packet(p->header, p->body) == b, std::string(name) + " does not decode and re-encode to the same bytes");
  }
  {
    const Bytes b = get("relay.data");
    const auto frame = DecodeRelayFrame(b.data(), b.size());
    Check(frame && frame->token == 0x89ABCDEF && frame->seq == 7 && frame->payload == Bytes{'l', 'o', 'b', 'b', 'y'},
          "relay binary frame decodes differently from the recorded bytes");
    Check(b.size() == kRelayHeaderBytes + 5 && b[0] == 'S' && b[1] == 'R' && b[12] == 0 && b[13] == 5,
          "relay frame header is not \"SR\", version, type, token, seq, big-endian u16 length");
  }
}

// Ground truth that does not come from this code base.
void TestPublishedVectors(const std::map<std::string, Bytes>& produced) {
  Check(produced.at("hash.fnv1a64.empty") == BigEndian(0xcbf29ce484222325ull, 8), "FNV-1a 64 of \"\" is not the published value");
  Check(produced.at("hash.fnv1a64.a") == BigEndian(0xaf63dc4c8601ec8cull, 8), "FNV-1a 64 of \"a\" is not the published value");
}

}  // namespace

int main(int argc, char** argv) {
  const std::map<std::string, Bytes> produced = Produce();
  if (argc > 1 && std::strcmp(argv[1], "--print") == 0) {
    for (const auto& [name, bytes] : produced) std::printf("%s %s\n", name.c_str(), ToHex(bytes).c_str());
    return 0;
  }
  const bool peer = argc > 2 && std::strcmp(argv[1], "--peer") == 0;
  const std::string source = peer ? argv[2] : std::string(SSF2T_SOURCE_DIR) + "/tests/wire-vectors.txt";
  const std::map<std::string, Bytes> recorded = ReadVectors(source);
  Check(!recorded.empty(), source + " is missing or empty");
  for (const auto& [name, bytes] : produced) {
    const auto it = recorded.find(name);
    Check(it != recorded.end(), name + " is produced but not recorded in " + source);
    if (it == recorded.end()) continue;
    Check(!bytes.empty(), name + " encodes to nothing");
    Check(it->second == bytes, name + " encodes to " + ToHex(bytes) + ", not the recorded " + ToHex(it->second));
  }
  for (const auto& [name, bytes] : recorded) {
    Check(produced.contains(name), name + " is recorded in " + source + " but no longer produced");
  }
  TestReceiversReadTheRecordedBytes(recorded);
  TestPublishedVectors(produced);
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures ? 1 : 0;
}
