// Online play without scripts: the game itself prepares an online session (EOS configuration, local ports, the
// bridge to Epic Online Services) from the launcher's choices, the work tools/online.py used to do.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssf2t::online {

// What identifies the product to Epic. Only the client credentials of a client policy with the least privilege
// belong here (they ship inside every client); never a server, admin or Developer Portal credential.
struct EosClientConfig {
  std::string product_id;
  std::string sandbox_id;
  std::string deployment_id;
  std::string client_id;
  std::string client_secret;
};

// Each build talks to exactly one EOS environment, chosen when it is built (SSF2T_EOS_CHANNEL).
enum class EosChannel { kDev, kBeta, kLive };

const char* EosChannelName(EosChannel channel);
std::optional<EosChannel> EosChannelByName(std::string_view name);
EosChannel BuildEosChannel();

// The EOS JSON (ProductId, SandboxId, DeploymentId, ClientId, ClientSecret). On failure error names the first
// problem without repeating any value.
std::optional<EosClientConfig> ParseEosClientConfig(std::string_view json, std::string& error);

// Dev builds accept an external file over the built-in configuration, for development and tests: the path in
// SSF2T_EOS_CONFIG, else eos-config.json in the user data folder. Beta and Live use only what they were built with,
// so a release can never be pointed at another sandbox.
bool ExternalEosConfigAllowed(EosChannel channel);
inline constexpr char kEosConfigEnv[] = "SSF2T_EOS_CONFIG";
inline constexpr char kEosConfigFile[] = "eos-config.json";

struct ResolvedEosConfig {
  EosClientConfig config;
  std::string source;  // "built-in" or the external file
};
std::optional<ResolvedEosConfig> ResolveEosClientConfig(const std::filesystem::path& user_data, std::string& error);

// The launcher's online choices. A profile other than Competitive fixes both peers' delay; the input delay override
// changes this PC only and applies to Competitive, as SSF2T_INPUT_DELAY did.
struct OnlineChoices {
  std::string profile = "competitive";  // competitive | balanced | high-latency
  std::string input_delay = "profile";  // profile | 0 | 1 | 2
  std::string route = "auto";           // auto | direct | relay
  bool voice = true;
};
std::optional<std::string> ValidateOnlineChoices(const OnlineChoices& choices);

struct SessionPorts {
  uint16_t game = 0;         // the game's control socket
  uint16_t bridge = 0;       // where the game reaches the bridge
  uint16_t ggpo = 0;         // the game's GGPO socket
  uint16_t ggpo_bridge = 0;  // where GGPO reaches the bridge
};

struct SessionPaths {
  std::filesystem::path eos;      // this session's control folder (eos.log, menu-auth-ready, stop)
  std::filesystem::path peer;     // the opponent's mirrored markers
  std::filesystem::path account;  // kept between sessions: the signed-in account and a pending sign-out
  std::filesystem::path ledger;   // the player's own Ranked ledger
};

SessionPaths MakeSessionPaths(const std::filesystem::path& user_data, std::string_view session_name);

using Environment = std::vector<std::pair<std::string, std::string>>;

// Lobby bucket: only builds that can play each other meet. The channel keeps Dev, Beta and Live apart even when a
// sandbox is shared by mistake.
std::string LobbyBucket(EosChannel channel, std::string_view revision);

// What the game reads (control folder, ports, menus, connection profile). native_bridge: the bridge runs inside the
// game, started by StartDesktopEos.
Environment GameEnvironment(const OnlineChoices& choices, const SessionPaths& paths, const SessionPorts& ports,
                            bool native_bridge, std::string_view bucket);
// What the bridge reads: the EOS configuration, the Epic account sign-in and the session's routing.
Environment BridgeEnvironment(const EosClientConfig& config, const OnlineChoices& choices, const SessionPaths& paths,
                              const SessionPorts& ports);

// The account the bridge signed in last (written by the bridge to <account>/account.txt).
struct SignedInAccount {
  std::string name;
  std::string epic_id;
};
std::optional<SignedInAccount> ParseSignedInAccount(std::string_view text);
std::optional<SignedInAccount> ReadSignedInAccount(const std::filesystem::path& account_dir);
std::string ShortAccountId(std::string_view epic_id);
// The next online start forgets the stored Epic sign-in and opens the Epic sign-in page.
bool RequestSignOut(const std::filesystem::path& account_dir);
bool SignOutPending(const std::filesystem::path& account_dir);
inline constexpr char kAccountFile[] = "account.txt";
inline constexpr char kSignOutFile[] = "sign-out";

// Started at game start, before graphics (the Epic overlay hooks the swap chain). Does nothing when a tool already
// prepared the session (SSF2T_EOS_MENU_CONTROL set) or online play is off. Returns false with error when online
// play cannot start; the game still runs offline.
bool StartOnlineSession(const std::filesystem::path& user_data, const OnlineChoices& choices, std::string& error);
void StopOnlineSession(bool keep_diagnostics = true);
bool OnlineSessionStarted();
std::filesystem::path OnlineAccountFolder(const std::filesystem::path& user_data);

}  // namespace ssf2t::online
