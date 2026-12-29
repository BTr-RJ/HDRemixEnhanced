#pragma once

#include "online/online_service.h"
#include "save_states/archive.h"
#include "save_states/effects.h"
#include <utility>

namespace ssf2t::save_states {

// One reservation spans native initialization, reconstruction and cancellation.
// No online-service mutex is held while calling guest/native code.
class ReplayReservation {
 public:
  ReplayReservation(online::OnlineService& service, const Context& context) : service_(&service) {
    if (!Allowed(context)) return;
    token_ = service_->TryBeginOfflineOperation();
    if (token_ && !g_reconstruction_effects.Begin(token_)) {
      service_->EndOfflineOperation(token_);
      token_ = 0;
    }
  }
  ~ReplayReservation() { Release(); }
  ReplayReservation(const ReplayReservation&) = delete;
  ReplayReservation& operator=(const ReplayReservation&) = delete;
  ReplayReservation(ReplayReservation&& other) noexcept
      : service_(other.service_), token_(std::exchange(other.token_, 0)) {}
  ReplayReservation& operator=(ReplayReservation&&) = delete;
  bool Valid(const Context& context) const {
    return token_ && Allowed(context) && service_->OfflineOperationValid(token_);
  }
  explicit operator bool() const { return token_ != 0; }
 private:
  void Release() {
    if (!token_) return;
    g_reconstruction_effects.End(token_);
    service_->EndOfflineOperation(token_);
    token_ = 0;
  }
  online::OnlineService* service_;
  uint64_t token_ = 0;
};

}  // namespace ssf2t::save_states
