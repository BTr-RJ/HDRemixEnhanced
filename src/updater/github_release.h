#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "updater/version.h"

namespace trg::update {

struct ReleaseAsset {
  std::string name;
  std::string download_url;
  std::string digest;
  std::uint64_t size = 0;

  std::optional<std::string> sha256() const;
};

struct Release {
  std::string tag;
  SemanticVersion version;
  bool draft = false;
  bool prerelease = false;
  std::string html_url;
  std::string name;
  std::string notes;  // the release text, shown as the changelog
  // "netplay-protocol: N" in the release text: the online protocol of that version (-1: not stated).
  int netplay_protocol = -1;
  std::vector<ReleaseAsset> assets;
};

// Release channels. Stable takes only stable releases; Beta also "-beta" and "-rc" pre-releases; Dev any pre-release.
enum class ReleaseChannel { kStable, kBeta, kDev };
std::optional<ReleaseChannel> ReleaseChannelByName(std::string_view name);
int NetplayProtocolFromNotes(std::string_view notes);
const char* ReleaseChannelName(ReleaseChannel channel);

std::optional<Release> ParseRelease(std::string_view json, std::string* error = nullptr);
bool IsInstallableRelease(const Release& release);
bool IsInstallableRelease(const Release& release, ReleaseChannel channel);
// GitHub's release list (/releases): each entry as ParseRelease reads it.
std::optional<std::vector<Release>> ParseReleaseList(std::string_view json, std::string* error = nullptr);
// The newest release the channel accepts, if any.
std::optional<Release> SelectChannelRelease(const std::vector<Release>& releases, ReleaseChannel channel);
const ReleaseAsset* FindAsset(const Release& release, std::string_view name);
std::optional<std::string> ParseSha256Digest(std::string_view digest);
std::optional<std::string> ParseSha256File(std::string_view content);

}  // namespace trg::update
