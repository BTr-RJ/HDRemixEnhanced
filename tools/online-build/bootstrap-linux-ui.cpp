#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

extern char** environ;

namespace {
struct Picker {
  std::mutex mutex;
  std::string path;
  bool open = false;
};

void Picked(void* userdata, const char* const* files, int) {
  auto& picker = *static_cast<Picker*>(userdata);
  std::scoped_lock lock(picker.mutex);
  if (files && *files) picker.path = *files;
  picker.open = false;
}

std::string Pick(SDL_Window* window, const char* title, Picker& picker, bool disabled) {
  std::unique_lock lock(picker.mutex);
  ImGui::PushID(title);
  ImGui::TextUnformatted(title);
  ImGui::BeginDisabled(disabled || picker.open);
  const bool requested = ImGui::Button("Choose file", ImVec2(110, 0));
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextWrapped("%s", picker.path.empty() ? "No file selected" : picker.path.c_str());
  ImGui::PopID();
  const auto path = picker.path;
  if (requested) picker.open = true;
  lock.unlock();
  if (requested) SDL_ShowOpenFileDialog(Picked, &picker, window, nullptr, 0, nullptr, false);
  return path;
}

class Build {
 public:
  void Start(const std::string& launcher, const std::string& data,
             const std::string& game, const std::string& update) {
    int channels[2];
    if (pipe2(channels, O_CLOEXEC) != 0) {
      status = "The build log could not be opened.";
      return;
    }
    std::vector<std::string> args = {launcher, "--prepare", "--install=" + data};
    if (!game.empty()) args.push_back("--game=" + game);
    if (!update.empty()) args.push_back("--title-update=" + update);
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, channels[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, channels[1], STDERR_FILENO);
    const int error = posix_spawn(&child_, launcher.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(channels[1]);
    if (error) {
      close(channels[0]);
      status = "The build could not start.";
      return;
    }
    reader_ = channels[0];
    fcntl(reader_, F_SETFL, O_NONBLOCK);
    fraction = 0;
    log.clear();
    status = "Starting setup";
  }

  bool Running() const { return reader_ >= 0; }

  void Poll() {
    if (!Running()) return;
    char bytes[4096];
    for (int turn = 0; turn < 32; ++turn) {
      const auto count = read(reader_, bytes, sizeof(bytes));
      if (count < 0) break;
      pending_.append(bytes, count);
      const auto last = pending_.rfind('\n');
      if (last != std::string::npos) {
        for (size_t first = 0, end; first <= last; first = end + 1) {
          end = pending_.find('\n', first);
          Consume(pending_.substr(first, end - first));
        }
        pending_.erase(0, last + 1);
      }
      if (count == 0) break;
    }
    int result = 0;
    if (waitpid(child_, &result, WNOHANG) != child_) return;
    close(std::exchange(reader_, -1));
    if (!pending_.empty()) Consume(std::exchange(pending_, {}));
    status = WIFEXITED(result) && WEXITSTATUS(result) == 0 ? "Build ready. Choose Play."
                                                        : "Setup paused. See the log and choose Install or resume.";
  }

  float fraction = 0;
  std::string status = "Choose your original Xbox Live Arcade package and Title Update #1.";
  std::string log;

 private:
  void Consume(const std::string& line) {
    if (line.starts_with("progress ")) {
      char* end;
      const float next = std::strtof(line.c_str() + 9, &end);
      if (*end == ' ' && next >= 0 && next <= 1) {
        fraction = next;
        status = end + 1;
        return;
      }
    }
    log += line + '\n';
    if (log.size() > 24000) log.erase(0, log.size() - 20000);
  }

  pid_t child_ = 0;
  int reader_ = -1;
  std::string pending_;
};
}  // namespace

int main(int argc, char* argv[]) {
  if (argc != 3) return 1;
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    std::fprintf(stderr, "SDL setup: %s\n", SDL_GetError());
    return 1;
  }
  SDL_Window* window = SDL_CreateWindow("HD Remix Enhanced Setup", 760, 442, SDL_WINDOW_RESIZABLE);
  SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, "software") : nullptr;
  if (!renderer) {
    std::fprintf(stderr, "Setup window: %s\n", SDL_GetError());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "HD Remix Enhanced Setup", SDL_GetError(), nullptr);
    return 1;
  }
  const std::string launcher = argv[1], data = argv[2];
  const auto active = data + "/runtime/HDRemixEnhanced.AppImage";
  Picker game, update;
  Build build;
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
  ImGui_ImplSDLRenderer3_Init(renderer);
  bool done = false;
  while (!done) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      ImGui_ImplSDL3_ProcessEvent(&event);
      if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        std::scoped_lock lock(game.mutex, update.mutex);
        done = !build.Running() && !game.open && !update.open;
      }
    }
    build.Poll();
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("HD Remix Enhanced Setup", nullptr, ImGuiWindowFlags_NoDecoration);
    const auto original = Pick(window, "Original Game Package", game, build.Running());
    const auto title = Pick(window, "Title Update", update, build.Running());
    ImGui::Separator();
    ImGui::TextWrapped("%s", build.status.c_str());
    ImGui::ProgressBar(build.fraction, ImVec2(-1, 0));
    ImGui::BeginDisabled(build.Running());
    if (ImGui::Button("Install or resume")) build.Start(launcher, data, original, title);
    ImGui::SameLine();
    ImGui::BeginDisabled(access(active.c_str(), X_OK) != 0);
    bool play = ImGui::Button("Play");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::BeginChild("Build log", ImVec2(0, 0), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted(build.log.c_str());
    if (build.Running()) ImGui::SetScrollHereY(1);
    ImGui::EndChild();
    ImGui::End();
    ImGui::Render();
    SDL_SetRenderDrawColor(renderer, 22, 24, 30, 255);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    SDL_RenderPresent(renderer);
    if (play) {
      const auto argument = "--install=" + data;
      execl(launcher.c_str(), launcher.c_str(), "--play", argument.c_str(), nullptr);
      build.status = "The game could not start.";
    }
    SDL_Delay(16);
  }
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
}
