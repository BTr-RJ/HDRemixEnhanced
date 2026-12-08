#pragma once

#include <array>
#include <cstddef>

namespace ssf2t {

// Guarded by the touch input mutex. On overflow, retain the newest events.
template <typename Keystroke>
class TouchKeystrokes {
 public:
  static constexpr std::size_t kCapacity = 48;

  void Clear() { head_ = size_ = 0; }

  void Push(const Keystroke& event) {
    if (size_ == kCapacity) {
      events_[head_] = event;
      head_ = (head_ + 1) % kCapacity;
      return;
    }
    events_[(head_ + size_) % kCapacity] = event;
    ++size_;
  }

  bool Pop(Keystroke& event) {
    if (!size_) return false;
    event = events_[head_];
    head_ = (head_ + 1) % kCapacity;
    --size_;
    return true;
  }

 private:
  std::array<Keystroke, kCapacity> events_{};
  std::size_t head_ = 0;
  std::size_t size_ = 0;
};

}  // namespace ssf2t
