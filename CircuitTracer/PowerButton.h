#pragma once
#include <stdint.h>

namespace tracer {
enum class ButtonAction : uint8_t { None, ToggleMode, Sleep };

class PowerButton {
 public:
  static constexpr uint32_t kCountdownStartMs = 1000;
  static constexpr uint32_t kSleepHoldMs = 4000;

  // pressed is debounced. A raw release can cancel sleep immediately, before
  // the release debounce completes.
  ButtonAction update(bool pressed, bool rawPressed, uint32_t now) {
    if (pressed != held_) {
      held_ = pressed;
      if (held_) {
        began_ = now;
        consumed_ = false;
      } else if (!consumed_ && now - began_ < kCountdownStartMs) {
        return ButtonAction::ToggleMode;
      }
    }
    if (held_ && rawPressed && !consumed_ && now - began_ >= kSleepHoldMs) {
      consumed_ = true;
      return ButtonAction::Sleep;
    }
    return ButtonAction::None;
  }

  uint8_t countdown(uint32_t now) const {
    const uint32_t elapsed = now - began_;
    if (!held_ || consumed_ || elapsed < kCountdownStartMs || elapsed >= kSleepHoldMs) return 0;
    return static_cast<uint8_t>((kSleepHoldMs - elapsed + 99) / 100);
  }

 private:
  bool held_ = false;
  bool consumed_ = false;
  uint32_t began_ = 0;
};
}  // namespace tracer
