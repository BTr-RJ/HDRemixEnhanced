#pragma once

#include "save_states/archive.h"
#include <condition_variable>
#include <mutex>
#include <thread>

namespace ssf2t::save_states {

class StorageWorker {
 public:
  enum class Operation { kSave, kLoad, kList };
  struct Slot {
    enum class State { kEmpty, kReady, kInvalid } state = State::kEmpty;
    Metadata metadata;
    std::string error;
  };
  struct Result {
    uint64_t request = 0;
    Operation operation = Operation::kList;
    uint32_t slot = 0;
    bool success = false;
    std::string error;
    std::optional<Archive> archive;
    std::array<Slot, kSlotCount> slots;
  };

  explicit StorageWorker(std::filesystem::path root);
  ~StorageWorker();
  StorageWorker(const StorageWorker&) = delete;
  StorageWorker& operator=(const StorageWorker&) = delete;
  // One in-flight operation and one result. Rejection never overwrites work.
  // Context is checked here and by Store; runtime must recheck before applying.
  uint64_t Save(uint32_t slot, Archive archive, const Context& context);
  uint64_t Load(uint32_t slot, const Context& context);
  uint64_t List(const Context& context);
  std::optional<Result> Take();
  bool Busy() const;
  // Completes an already accepted operation, then joins; no forced termination.
  void Stop();

 private:
  struct Job {
    uint64_t request = 0;
    Operation operation;
    uint32_t slot = 0;
    Context context;
    std::optional<Archive> archive;
  };
  uint64_t Submit(Job job);
  void Run();
  Store store_;
  mutable std::mutex mutex_;
  std::mutex join_mutex_;
  std::condition_variable wake_;
  std::optional<Job> job_;
  std::optional<Result> result_;
  uint64_t sequence_ = 0;
  bool active_ = false, stopping_ = false;
  std::thread worker_;
};
}  // namespace ssf2t::save_states
