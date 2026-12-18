#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace trg::update {

unsigned long CurrentProcessId();
std::vector<std::string> CurrentProcessArguments();
std::filesystem::path CurrentExecutablePath();

bool HasOriginalAppImage(std::filesystem::path& path);
bool LaunchApplication(const std::filesystem::path& executable, const std::vector<std::string>& arguments,
                       const std::filesystem::path& working_directory, std::string& error,
                       bool clear_update_test_environment = false);
bool LaunchUpdateHelper(const std::filesystem::path& helper, const std::filesystem::path& job_file,
                        std::string& error);
// Uses the build worker of the corresponding source kit, keeping its output in a local support log.
bool PrepareLocalRuntime(const std::filesystem::path& kit, const std::filesystem::path& data,
                         const std::filesystem::path& game, const std::filesystem::path& title_update,
                         const std::filesystem::path& log, const std::string& version,
                         const std::function<bool()>& cancelled,
                         const std::function<void(std::string_view)>& output, std::string& error);
#ifdef _WIN32
bool BuildVerifiedSourceKit(const std::filesystem::path& kit, const std::filesystem::path& data,
                            const std::filesystem::path& destination, const std::string& version,
                            const std::function<bool()>& cancelled, const std::function<void(float)>& progress,
                            std::string& error);
#else
bool BuildVerifiedSourceAppImage(const std::filesystem::path& kit, const std::filesystem::path& data,
                                 const std::filesystem::path& destination, const std::string& version,
                                 const std::function<bool()>& cancelled, const std::function<void(float)>& progress,
                                 std::string& error);
#endif
bool ApplyAppImageUpdate(const std::filesystem::path& downloaded, const std::filesystem::path& appimage,
                         const std::vector<std::string>& arguments, std::string& error);
bool WaitForProcess(unsigned long pid, int timeout_ms, std::string& error);
// Whether a process with this ID is running now (an ID can be reused, so this is a hint, not proof).
bool ProcessRunning(unsigned long pid);
// Windows: copies the installation's update helper to a temporary folder and starts it to restore the files of an
// interrupted update (install_transaction.h) after this process exits, then to start restart_executable again.
bool StartInterruptedUpdateRecovery(const std::filesystem::path& install_dir,
                                    const std::filesystem::path& restart_executable, std::string& error);

}  // namespace trg::update
