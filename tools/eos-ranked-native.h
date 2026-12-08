#pragma once

// Included by the EOS bridge, reusing its SDK initialization and JSON parser.
constexpr char kRankedStatName[] = "SSF2T_DEV_ELO";

std::string PuidText(EOS_ProductUserId user) {
  char value[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
  int32_t size = sizeof(value);
  return EOS_ProductUserId_ToString(user, value, &size) == EOS_Success ? value : "";
}

#ifndef _WIN32
// The local ranked server is a Windows development flow (WinHTTP); it is not offered elsewhere.
std::optional<json::Value> RankedPost(uint16_t, const wchar_t*, std::string&) { return {}; }
#else
std::optional<json::Value> RankedPost(uint16_t port, const wchar_t* path, std::string& payload) {
  struct Handle {
    HINTERNET value;
    ~Handle() { if (value) WinHttpCloseHandle(value); }
  };
  const Handle session{WinHttpOpen(L"SSF2T Ranked Dev", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0)};
  if (!session.value) return {};
  WinHttpSetTimeouts(session.value, 1000, 1000, 1000, 8000);
  const Handle connection{WinHttpConnect(session.value, L"127.0.0.1", port, 0)};
  if (!connection.value) return {};
  const Handle request{WinHttpOpenRequest(connection.value, L"POST", path, nullptr, nullptr, nullptr, 0)};
  DWORD disabled = WINHTTP_DISABLE_REDIRECTS;
  if (!request.value || !WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
      !WinHttpSendRequest(request.value, L"Content-Type: application/json\r\n", DWORD(-1), payload.data(),
                          DWORD(payload.size()), DWORD(payload.size()), 0) ||
      !WinHttpReceiveResponse(request.value, nullptr)) return {};
  std::string text;
  char chunk[1024];
  for (DWORD read = 0; WinHttpReadData(request.value, chunk, sizeof(chunk), &read) && read;) {
    text.append(chunk, read);
    if (text.size() > 8192) return {};
  }
  auto parsed = json::Parse(text);
  if (!parsed || parsed->Find("error")) return {};
  return parsed;
}
#endif

bool RunRankedEosWorker() {
  const auto product = Env("SSF2T_EOS_PRODUCT_ID");
  const auto sandbox = Env("SSF2T_EOS_SANDBOX_ID");
  const auto deployment = Env("SSF2T_EOS_DEPLOYMENT_ID");
  const auto game_client = Env("SSF2T_EOS_RANKED_GAME_CLIENT");
  const auto client = Env("SSF2T_EOS_RANKED_CLIENT_ID");
  const auto secret = Env("SSF2T_EOS_RANKED_CLIENT_SECRET");
  const bool verify_only = Env("SSF2T_EOS_RANKED_VERIFY_ONLY") == "1";
  if (product.empty() || sandbox.empty() || deployment.empty() || game_client.empty() ||
      client.empty() || secret.empty() || (!verify_only && client == game_client) || InitializeEos() != EOS_Success) return false;
  EOS_Logging_SetLogLevel(EOS_LC_ALL_CATEGORIES, EOS_LOG_Off);
  EOS_Platform_Options options{};
  options.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
  options.ProductId = product.c_str();
  options.SandboxId = sandbox.c_str();
  options.DeploymentId = deployment.c_str();
  options.ClientCredentials = {client.c_str(), secret.c_str()};
  options.bIsServer = EOS_TRUE;
  options.Flags = EOS_PF_DISABLE_OVERLAY;
  const auto platform = EOS_Platform_Create(&options);
  if (!platform) {
    EOS_Shutdown();
    return false;
  }
  const auto connect = EOS_Platform_GetConnectInterface(platform);
  const auto stats = EOS_Platform_GetStatsInterface(platform);
  struct Verified {
    const std::string& product;
    const std::string& sandbox;
    const std::string& deployment;
    const std::string& game_client;
    EOS_ProductUserId user;
    EOS_EResult result = EOS_RequestInProgress;
  };
  std::cout << "ready\n" << std::flush;
  for (std::string line; std::getline(std::cin, line);) {
    const auto request = json::Parse(line);
    if (!request) return false;
    const auto user = EOS_ProductUserId_FromString(RequestString(*request, "player").c_str());
    const auto op = RequestString(*request, "op");
    EOS_EResult result = EOS_InvalidParameters;
    const auto wait = [&](const EOS_EResult& status) {
      const auto deadline = std::chrono::steady_clock::now() + 7s;
      while (status == EOS_RequestInProgress && std::chrono::steady_clock::now() < deadline) {
        EOS_Platform_Tick(platform);
        std::this_thread::sleep_for(5ms);
      }
      return status;
    };
    if (EOS_ProductUserId_IsValid(user) && op == "verify") {
      const auto jwt = RequestString(*request, "token");
      const EOS_Connect_IdToken token{EOS_CONNECT_IDTOKEN_API_LATEST, user, jwt.c_str()};
      const EOS_Connect_VerifyIdTokenOptions verify{EOS_CONNECT_VERIFYIDTOKEN_API_LATEST, &token};
      Verified check{product, sandbox, deployment, game_client, user};
      EOS_Connect_VerifyIdToken(connect, &verify, &check, +[](const EOS_Connect_VerifyIdTokenCallbackInfo* data) {
        auto& v = *static_cast<Verified*>(data->ClientData);
        v.result = data->ResultCode;
        if (v.result == EOS_Success && (v.user != data->ProductUserId || !data->ProductId || v.product != data->ProductId ||
            !data->SandboxId || v.sandbox != data->SandboxId || !data->DeploymentId || v.deployment != data->DeploymentId ||
            !data->ClientId || v.game_client != data->ClientId)) v.result = EOS_AccessDenied;
      });
      result = wait(check.result);
    } else if (!verify_only && EOS_ProductUserId_IsValid(user) && op == "publish") {
      const auto* value = request->Find("rating");
      const auto rating = value ? value->AsInt64() : std::nullopt;
      if (rating && *rating >= INT32_MIN && *rating <= INT32_MAX) {
        const EOS_Stats_IngestData data{EOS_STATS_INGESTDATA_API_LATEST, kRankedStatName, int32_t(*rating)};
        const EOS_Stats_IngestStatOptions ingest{EOS_STATS_INGESTSTAT_API_LATEST, nullptr, &data, 1, user};
        EOS_EResult done = EOS_RequestInProgress;
        EOS_Stats_IngestStat(stats, &ingest, &done, +[](const EOS_Stats_IngestStatCompleteCallbackInfo* info) {
          *static_cast<EOS_EResult*>(info->ClientData) = info->ResultCode;
        });
        result = wait(done);
      }
    }
    std::cout << int(result) << '\n' << std::flush;
    // An outstanding callback owns a stack pointer. Exit the worker before ticking it again.
    if (result == EOS_RequestInProgress) return false;
  }
  EOS_Platform_Release(platform);
  EOS_Shutdown();
  return true;
}
