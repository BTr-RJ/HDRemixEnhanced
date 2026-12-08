#include "file_picker.h"

#include <mutex>

#include <rex/logging.h>

#include "trg/platform.h"

#if !defined(_WIN32)
#include <SDL3/SDL.h>
#endif

namespace ssf2t {
namespace {

constexpr char kFilterName[] = "Xbox 360 package";

// The blocking dialog: Windows' own, or zenity then kdialog on Linux.
FilePick PickWithSystemDialog(const std::string& title) {
  const std::string path = trg::BrowseForFile(title, {{kFilterName, "*"}});
#if !defined(_WIN32)
  const std::string log = trg::FileDialogLog();
  for (size_t start = 0, end; (end = log.find('\n', start)) != std::string::npos; start = end + 1) {
    REXLOG_WARN("File dialog: {}", log.substr(start, end - start));
  }
#endif
  if (!path.empty()) {
    return {FilePick::Status::kSelected, path};
  }
  return {trg::FileDialogUnavailable() ? FilePick::Status::kUnavailable : FilePick::Status::kCancelled, {}};
}

}  // namespace

// SDL may answer from another thread (its zenity backend does), and possibly after the picker is gone, so the answer
// lives in an object the callback keeps alive.
struct FilePicker::Request {
  std::mutex mutex;
  std::string title;
  bool done = false;
  bool sdl_failed = false;  // SDL could not show a dialog
  std::string error;
  FilePick pick;
};

void FilePicker::Open(const std::string& title) {
  if (request_) {
    return;
  }
  request_ = std::make_shared<Request>();
  request_->title = title;
#if defined(_WIN32)
  request_->pick = PickWithSystemDialog(title);
  request_->done = true;
#else
  // SDL keeps the filter pointer until it answers.
  static const SDL_DialogFileFilter kFilters[] = {{kFilterName, "*"}};
  const SDL_DialogFileCallback answer = [](void* userdata, const char* const* files, int) {
    const std::unique_ptr<std::shared_ptr<Request>> held(static_cast<std::shared_ptr<Request>*>(userdata));
    Request& request = **held;
    const std::lock_guard<std::mutex> lock(request.mutex);
    request.done = true;
    if (!files) {
      request.sdl_failed = true;
      request.error = SDL_GetError();  // per thread, so read here
    } else if (files[0]) {
      request.pick = {FilePick::Status::kSelected, files[0]};
    }
  };
  const SDL_PropertiesID properties = SDL_CreateProperties();
  SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, const_cast<SDL_DialogFileFilter*>(kFilters));
  SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 1);
  SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
  // The click that asked for the dialog left the launcher focused: the dialog belongs to it.
  SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, SDL_GetKeyboardFocus());
  SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, answer, new std::shared_ptr<Request>(request_),
                                   properties);
  SDL_DestroyProperties(properties);
#endif
}

std::optional<FilePick> FilePicker::Take() {
  if (!request_) {
    return std::nullopt;
  }
  FilePick pick;
  bool sdl_failed = false;
  std::string title, error;
  {
    const std::lock_guard<std::mutex> lock(request_->mutex);
    if (!request_->done) {
      return std::nullopt;
    }
    pick = request_->pick;
    sdl_failed = request_->sdl_failed;
    title = request_->title;
    error = request_->error;
  }
  request_.reset();
#if !defined(_WIN32)
  if (sdl_failed) {
    REXLOG_WARN("File dialog: SDL (portal or zenity) failed: {}", error);
    return PickWithSystemDialog(title);
  }
  REXLOG_INFO("File dialog: {}", pick.status == FilePick::Status::kSelected ? "a file was chosen" : "cancelled");
#endif
  return pick;
}

}  // namespace ssf2t
