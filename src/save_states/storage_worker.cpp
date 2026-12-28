#include "save_states/storage_worker.h"

#include <exception>
#include <utility>

namespace ssf2t::save_states {
StorageWorker::StorageWorker(std::filesystem::path root) : store_(std::move(root)), worker_([this] { Run(); }) {}
StorageWorker::~StorageWorker() { Stop(); }

uint64_t StorageWorker::Submit(Job job) {
  if (!Allowed(job.context) || (job.operation != Operation::kList && job.slot >= kSlotCount)) return 0;
  std::lock_guard lock(mutex_);
  if (stopping_ || active_ || job_ || result_) return 0;
  job.request = ++sequence_;
  job_ = std::move(job);
  wake_.notify_one();
  return sequence_;
}
uint64_t StorageWorker::Save(uint32_t slot, Archive archive, const Context& context) {
  return Submit({0, Operation::kSave, slot, context, std::move(archive)});
}
uint64_t StorageWorker::Load(uint32_t slot, const Context& context) { return Submit({0, Operation::kLoad, slot, context, {}}); }
uint64_t StorageWorker::List(const Context& context) { return Submit({0, Operation::kList, 0, context, {}}); }
std::optional<StorageWorker::Result> StorageWorker::Take() {
  std::lock_guard lock(mutex_);
  auto out = std::move(result_); result_.reset(); return out;
}
bool StorageWorker::Busy() const {
  std::lock_guard lock(mutex_);
  return active_ || job_.has_value() || result_.has_value();
}
void StorageWorker::Stop() {
  std::lock_guard join(join_mutex_);
  {
    std::lock_guard lock(mutex_); stopping_ = true;
  }
  wake_.notify_one();
  if (worker_.joinable()) worker_.join();
}
void StorageWorker::Run() {
  for (;;) {
    Job job;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [this] { return stopping_ || job_.has_value(); });
      if (!job_) return;
      job = std::move(*job_); job_.reset(); active_ = true;
    }
    Result result;
    result.request = job.request; result.operation = job.operation; result.slot = job.slot;
    try {
      switch (job.operation) {
        case Operation::kSave:
          result.success = job.archive && store_.Save(job.slot, *job.archive, job.context, result.error);
          break;
        case Operation::kLoad:
          result.archive = store_.Load(job.slot, job.context, result.error);
          result.success = result.archive.has_value();
          break;
        case Operation::kList:
          for (uint32_t index = 0; index < kSlotCount; ++index) {
            auto& slot = result.slots[index];
            std::error_code ec;
            const bool exists = std::filesystem::exists(store_.Path(index), ec);
            if (!exists && !ec) continue;
            auto archive = store_.Load(index, job.context, slot.error);
            slot.state = archive ? Slot::State::kReady : Slot::State::kInvalid;
            if (archive) slot.metadata = archive->metadata;
          }
          result.success = true;
          break;
      }
    } catch (const std::exception&) {
      result.success = false; result.error = "Save-state storage operation failed";
    }
    {
      std::lock_guard lock(mutex_);
      result_ = std::move(result); active_ = false;
      if (stopping_) return;
    }
  }
}
}  // namespace ssf2t::save_states
