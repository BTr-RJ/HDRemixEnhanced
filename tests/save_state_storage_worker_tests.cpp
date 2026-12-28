#include "save_states/storage_worker.h"
#include "save_states/reconstruction.h"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>

using namespace ssf2t::save_states;
StorageWorker::Result Wait(StorageWorker& worker) {
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < until) {
    if (auto result = worker.Take()) return std::move(*result);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  assert(false && "storage worker did not complete");
  std::abort();
}
int main() {
  const auto root = std::filesystem::temp_directory_path() /
      ("ssf2t-save-worker-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  assert(std::filesystem::create_directory(root));
  Context offline{.known_offline = true};
  Recorder recorder(1024); Metadata identity;
  recorder.Begin(identity, {});
  assert(recorder.Input({}, offline) && recorder.Check({}));
  const auto archive = recorder.Capture(identity, {}, offline); assert(archive);
  StorageWorker worker(root);
  assert(!worker.Load(0, {}) && !worker.List({}) && !worker.Save(0, *archive, {}));
  const auto request = worker.Save(0, *archive, offline); assert(request);
  assert(!worker.Load(0, offline)); // Pending work/result cannot be overwritten.
  auto result = Wait(worker);
  assert(result.request == request && result.operation == StorageWorker::Operation::kSave && result.success);
  assert(!worker.Busy());
  assert(worker.Load(0, offline)); result = Wait(worker);
  assert(result.success && result.archive == archive);
  { std::ofstream damaged(root / "save_states/slot-1.hdrstate", std::ios::binary); damaged << "incomplete"; }
  assert(worker.List(offline)); result = Wait(worker);
  assert(result.success && result.slots[0].state == StorageWorker::Slot::State::kReady);
  assert(result.slots[1].state == StorageWorker::Slot::State::kInvalid && !result.slots[1].error.empty());
  for (uint32_t i = 2; i < kSlotCount; ++i) assert(result.slots[i].state == StorageWorker::Slot::State::kEmpty);
  // Closing immediately after accepting Save must drain it, even with two closers.
  assert(worker.Save(2, *archive, offline));
  std::thread first([&] { worker.Stop(); });
  std::thread second([&] { worker.Stop(); });
  first.join(); second.join();
  result = Wait(worker); assert(result.success);
  std::string error;
  assert(Store(root).Load(2, offline, error) == archive);
  assert(!worker.Load(0, offline) && !worker.Save(3, *archive, offline));
  // Only exact files in this newly created fixture; no recursive cleanup.
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) std::filesystem::remove(Store(root).Path(slot));
  assert(std::filesystem::remove(root / "save_states"));
  assert(std::filesystem::remove(root));
  std::cout << "Storage worker: bounded queue, intact pending result, slot index and joined shutdown preserving accepted Save passed\n";
}
