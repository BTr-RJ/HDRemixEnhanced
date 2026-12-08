#include "trg/download.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "trg/platform.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace trg {
namespace {

bool ValidHeader(const HttpHeader& header) {
  if (header.name.empty()) {
    return false;
  }
  for (const char c : header.name) {
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') {
      return false;
    }
  }
  for (const char c : header.value) {
    if (c == '\r' || c == '\n' || c == '\0') {
      return false;
    }
  }
  return true;
}

bool ValidOptions(const HttpOptions& options) {
  if (options.user_agent.find_first_of("\r\n") != std::string::npos) {
    return false;
  }
  for (const HttpHeader& header : options.headers) {
    if (!ValidHeader(header)) {
      return false;
    }
  }
  return true;
}

constexpr int kMaxRedirects = 5;

bool IsRedirect(long code) {
  return code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
}

// An absolute, scheme-relative or root-relative Location against the address that sent it; "" otherwise.
std::string ResolveLocation(const std::string& base, const std::string& location) {
  if (location.rfind("https://", 0) == 0 || location.rfind("http://", 0) == 0) {
    return location;
  }
  const size_t scheme_end = base.find("://");
  if (scheme_end == std::string::npos) {
    return {};
  }
  if (location.rfind("//", 0) == 0) {
    return base.substr(0, scheme_end + 1) + location;
  }
  if (location.rfind('/', 0) == 0) {
    const size_t path = base.find('/', scheme_end + 3);
    return base.substr(0, path) + location;
  }
  return {};
}

// One request. With follow false a redirect is not taken: its Location is returned in `redirect`.
std::string GetOnce(const std::string& url, std::string& out, Task* task, const HttpOptions& options, bool follow,
                    std::string& redirect);

}  // namespace

std::string HttpGet(const std::string& url, std::string& out, Task* task, const HttpOptions& options) {
  out.clear();
  if (!ValidOptions(options)) {
    return "The request headers are not valid.";
  }
  if (!options.allow_url) {
    std::string unused;
    return GetOnce(url, out, task, options, true, unused);
  }
  std::string current = url;
  for (int hop = 0; hop <= kMaxRedirects; ++hop) {
    if (!options.allow_url(current)) {
      out.clear();
      return "The download address is not allowed.";
    }
    std::string redirect;
    std::string error = GetOnce(current, out, task, options, false, redirect);
    if (!error.empty() || redirect.empty()) {
      return error;
    }
    current = ResolveLocation(current, redirect);
    if (current.empty()) {
      out.clear();
      return "The server sent an invalid redirect.";
    }
  }
  out.clear();
  return "The server redirected too many times.";
}

#if defined(_WIN32)

namespace {

std::wstring Widen(const std::string& text) {
  if (text.empty()) {
    return {};
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0);
  if (length <= 0) {
    return {};
  }
  std::wstring wide(size_t(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), wide.data(), length);
  return wide;
}

std::string Narrow(const std::wstring& text) {
  if (text.empty()) {
    return {};
  }
  const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0, nullptr, nullptr);
  if (length <= 0) {
    return {};
  }
  std::string narrow(size_t(length), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), narrow.data(), length, nullptr, nullptr);
  return narrow;
}

std::string Location(HINTERNET req) {
  DWORD bytes = 0;
  WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &bytes,
                      WINHTTP_NO_HEADER_INDEX);
  if (bytes == 0) {
    return {};
  }
  std::wstring location(bytes / sizeof(wchar_t) + 1, L'\0');
  if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, location.data(), &bytes,
                           WINHTTP_NO_HEADER_INDEX)) {
    return {};
  }
  location.resize(bytes / sizeof(wchar_t));
  return Narrow(location);
}

std::string GetOnce(const std::string& url, std::string& out, Task* task, const HttpOptions& options, bool follow,
                    std::string& redirect) {
  out.clear();
  redirect.clear();
  const std::wstring wurl = Widen(url);
  const std::wstring user_agent = Widen(options.user_agent);
  if (wurl.empty() || user_agent.empty()) {
    return "Not a valid web address.";
  }

  URL_COMPONENTSW parts{};
  parts.dwStructSize = sizeof(parts);
  std::vector<wchar_t> host(wurl.size() + 1);
  std::vector<wchar_t> path(wurl.size() + 1);
  parts.lpszHostName = host.data();
  parts.dwHostNameLength = DWORD(host.size());
  parts.lpszUrlPath = path.data();
  parts.dwUrlPathLength = DWORD(path.size());
  if (!WinHttpCrackUrl(wurl.c_str(), DWORD(wurl.size()), 0, &parts)) {
    return "Not a valid web address.";
  }
  if (parts.nScheme != INTERNET_SCHEME_HTTPS && parts.nScheme != INTERNET_SCHEME_HTTP) {
    return "Only web addresses can be downloaded.";
  }

  std::wstring headers;
  for (const HttpHeader& header : options.headers) {
    headers += Widen(header.name + ": " + header.value + "\r\n");
  }

  HINTERNET session =
      WinHttpOpen(user_agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                  WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) {
    return "Could not start the download.";
  }
  WinHttpSetTimeouts(session, options.connect_timeout_ms, options.connect_timeout_ms, options.receive_timeout_ms,
                     options.receive_timeout_ms);
  std::string error = "Could not reach the server. Check your internet connection and try again.";
  if (HINTERNET conn = WinHttpConnect(session, host.data(), parts.nPort, 0)) {
    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    if (HINTERNET req = WinHttpOpenRequest(conn, L"GET", path.data(), nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, flags)) {
      DWORD redirects =
          follow ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
      WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
      DWORD code = 0;
      DWORD length = sizeof(code);
      if (WinHttpSendRequest(req, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                             DWORD(headers.size()), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
          WinHttpReceiveResponse(req, nullptr) &&
          WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &length,
                              nullptr)) {
        if (!follow && IsRedirect(long(code))) {
          redirect = Location(req);
          error = redirect.empty() ? "The server sent an invalid redirect." : "";
        } else if (code != 200) {
          error = "The server answered " + std::to_string(code) + ".";
        } else {
          DWORD content = 0;
          length = sizeof(content);
          const bool sized = WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                                 nullptr, &content, &length, nullptr) != FALSE;
          error.clear();
          const auto started = std::chrono::steady_clock::now();
          for (DWORD available = 0; WinHttpQueryDataAvailable(req, &available) && available;) {
            if (task && task->cancelled()) {
              error = "Cancelled.";
              break;
            }
            if (options.total_timeout_ms > 0) {
              const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now() - started)
                                       .count();
              if (elapsed > options.total_timeout_ms) {
                error = "The server took too long to answer.";
                break;
              }
            }
            const size_t at = out.size();
            if (options.max_bytes > 0 && at + size_t(available) > size_t(options.max_bytes)) {
              error = "The server sent more data than expected.";
              break;
            }
            out.resize(at + available);
            DWORD read = 0;
            if (!WinHttpReadData(req, out.data() + at, available, &read)) {
              error = "The download was interrupted.";
              out.resize(at);
              break;
            }
            out.resize(at + read);
            if (task) {
              const long long total =
                  options.progress_total > 0 ? options.progress_total
                                             : (sized ? static_cast<long long>(content) : -1);
              task->Progress(static_cast<long long>(out.size()), total);
            }
          }
        }
      }
      WinHttpCloseHandle(req);
    }
    WinHttpCloseHandle(conn);
  }
  WinHttpCloseHandle(session);
  return error;
}

}  // namespace

#else

namespace {

std::string ShellQuote(std::string_view text) {
  std::string quoted = "'";
  for (const char c : text) {
    if (c == '\'') {
      quoted += "'\\''";
    } else {
      quoted += c;
    }
  }
  quoted += '\'';
  return quoted;
}

long long Seconds(int milliseconds) {
  if (milliseconds <= 0) {
    return 0;
  }
  return std::max<long long>(1, (static_cast<long long>(milliseconds) + 999) / 1000);
}

constexpr std::string_view kStatusMarker = "\ntrg-http-status:";

std::string GetOnce(const std::string& url, std::string& out, Task* task, const HttpOptions& options, bool follow,
                    std::string& redirect) {
  out.clear();
  redirect.clear();
  for (const char c : url) {
    if (c == '\'' || c == '"' || c == '\\' || c == '`' || c == '$' || static_cast<unsigned char>(c) < 0x21) {
      return "Not a valid web address.";
    }
  }

  // Without following, curl reports the status and the resolved Location after the body.
  std::string command = follow ? "curl -fsSL --proto-redir =https --connect-timeout "
                               : "curl -sS --proto =https --max-redirs 0 --connect-timeout ";
  command += std::to_string(Seconds(options.connect_timeout_ms));
  if (const long long total = Seconds(options.total_timeout_ms); total > 0) {
    command += " --max-time " + std::to_string(total);
  }
  command += " -A " + ShellQuote(options.user_agent);
  for (const HttpHeader& header : options.headers) {
    command += " -H " + ShellQuote(header.name + ": " + header.value);
  }
  if (!follow) {
    command += " -w " + ShellQuote(std::string(kStatusMarker) + "%{http_code} %{redirect_url}");
  }
  command += " " + ShellQuote(url);

  FILE* pipe = popen(command.c_str(), "r");
  if (!pipe) {
    return "curl is needed to download. Install it with your package manager.";
  }
  std::string error;
  char buffer[1 << 16];
  for (size_t count; (count = fread(buffer, 1, sizeof(buffer), pipe)) > 0;) {
    if (options.max_bytes > 0 && out.size() + count > size_t(options.max_bytes) + (follow ? 0 : 4096)) {
      error = "The server sent more data than expected.";
      break;
    }
    out.append(buffer, count);
    if (task) {
      task->Progress(static_cast<long long>(out.size()),
                     options.progress_total > 0 ? options.progress_total : -1);
      if (task->cancelled()) {
        error = "Cancelled.";
        break;
      }
    }
  }
  const int status = pclose(pipe);
  if (error.empty() && status != 0) {
    error = "The download failed. Check your internet connection and try again.";
  }
  if (!error.empty() || follow) {
    return error;
  }
  const size_t marker = out.rfind(kStatusMarker);
  if (marker == std::string::npos) {
    out.clear();
    return "The download failed. Check your internet connection and try again.";
  }
  const std::string status_line = out.substr(marker + kStatusMarker.size());
  out.resize(marker);
  const size_t space = status_line.find(' ');
  const long code = std::strtol(status_line.substr(0, space).c_str(), nullptr, 10);
  if (IsRedirect(code)) {
    out.clear();
    redirect = space == std::string::npos ? std::string() : status_line.substr(space + 1);
    return redirect.empty() ? "The server sent an invalid redirect." : "";
  }
  if (code != 200) {
    out.clear();
    return "The server answered " + std::to_string(code) + ".";
  }
  if (options.max_bytes > 0 && out.size() > size_t(options.max_bytes)) {
    out.clear();
    return "The server sent more data than expected.";
  }
  return "";
}

}  // namespace

#endif

std::string DownloadFile(Task& task, const std::string& url, const std::string& utf8_path,
                         const HttpOptions& options) {
  std::string data;
  if (std::string error = HttpGet(url, data, &task, options); !error.empty()) {
    return error;
  }
  const std::string part = utf8_path + ".part";
  FILE* file = OpenFile(part, "wb");
  if (!file) {
    return "Cannot write " + utf8_path + ".";
  }
  const bool ok = std::fwrite(data.data(), 1, data.size(), file) == data.size();
  const bool closed = std::fclose(file) == 0;
  if (!ok || !closed || !MoveFileOver(part, utf8_path)) {
    RemoveFile(part);
    return "Cannot write " + utf8_path + ".";
  }
  return "";
}

}  // namespace trg
