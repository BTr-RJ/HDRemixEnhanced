// HTTPS downloads for launcher pages (shader packs, updates, ...). Windows uses
// WinHTTP; Linux and macOS use the system's curl. Nothing is contacted unless
// the game calls these, so a launcher stays offline until the player asks.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace trg {

class Task;

struct HttpHeader {
  std::string name;
  std::string value;
};

struct HttpOptions {
  std::vector<HttpHeader> headers;
  std::string user_agent = "TRG-Launcher/1.1";
  int connect_timeout_ms = 15000;
  int receive_timeout_ms = 30000;
  // 0 leaves the transfer unlimited; otherwise the whole request is aborted.
  int total_timeout_ms = 0;
  // 0 leaves the size unlimited.
  long long max_bytes = 0;
  // 0 uses the size the server reports; otherwise this is the expected total.
  long long progress_total = 0;
  // When set, redirects are followed one hop at a time and every address, the first included, must pass.
  std::function<bool(const std::string& url)> allow_url;
};

// GETs `url` (following redirects) into `out`. When `task` is given it reports
// progress and stops on Cancel. Returns "" on success, else an error message.
std::string HttpGet(const std::string& url, std::string& out, Task* task = nullptr,
                    const HttpOptions& options = {});

// Downloads `url` to `utf8_path` on a Task, through `<path>.part`.
std::string DownloadFile(Task& task, const std::string& url, const std::string& utf8_path,
                         const HttpOptions& options = {});

}  // namespace trg
