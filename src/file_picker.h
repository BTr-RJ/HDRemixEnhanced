#pragma once

#include <memory>
#include <optional>
#include <string>

namespace ssf2t {

struct FilePick {
  enum class Status { kSelected, kCancelled, kUnavailable };
  Status status = Status::kCancelled;
  std::string path;  // UTF-8, set when selected
};

// The launcher's "open file" dialog. UI thread only: Open() asks for it and Take() hands the outcome over once.
//
// On Linux the dialog is SDL's (the XDG desktop portal, or zenity without one), which answers on a later frame while
// the SDL event loop runs; if SDL cannot open it, Take() falls back to zenity and then kdialog. On Windows the system
// dialog is modal, so the outcome is ready when Open() returns.
class FilePicker {
 public:
  // Does nothing while a request is pending.
  void Open(const std::string& title);
  bool pending() const { return request_ != nullptr; }
  std::optional<FilePick> Take();

 private:
  struct Request;
  std::shared_ptr<Request> request_;
};

}  // namespace ssf2t
