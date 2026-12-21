#include "AnimationEngine.h"

#include "BuddyConfig.h"
#include <cstdlib>

namespace buddy {
namespace {

constexpr uint32_t kBlinkWindowMs = 240;
constexpr uint32_t kActivityStepMs = 360;

}  // namespace

void AnimationEngine::begin(uint32_t now) {
  entered_ = start_ = now;
  lastPush_ = now - kFrameIntervalActiveMs;
  current_ = BuddyState::Offline;
  stateChangedPending_ = false;
  frame_ = MotionFrame{};
}

void AnimationEngine::tick(uint32_t now, BuddyState state, bool quiet) {
  frame_.elapsedMs = now - start_;
  frame_.cycleMs = static_cast<uint16_t>(frame_.elapsedMs % 1000);
  frame_.activityStep = static_cast<uint8_t>((frame_.elapsedMs / kActivityStepMs) % 3);

  const uint32_t triangle = frame_.elapsedMs % 1000;
  frame_.pulse = static_cast<uint8_t>(triangle < 500 ? (triangle * 255) / 500
                                                     : ((1000 - triangle) * 255) / 500);

  // Quiet mode suspends ambient blinking but keeps alert motion available.
  frame_.quiet = quiet;
  if (state != current_) {
    frame_.previous = current_;
    current_ = state;
    entered_ = now;
    stateChangedPending_ = true;
  }
  frame_.age = now - entered_;
  // One blink in each 4.5 s window, jittered by up to 2.5 s.
  // Derive jitter from the window so a skipped frame cannot shift the schedule.
  const uint32_t window = frame_.elapsedMs / 4500;
  const uint32_t jitter = (window * 2654435761u ^ (window * 42589u >> 3)) % 2501;
  const uint32_t blink = frame_.elapsedMs % 4500 - (window ? 1200 + jitter : 3580);
  frame_.lid = quiet || blink >= kBlinkWindowMs ? 0 :
      255 * (120 - std::abs(static_cast<int>(blink) - 120)) / 120;
}

uint32_t AnimationEngine::intervalMs(BuddyState state) const {
  if (frame_.quiet) {
    // Alerts still pulse; everything else is deliberately calm.
    if (state == BuddyState::PermissionRequired || state == BuddyState::UserInputRequired ||
        state == BuddyState::Error) {
      return kFrameIntervalActiveMs * 2;
    }
    return 250;
  }

  switch (state) {
    case BuddyState::Offline:
      return kFrameIntervalIdleMs * 2;
    case BuddyState::Idle:
      return kFrameIntervalIdleMs;
    case BuddyState::Compacting:
    case BuddyState::Retrying:
      return kFrameIntervalIdleMs;
    default:
      return kFrameIntervalActiveMs;
  }
}

bool AnimationEngine::due(uint32_t now, uint32_t interval) const {
  return now - lastPush_ >= interval;
}

void AnimationEngine::markPushed(uint32_t now) { lastPush_ = now; }

}  // namespace buddy
