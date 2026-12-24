#include "updater/update_platform.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif

#include "updater/sha256.h"
#include "updater/update_paths.h"

namespace trg::update {

unsigned long CurrentProcessId() {
#if defined(_WIN32)
  return GetCurrentProcessId();
#else
  return static_cast<unsigned long>(getpid());
#endif
}

#if defined(_WIN32)

std::vector<std::string> CurrentProcessArguments() {
  int count = 0;
  wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
  if (!arguments) {
    return {};
  }
  std::vector<std::string> result;
  for (int i = 1; i < count; ++i) {
    const int length = WideCharToMultiByte(CP_UTF8, 0, arguments[i], -1, nullptr, 0, nullptr, nullptr);
    if (length <= 1) {
      result.emplace_back();
      continue;
    }
    std::string text(size_t(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, arguments[i], -1, text.data(), length, nullptr, nullptr);
    text.resize(size_t(length - 1));
    result.push_back(std::move(text));
  }
  LocalFree(arguments);
  return result;
}

std::filesystem::path CurrentExecutablePath() {
  std::vector<wchar_t> buffer(1024);
  for (;;) {
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), DWORD(buffer.size()));
    if (length == 0) {
      return {};
    }
    if (length < buffer.size()) {
      return std::filesystem::path(std::wstring(buffer.data(), length));
    }
    buffer.resize(buffer.size() * 2);
  }
}

bool HasOriginalAppImage(std::filesystem::path&) {
  return false;
}

namespace {

bool IsUpdateTestVariable(const wchar_t* entry) {
  const wchar_t* equals = std::wcschr(entry, L'=');
  if (!equals) {
    return false;
  }
  const int length = static_cast<int>(equals - entry);
  static constexpr const wchar_t* kNames[] = {
      L"SSF2T_UPDATE_TEST", L"SSF2T_UPDATE_TEST_CURRENT_VERSION", L"SSF2T_UPDATE_TEST_RELEASE_JSON",
      L"SSF2T_UPDATE_TEST_ASSET_SHA256"};
  for (const wchar_t* name : kNames) {
    if (CompareStringOrdinal(entry, length, name, static_cast<int>(std::wcslen(name)), TRUE) == CSTR_EQUAL) {
      return true;
    }
  }
  return false;
}

std::vector<wchar_t> FilteredEnvironment() {
  std::vector<wchar_t> result;
  LPWCH block = GetEnvironmentStringsW();
  if (!block) {
    return result;
  }
  for (const wchar_t* entry = block; *entry; entry += std::wcslen(entry) + 1) {
    if (IsUpdateTestVariable(entry)) {
      continue;
    }
    result.insert(result.end(), entry, entry + std::wcslen(entry) + 1);
  }
  FreeEnvironmentStringsW(block);
  result.push_back(L'\0');
  return result;
}

std::wstring WindowsCommandLine(const std::filesystem::path& executable, const std::vector<std::string>& arguments) {
  const auto quote = [](const std::wstring& argument) {
    if (argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
      return argument;
    }
    std::wstring quoted = L"\"";
    size_t backslashes = 0;
    for (const wchar_t c : argument) {
      if (c == L'\\') {
        ++backslashes;
      } else if (c == L'"') {
        quoted.append(backslashes * 2 + 1, L'\\');
        quoted += L'"';
        backslashes = 0;
      } else {
        quoted.append(backslashes, L'\\');
        backslashes = 0;
        quoted += c;
      }
    }
    quoted.append(backslashes * 2, L'\\');
    quoted += L'"';
    return quoted;
  };

  std::wstring command_line = quote(executable.wstring());
  for (const std::string& argument : arguments) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, argument.c_str(), int(argument.size()), nullptr, 0);
    std::wstring wide(size_t(std::max(length, 0)), L'\0');
    if (length > 0) {
      MultiByteToWideChar(CP_UTF8, 0, argument.c_str(), int(argument.size()), wide.data(), length);
    }
    command_line += L' ';
    command_line += wide.empty() ? L"\"\"" : quote(wide);
  }
  return command_line;
}

}  // namespace

bool LaunchApplication(const std::filesystem::path& executable, const std::vector<std::string>& arguments,
                       const std::filesystem::path& working_directory, std::string& error,
                       bool clear_update_test_environment) {
  std::wstring command_line = WindowsCommandLine(executable, arguments);

  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  std::vector<wchar_t> environment;
  DWORD creation_flags = 0;
  LPVOID environment_block = nullptr;
  if (clear_update_test_environment) {
    environment = FilteredEnvironment();
    if (environment.empty()) {
      error = "Could not prepare the program environment.";
      return false;
    }
    environment_block = environment.data();
    creation_flags |= CREATE_UNICODE_ENVIRONMENT;
  }
  if (!CreateProcessW(executable.c_str(), command_line.data(), nullptr, nullptr, FALSE, creation_flags,
                      environment_block, working_directory.c_str(), &startup, &process)) {
    error = "Could not start the program (" + std::to_string(GetLastError()) + ").";
    return false;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
}

static bool RunWindowsBuild(const std::filesystem::path& kit, const std::filesystem::path& data,
                            const std::filesystem::path& destination, const std::filesystem::path& log,
                            const std::filesystem::path& game, const std::filesystem::path& title_update,
                            const std::string& version, const std::function<bool()>& cancelled,
                            const std::function<void(float)>& progress,
                            const std::function<void(std::string_view)>& output_line, std::string& error) {
  wchar_t system_dir[MAX_PATH]{};
  const UINT length = GetSystemDirectoryW(system_dir, MAX_PATH);
  if (!length || length >= MAX_PATH) {
    error = "Could not locate Windows PowerShell.";
    return false;
  }
  const auto shell = std::filesystem::path(system_dir) / L"WindowsPowerShell/v1.0/powershell.exe";
  std::vector<std::string> arguments = {
      "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", Utf8Path(kit / "build-local.ps1"),
      "-DataRoot", Utf8Path(data), "-ExpectedVersion", version};
  if (!destination.empty()) {
    arguments.insert(arguments.end(), {"-StageDirectory", Utf8Path(destination)});
  } else {
    arguments.push_back("-AllowToolInstall");
    if (!game.empty()) arguments.insert(arguments.end(), {"-GamePackage", Utf8Path(game)});
    if (!title_update.empty()) arguments.insert(arguments.end(), {"-TitleUpdate", Utf8Path(title_update)});
  }
  std::wstring command_line = WindowsCommandLine(shell, arguments);
  SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
  const bool quiet = std::getenv("HDREMIX_NO_LOG_FILES") != nullptr;
  HANDLE output = CreateFileW(quiet ? L"NUL" : log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                              quiet ? OPEN_EXISTING : CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
  HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  bool ok = output != INVALID_HANDLE_VALUE && input != INVALID_HANDLE_VALUE && job &&
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
  PROCESS_INFORMATION process{};
  if (ok) {
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = output;
    startup.hStdError = output;
    ok = CreateProcessW(shell.c_str(), command_line.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, kit.c_str(), &startup, &process) != FALSE;
    if (ok && !AssignProcessToJobObject(job, process.hProcess)) {
      TerminateProcess(process.hProcess, 1);
      ok = false;
    }
  }
  if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
  if (output != INVALID_HANDLE_VALUE) CloseHandle(output);
  if (!ok) {
    if (process.hThread) CloseHandle(process.hThread);
    if (process.hProcess) CloseHandle(process.hProcess);
    if (job) CloseHandle(job);
    error = "Could not start the local compilation worker.";
    return false;
  }
  const bool resumed = ResumeThread(process.hThread) != DWORD(-1);
  CloseHandle(process.hThread);
  std::uintmax_t position = 0;
  std::string last_error;
  const auto read_progress = [&] {
    if (quiet) return;
    std::ifstream log_stream(log);
    log_stream.seekg(std::streamoff(position));
    std::string line;
    while (std::getline(log_stream, line) && !log_stream.eof()) {
      position = std::uintmax_t(log_stream.tellg());
      if (output_line) output_line(line);
      if (line.starts_with("progress ") && line.size() >= 14 && line[10] == '.') {
        const float whole = line[9] == '1' ? 1.0f : 0.0f;
        const std::string digits = line.substr(11, 3);
        if (digits.find_first_not_of("0123456789") == std::string::npos) {
          if (progress) progress(std::min(1.0f, whole + float(std::stoi(digits)) / 1000.0f));
        }
      } else if (!line.empty()) {
        last_error = std::move(line);
      }
    }
  };
  DWORD status = resumed ? WaitForSingleObject(process.hProcess, 200) : WAIT_FAILED;
  while (status == WAIT_TIMEOUT && !cancelled()) {
    read_progress();
    status = WaitForSingleObject(process.hProcess, 200);
  }
  if (status != WAIT_OBJECT_0) {
    TerminateJobObject(job, 1);
    WaitForSingleObject(process.hProcess, 5000);
  }
  DWORD exit_code = 1;
  GetExitCodeProcess(process.hProcess, &exit_code);
  CloseHandle(process.hProcess);
  CloseHandle(job);
  read_progress();
  if (status == WAIT_OBJECT_0 && exit_code == 0) return true;
  error = cancelled() ? "Local compilation cancelled." : "Local compilation failed.";
  if (!last_error.empty() && !cancelled()) error += " " + last_error.substr(0, 240);
  return false;
}

bool BuildVerifiedSourceKit(const std::filesystem::path& kit, const std::filesystem::path& data,
                            const std::filesystem::path& destination, const std::string& version,
                            const std::function<bool()>& cancelled, const std::function<void(float)>& progress,
                            std::string& error) {
  return RunWindowsBuild(kit, data, destination, destination.parent_path() / "local-build.log", {}, {},
                         version, cancelled, progress, {}, error);
}

bool PrepareLocalRuntime(const std::filesystem::path& kit, const std::filesystem::path& data,
                         const std::filesystem::path& game, const std::filesystem::path& title_update,
                         const std::filesystem::path& log, const std::string& version,
                         const std::function<bool()>& cancelled,
                         const std::function<void(std::string_view)>& output, std::string& error) {
  return RunWindowsBuild(kit, data, {}, log, game, title_update, version, cancelled, {}, output, error);
}

bool LaunchUpdateHelper(const std::filesystem::path& helper, const std::filesystem::path& job_file,
                        std::string& error) {
  if (!IsRegularFile(helper) || !IsRegularFile(job_file)) {
    error = "The update helper is missing from this installation.";
    return false;
  }
  return LaunchApplication(helper, {"--job", Utf8Path(job_file)}, job_file.parent_path(), error);
}

bool WaitForProcess(unsigned long pid, int timeout_ms, std::string& error) {
  HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid));
  if (!process) {
    if (GetLastError() == ERROR_INVALID_PARAMETER) {
      return true;
    }
    error = "The launcher process could not be opened.";
    return false;
  }
  const DWORD result = WaitForSingleObject(process, DWORD(timeout_ms));
  CloseHandle(process);
  if (result == WAIT_OBJECT_0) {
    return true;
  }
  error = result == WAIT_TIMEOUT ? "The launcher did not exit in time." : "Waiting for the launcher failed.";
  return false;
}

bool StartInterruptedUpdateRecovery(const std::filesystem::path& install_dir,
                                    const std::filesystem::path& restart_executable, std::string& error) {
  const std::filesystem::path helper = install_dir / "trg-updater.exe";
  if (!IsRegularFile(helper)) {
    error = "The update helper is missing from this installation.";
    return false;
  }
  std::error_code ec;
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path(ec) / ("trg-update-recover-" + std::to_string(CurrentProcessId()));
  std::filesystem::create_directories(folder, ec);
  std::filesystem::copy_file(helper, folder / "trg-updater.exe", std::filesystem::copy_options::overwrite_existing, ec);
  if (ec) {
    error = "The update helper could not be prepared.";
    return false;
  }
  return LaunchApplication(folder / "trg-updater.exe",
                           {"--recover", Utf8Path(install_dir), "--restart", Utf8Path(restart_executable), "--parent",
                            std::to_string(CurrentProcessId())},
                           folder, error);
}

bool ProcessRunning(unsigned long pid) {
  HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(pid));
  if (!process) return GetLastError() == ERROR_ACCESS_DENIED;
  DWORD code = 0;
  const bool running = GetExitCodeProcess(process, &code) && code == STILL_ACTIVE;
  CloseHandle(process);
  return running;
}

bool ApplyAppImageUpdate(const std::filesystem::path&, const std::filesystem::path&,
                         const std::vector<std::string>&, std::string& error) {
  error = "Automatic updates are only available in the Linux AppImage build.";
  return false;
}

#else

std::vector<std::string> CurrentProcessArguments() {
  std::vector<std::string> result;
  FILE* file = std::fopen("/proc/self/cmdline", "rb");
  if (!file) {
    return result;
  }
  std::vector<char> data;
  char buffer[4096];
  for (size_t count; (count = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) {
    data.insert(data.end(), buffer, buffer + count);
  }
  std::fclose(file);
  size_t start = 0;
  bool first = true;
  for (size_t i = 0; i <= data.size(); ++i) {
    if (i == data.size() || data[i] == '\0') {
      if (!first) {
        result.emplace_back(data.data() + start, i - start);
      }
      first = false;
      start = i + 1;
    }
  }
  return result;
}

std::filesystem::path CurrentExecutablePath() {
  std::vector<char> buffer(1024);
  for (;;) {
    const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size());
    if (length <= 0) {
      return {};
    }
    if (size_t(length) < buffer.size()) {
      return std::filesystem::path(std::string(buffer.data(), size_t(length)));
    }
    buffer.resize(buffer.size() * 2);
  }
}

bool HasOriginalAppImage(std::filesystem::path& path) {
  const char* appimage = std::getenv("APPIMAGE");
  const char* appdir = std::getenv("APPDIR");
  if (!appimage || !*appimage || !appdir || !*appdir) {
    return false;
  }
  const std::filesystem::path candidate(appimage);
  if (!IsRunningAppImage(candidate, appdir, CurrentExecutablePath())) {
    return false;
  }
  std::error_code ec;
  path = std::filesystem::weakly_canonical(candidate, ec);
  return !ec;
}

static bool RunLinuxBuild(std::vector<std::string> arguments, const std::filesystem::path& destination,
                          const std::filesystem::path& log, const std::function<bool()>& cancelled,
                          const std::function<void(float)>& progress,
                          const std::function<void(std::string_view)>& output_line, std::string& error) {
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  argv.push_back(nullptr);
  std::vector<char*> env;
  for (auto entry = environ; *entry; ++entry) {
    const std::string_view text(*entry);
    const auto name = text.substr(0, text.find('='));
    if (destination.empty() || (name != "APPIMAGE" && name != "APPDIR" && name != "OWD" &&
        name != "LD_LIBRARY_PATH" && name != "HDREMIX_TOOLCHAIN_ARCHIVE")) {
      env.push_back(*entry);
    }
  }
  env.push_back(nullptr);
  posix_spawn_file_actions_t actions;
  posix_spawnattr_t attributes;
  posix_spawn_file_actions_init(&actions);
  posix_spawnattr_init(&attributes);
  posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
  const bool quiet = std::getenv("HDREMIX_NO_LOG_FILES") != nullptr;
  posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, quiet ? "/dev/null" : log.c_str(),
                                  quiet ? O_WRONLY : O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
  posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
  posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
  posix_spawnattr_setpgroup(&attributes, 0);
  pid_t worker = 0;
  const int started = posix_spawn(&worker, argv.front(), &actions, &attributes, argv.data(), env.data());
  posix_spawnattr_destroy(&attributes);
  posix_spawn_file_actions_destroy(&actions);
  if (started != 0) {
    error = "Could not start the local compilation worker.";
    return false;
  }

  std::streamoff position = 0;
  std::string last_error;
  const auto read_progress = [&] {
    if (quiet) return;
    std::ifstream stream(log);
    stream.seekg(position);
    std::string line;
    while (std::getline(stream, line) && !stream.eof()) {
      position = stream.tellg();
      if (output_line) output_line(line);
      if (line.starts_with("progress ")) {
        char* end;
        const float fraction = std::strtof(line.c_str() + 9, &end);
        if (*end == ' ' && fraction >= 0 && fraction <= 1 && progress) progress(fraction);
      } else if (!line.empty()) {
        last_error = std::move(line);
      }
    }
  };
  int status = 0;
  pid_t finished = 0;
  while ((finished = waitpid(worker, &status, WNOHANG)) == 0 || (finished < 0 && errno == EINTR)) {
    read_progress();
    if (cancelled()) {
      kill(-worker, SIGKILL);
      while (waitpid(worker, &status, 0) < 0 && errno == EINTR) {}
      error = "Local compilation cancelled.";
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
  }
  read_progress();
  if (finished == worker && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
      (destination.empty() || IsRegularFile(destination))) return true;
  error = "Local compilation failed.";
  if (!last_error.empty()) error += " " + last_error.substr(0, 240);
  return false;
}

bool BuildVerifiedSourceAppImage(const std::filesystem::path& kit, const std::filesystem::path& data,
                                 const std::filesystem::path& destination, const std::string& version,
                                 const std::function<bool()>& cancelled, const std::function<void(float)>& progress,
                                 std::string& error) {
  if (chmod(kit.c_str(), S_IRUSR | S_IWUSR | S_IXUSR) != 0) {
    error = "Could not make the verified source kit executable.";
    return false;
  }
  return RunLinuxBuild({kit.string(), "--appimage-extract-and-run", "--prepare", "--install=" + data.string(),
                        "--stage=" + destination.string(), "--expected-version=" + version},
                       destination, destination.parent_path() / "local-build.log", cancelled, progress, {}, error);
}

bool PrepareLocalRuntime(const std::filesystem::path& kit, const std::filesystem::path& data,
                         const std::filesystem::path& game, const std::filesystem::path& title_update,
                         const std::filesystem::path& log, const std::string& version,
                         const std::function<bool()>& cancelled,
                         const std::function<void(std::string_view)>& output, std::string& error) {
  std::vector<std::string> args = {"/bin/bash", (kit / "build-local-linux.sh").string(),
                                  "--install=" + data.string(), "--expected-version=" + version};
  if (!game.empty()) args.push_back("--game=" + game.string());
  if (!title_update.empty()) args.push_back("--title-update=" + title_update.string());
  return RunLinuxBuild(std::move(args), {}, log, cancelled, {}, output, error);
}

bool LaunchApplication(const std::filesystem::path& executable, const std::vector<std::string>& arguments,
                       const std::filesystem::path&, std::string& error, bool clear_update_test_environment) {
  std::vector<std::string> storage;
  storage.reserve(arguments.size() + 1);
  storage.push_back(Utf8Path(executable));
  storage.insert(storage.end(), arguments.begin(), arguments.end());
  std::vector<char*> argv;
  argv.reserve(storage.size() + 1);
  for (std::string& argument : storage) {
    argv.push_back(argument.data());
  }
  argv.push_back(nullptr);
  std::vector<std::string> environment;
  std::vector<char*> envp;
  char** child_environment = environ;
  if (clear_update_test_environment) {
    for (char** entry = environ; entry && *entry; ++entry) {
      const std::string_view text(*entry);
      const size_t equals = text.find('=');
      const std::string_view name = text.substr(0, equals);
      if (name == "SSF2T_UPDATE_TEST" || name == "SSF2T_UPDATE_TEST_CURRENT_VERSION" ||
          name == "SSF2T_UPDATE_TEST_RELEASE_JSON" || name == "SSF2T_UPDATE_TEST_ASSET_SHA256") {
        continue;
      }
      environment.emplace_back(text);
    }
    envp.reserve(environment.size() + 1);
    for (std::string& entry : environment) {
      envp.push_back(entry.data());
    }
    envp.push_back(nullptr);
    child_environment = envp.data();
  }
  pid_t pid = 0;
  const int result = posix_spawn(&pid, storage.front().c_str(), nullptr, nullptr, argv.data(), child_environment);
  if (result != 0) {
    error = "Could not start the program (" + std::to_string(result) + ").";
    return false;
  }
  return true;
}

bool LaunchUpdateHelper(const std::filesystem::path&, const std::filesystem::path&, std::string& error) {
  error = "The update helper is only used on Windows.";
  return false;
}

bool WaitForProcess(unsigned long pid, int timeout_ms, std::string& error) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    if (kill(pid_t(pid), 0) != 0 && errno == ESRCH) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  error = "The launcher did not exit in time.";
  return false;
}

bool ProcessRunning(unsigned long pid) { return kill(pid_t(pid), 0) == 0 || errno == EPERM; }

bool StartInterruptedUpdateRecovery(const std::filesystem::path&, const std::filesystem::path&, std::string& error) {
  error = "The AppImage is replaced in one step; there is nothing to recover.";
  return false;
}

bool ApplyAppImageUpdate(const std::filesystem::path& downloaded, const std::filesystem::path& appimage,
                         const std::vector<std::string>& arguments, std::string& error) {
  error.clear();
  if (!IsRegularFile(downloaded) || !IsRegularFile(appimage)) {
    error = "The downloaded AppImage or the installed AppImage is missing.";
    return false;
  }
  if (downloaded == appimage) {
    error = "The update was downloaded over the installed AppImage.";
    return false;
  }

  std::error_code ec;
  std::filesystem::path temporary;
  std::filesystem::path backup;
  bool found = false;
  for (int attempt = 0; attempt < 100; ++attempt) {
    const std::string suffix =
        ".trg-update-" + std::to_string(CurrentProcessId()) + "-" + std::to_string(attempt);
    temporary = appimage;
    temporary += suffix + ".tmp";
    backup = appimage;
    backup += suffix + ".backup";
    if (!std::filesystem::exists(temporary, ec) && !ec && !std::filesystem::exists(backup, ec) && !ec) {
      found = true;
      break;
    }
    ec.clear();
  }
  if (!found) {
    error = "Cannot find a free temporary name next to the installed AppImage.";
    return false;
  }

  std::filesystem::copy_file(downloaded, temporary, std::filesystem::copy_options::overwrite_existing, ec);
  if (ec) {
    error = "Cannot write the updated AppImage next to the installed one.";
    return false;
  }

  struct stat status {};
  if (stat(appimage.c_str(), &status) != 0) {
    std::filesystem::remove(temporary, ec);
    error = "Cannot read the installed AppImage.";
    return false;
  }
  if (chmod(temporary.c_str(), status.st_mode | S_IXUSR | S_IXGRP | S_IXOTH) != 0) {
    std::filesystem::remove(temporary, ec);
    error = "Cannot make the updated AppImage executable.";
    return false;
  }
  if (const int descriptor = open(temporary.c_str(), O_RDONLY); descriptor >= 0) {
    fsync(descriptor);
    close(descriptor);
  }

  std::string hash_error;
  const std::string source_hash = Sha256FileHex(downloaded, hash_error);
  const std::string temporary_hash = Sha256FileHex(temporary, hash_error);
  if (source_hash.empty() || source_hash != temporary_hash) {
    std::filesystem::remove(temporary, ec);
    error = "The updated AppImage could not be verified.";
    return false;
  }

  bool linked = link(appimage.c_str(), backup.c_str()) == 0;
  if (!linked) {
    std::filesystem::copy_file(appimage, backup, std::filesystem::copy_options::overwrite_existing, ec);
    linked = !ec;
  }
  if (!linked) {
    std::filesystem::remove(temporary, ec);
    error = "Cannot back up the installed AppImage.";
    return false;
  }

  if (rename(temporary.c_str(), appimage.c_str()) != 0) {
    std::filesystem::remove(temporary, ec);
    std::filesystem::remove(backup, ec);
    error = "Cannot replace the installed AppImage.";
    return false;
  }

  const std::filesystem::path folder = appimage.parent_path();
  if (const int descriptor = open(folder.c_str(), O_RDONLY | O_DIRECTORY); descriptor >= 0) {
    fsync(descriptor);
    close(descriptor);
  }

  std::string launch_error;
  if (!LaunchApplication(appimage, arguments, folder, launch_error, true)) {
    if (rename(backup.c_str(), appimage.c_str()) != 0) {
      error = launch_error + " The previous AppImage could not be restored.";
    } else {
      error = launch_error;
    }
    return false;
  }
  std::filesystem::remove(backup, ec);
  return true;
}

#endif

}  // namespace trg::update
