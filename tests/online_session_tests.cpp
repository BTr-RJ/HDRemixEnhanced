// The online session the game prepares by itself: EOS configuration per channel, launcher choices, the environment
// of the game and of the bridge, and the signed-in account. Headless; nothing starts EOS.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

#include "online/online_session.h"
#include "updater/update_paths.h"

namespace {

namespace fs = std::filesystem;
using namespace ssf2t::online;
using trg::update::Utf8Path;

int g_checks = 0;
int g_failures = 0;

void Check(bool ok, const char* what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::printf("FAIL %s\n", what);
  }
}

constexpr char kValid[] =
    R"({"ProductId":"0123456789abcdef0123456789ABCDEF","SandboxId":"p-sandbox_01","DeploymentId":"fedcba9876543210fedcba9876543210",
        "ClientId":"FixtureDistributionClient","ClientSecret":"abc+def/ghi=jkl-mno_pqr.stu"})";

std::map<std::string, std::string> AsMap(const Environment& env) {
  std::map<std::string, std::string> map;
  for (const auto& [name, value] : env) {
    Check(map.emplace(name, value).second, "no variable is set twice");
  }
  return map;
}

void TestConfigParsing() {
  std::string error;
  const auto config = ParseEosClientConfig(kValid, error);
  Check(config.has_value(), "a complete EOS JSON parses");
  if (config) {
    Check(config->product_id == "0123456789abcdef0123456789ABCDEF", "ProductId kept");
    Check(config->sandbox_id == "p-sandbox_01", "SandboxId kept");
    Check(config->client_secret == "abc+def/ghi=jkl-mno_pqr.stu", "ClientSecret kept");
  }
  const std::string with_bom = std::string("\xEF\xBB\xBF") + kValid;
  Check(ParseEosClientConfig(with_bom, error).has_value(), "a UTF-8 BOM is accepted");

  std::string missing = kValid;
  missing.replace(missing.find("ClientSecret"), 12, "ClientSecreX");
  error.clear();
  Check(!ParseEosClientConfig(missing, error).has_value(), "a missing ClientSecret is refused");
  Check(error.find("ClientSecret") != std::string::npos, "the error names the missing field");
  Check(error.find("abc+def") == std::string::npos, "the error repeats no value");

  std::string spaced = kValid;
  spaced.replace(spaced.find("p-sandbox_01"), 12, "p-sandbox 01");
  Check(!ParseEosClientConfig(spaced, error).has_value(), "whitespace inside a value is refused");

  std::string short_product = kValid;
  short_product.replace(short_product.find("0123456789abcdef0123456789ABCDEF"), 32, "0123");
  Check(!ParseEosClientConfig(short_product, error).has_value(), "a ProductId that is not 32 hex digits is refused");
  Check(!ParseEosClientConfig("[]", error).has_value(), "a JSON array is refused");
  Check(!ParseEosClientConfig("not json", error).has_value(), "text that is not JSON is refused");
}

void TestChannels() {
  Check(std::string(EosChannelName(EosChannel::kDev)) == "dev", "dev name");
  Check(std::string(EosChannelName(EosChannel::kBeta)) == "beta", "beta name");
  Check(std::string(EosChannelName(EosChannel::kLive)) == "live", "live name");
  Check(EosChannelByName("live") == EosChannel::kLive, "live by name");
  Check(!EosChannelByName("production").has_value(), "unknown channel refused");
  Check(ExternalEosConfigAllowed(EosChannel::kDev), "Dev accepts an external configuration");
  Check(!ExternalEosConfigAllowed(EosChannel::kBeta), "Beta uses only its built-in configuration");
  Check(!ExternalEosConfigAllowed(EosChannel::kLive), "Live uses only its built-in configuration");
  Check(LobbyBucket(EosChannel::kLive, "0123456789abcdef0123456789") == "SSF2T0123456789abcdef0123",
        "Live bucket: SSF2T and 20 revision characters");
  Check(LobbyBucket(EosChannel::kBeta, "0123456789abcdef0123456789") == "SSF2Tbeta0123456789abcdef0123",
        "Beta bucket names its channel");
  Check(LobbyBucket(EosChannel::kDev, "abc") != LobbyBucket(EosChannel::kBeta, "abc"),
        "Dev and Beta players never meet");
}

void TestExternalConfig() {
  const fs::path folder = fs::temp_directory_path() / "ssf2t-online-session-tests";
  std::error_code ignored;
  fs::remove_all(folder, ignored);
  fs::create_directories(folder);
  std::ofstream(folder / kEosConfigFile) << kValid;
  std::string error;
  // This test binary is a Dev build without a built-in configuration: the user data file is used.
  const auto resolved = ResolveEosClientConfig(folder, error);
  Check(BuildEosChannel() == EosChannel::kDev, "a build without a channel is Dev");
  Check(resolved.has_value(), "Dev reads eos-config.json from the user data folder");
  if (resolved) Check(resolved->source.find(kEosConfigFile) != std::string::npos, "the source names the file");
  fs::remove(folder / kEosConfigFile);
  error.clear();
  Check(!ResolveEosClientConfig(folder, error).has_value(), "no file and no built-in configuration: no online");
  Check(!error.empty(), "and the reason is given");
  fs::remove_all(folder, ignored);
}

void TestChoices() {
  OnlineChoices choices;
  Check(!ValidateOnlineChoices(choices).has_value(), "the defaults are valid");
  Check(choices.profile == "competitive" && choices.route == "auto" && choices.voice, "Competitive, Auto, voice on");
  for (const char* profile : {"competitive", "balanced", "high-latency"}) {
    choices.profile = profile;
    Check(!ValidateOnlineChoices(choices).has_value(), "each connection profile is valid");
  }
  choices.profile = "ultra";
  Check(ValidateOnlineChoices(choices).has_value(), "an unknown profile is refused");
  choices = {};
  for (const char* delay : {"profile", "0", "1", "2"}) {
    choices.input_delay = delay;
    Check(!ValidateOnlineChoices(choices).has_value(), "manual input delays 0 to 2 are valid");
  }
  choices.input_delay = "3";
  Check(ValidateOnlineChoices(choices).has_value(), "input delay 3 belongs to High Latency, not the override");
  choices = {};
  for (const char* route : {"auto", "direct", "relay"}) {
    choices.route = route;
    Check(!ValidateOnlineChoices(choices).has_value(), "Auto, Direct and Relay are valid routes");
  }
  choices.route = "lan";
  Check(ValidateOnlineChoices(choices).has_value(), "an unknown route is refused");
}

void TestEnvironment() {
  std::string error;
  const EosClientConfig config = *ParseEosClientConfig(kValid, error);
  const SessionPaths paths = MakeSessionPaths("user", "20261207-120000");
  Check(paths.eos == fs::path("user") / "online" / "sessions" / "20261207-120000" / "eos", "session control folder");
  Check(paths.account == fs::path("user") / "online" / "account", "the account folder outlives sessions");
  const SessionPorts ports{1001, 1002, 1003, 1004};

  OnlineChoices choices;
  choices.profile = "high-latency";
  choices.route = "relay";
  choices.voice = false;
  auto game = AsMap(GameEnvironment(choices, paths, ports, false, "SSF2Tdevabc"));
  Check(game["SSF2T_EOS_MENU_CONTROL"] == Utf8Path(paths.eos), "the game finds the control folder");
  Check(game["SSF2T_EOS_MENU_PORT"] == "1001" && game["SSF2T_EOS_GGPO_PORT"] == "1003" &&
            game["SSF2T_EOS_GGPO_BRIDGE"] == "1004",
        "the game's ports");
  Check(game["SSF2T_NET_PROFILE"] == "high-latency", "the profile reaches the game");
  Check(!game.count("SSF2T_INPUT_DELAY"), "no delay override unless one is chosen");
  Check(game["SSF2T_EOS_RANKED_UI"] == "1" && game["SSF2T_EOS_TOURNAMENT_UI"] == "1", "Ranked and Tournament menus");
  Check(!game.count("SSF2T_EOS_NATIVE_BRIDGE"), "a separate bridge needs no native variables");
  for (const auto& [name, value] : game) {
    Check(value.find("abc+def") == std::string::npos && name.find("SECRET") == std::string::npos,
          "the game's own variables carry no EOS credential");
  }

  choices = {};
  choices.input_delay = "0";
  game = AsMap(GameEnvironment(choices, paths, ports, true, "SSF2Tdevabc"));
  Check(game["SSF2T_INPUT_DELAY"] == "0", "manual delay 0 reaches the game");
  Check(game["SSF2T_EOS_NATIVE_BRIDGE"] == "1" && game["SSF2T_EOS_NATIVE_BUCKET"] == "SSF2Tdevabc" &&
            game["SSF2T_EOS_NATIVE_PORT"] == "1002" && game["SSF2T_EOS_NATIVE_PEER"] == Utf8Path(paths.peer),
        "the in-game bridge gets its bucket, port and peer folder");

  choices.route = "direct";
  auto bridge = AsMap(BridgeEnvironment(config, choices, paths, ports));
  Check(bridge["SSF2T_EOS_PRODUCT_ID"] == config.product_id && bridge["SSF2T_EOS_CLIENT_SECRET"] == config.client_secret,
        "the bridge gets the client configuration");
  Check(bridge["SSF2T_EOS_LOGIN"] == "epic", "the player's own Epic account, never the Dev Auth Tool");
  Check(!bridge.count("SSF2T_EOS_DEV_AUTH_ADDRESS") && !bridge.count("SSF2T_EOS_DEV_AUTH_CREDENTIAL"),
        "no Dev Auth Tool settings");
  Check(bridge["SSF2T_EOS_SCOPES"].find("manage") == std::string::npos,
        "friends management stays optional and never blocks the sign-in");
  Check(bridge["SSF2T_EOS_ROUTE"] == "direct", "the route reaches the bridge");
  Check(bridge["SSF2T_EOS_VOICE"] == "1", "voice on by default");
  Check(bridge["SSF2T_EOS_ACCOUNT_DIR"] == Utf8Path(paths.account), "the bridge keeps the account between sessions");
  Check(bridge["SSF2T_EOS_RANKED_LEDGER"] == Utf8Path(paths.ledger), "the Ranked ledger stays with the profile");
  Check(bridge["SSF2T_EOS_GUEST"] == "tu023", "online play is TU023");
}

void TestAccount() {
  auto account = ParseSignedInAccount("name=BTr RJ\r\nid=0123456789abcdef0123456789abcdef\r\n");
  Check(account.has_value(), "a written account is read");
  if (account) {
    Check(account->name == "BTr RJ", "display name");
    Check(account->epic_id == "0123456789abcdef0123456789abcdef", "account ID");
  }
  Check(ShortAccountId("0123456789abcdef0123456789abcdef") == "0123...cdef", "the ID is shortened for display");
  Check(!ParseSignedInAccount("name=Nobody\n").has_value(), "no ID, no account");
  account = ParseSignedInAccount("id=00ff\n");
  Check(account && account->name == "Epic account", "an account without a name still shows");

  const fs::path folder = fs::temp_directory_path() / "ssf2t-online-account-tests";
  std::error_code ignored;
  fs::remove_all(folder, ignored);
  fs::create_directories(folder);
  std::ofstream(folder / kAccountFile) << "name=Player\nid=abcdef\n";
  Check(ReadSignedInAccount(folder).has_value(), "the signed-in account is shown");
  Check(!SignOutPending(folder), "no sign-out requested");
  Check(RequestSignOut(folder), "sign-out is requested");
  Check(SignOutPending(folder), "the request waits for the next online start");
  Check(!ReadSignedInAccount(folder).has_value(), "a signed-out account is no longer shown");
  fs::remove_all(folder, ignored);
}

}  // namespace

int main() {
  TestConfigParsing();
  TestChannels();
  TestExternalConfig();
  TestChoices();
  TestEnvironment();
  TestAccount();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
