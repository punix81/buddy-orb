#pragma once

#include <cstdint>

#include "buddy/AnimationEngine.h"
#include "buddy/StateManager.h"

namespace buddy {

constexpr uint8_t kMultiBuddyMax = 4;
constexpr int16_t kMultiBuddyHeaderHeight = 36;
constexpr uint32_t kMultiSuccessDurationMs = 4000;
constexpr uint32_t kMultiBlinkStaggerMs = 1050;

enum class MultiAlert : uint8_t { None = 0, Intervention, Error, Success };

struct MultiCellRect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;
  bool contains(int16_t px, int16_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// Cell rectangles adapted for the common 36 px navigation header.
// 0/1 session use the existing full-screen Buddy view.
MultiCellRect multiCellRect(uint8_t count, uint8_t index);

struct MultiBuddyView {
  char alias[4] = {0};
  char model[kSessionModelMax + 1] = {0};
  BuddyState state = BuddyState::Offline;
  bool focus = false;
  bool inputKnown = false;
  bool outputKnown = false;
  uint32_t input = 0;
  uint32_t output = 0;
  MultiAlert alert = MultiAlert::None;
  uint32_t eventSerial = 0;
  uint32_t instanceSerial = 0;
  uint8_t colorIndex = 0;
};

// Bounded manager for up to four simultaneously connected sessions from the
// protocol sessions window. Rendering stays outside this module.
class MultiBuddyManager {
 public:
  void reset();

  void update(uint32_t now, const StateManager& model, bool connected, bool quiet,
              uint32_t handshakeEpoch);

  uint8_t count() const { return visibleCount_; }
  const MultiBuddyView& info(uint8_t index) const;
  const MotionFrame& frame(uint8_t index) const;
  bool due(uint8_t index, uint32_t now) const;
  bool takeStateChanged(uint8_t index);
  void markPushed(uint8_t index, uint32_t now);

  bool select(const char* alias);
  void clearSelection();
  bool hasSelection() const;
  int8_t selectedIndex() const;
  const MultiBuddyView* selectedInfo() const;
  const MotionFrame* selectedFrame() const;

  bool boardKnown() const { return boardKnown_; }
  uint8_t trackedTotal() const { return trackedTotal_; }
  uint8_t activeSessions() const { return activeSessions_; }
  uint8_t clients() const { return clients_; }
  uint8_t windowCount() const { return windowCount_; }
  uint8_t additionalSessions() const { return additionalSessions_; }
  bool manualMode() const { return manualMode_; }
  bool overrideFocus() const { return overrideFocus_; }

 private:
  struct Slot {
    bool used = false;
    MultiBuddyView view;
    BuddyState lastStatus = BuddyState::Offline;
    uint32_t lastSeenMs = 0;
    uint32_t successSince = 0;
    bool successActive = false;
    AnimationEngine animation;
  };

  int8_t findSlot(const char* alias) const;
  void initSlot(uint8_t slotIndex, const char* alias, uint32_t now);
  void updateNotifications(Slot& slot, BuddyState state, uint32_t now);

  uint8_t identities_[100]{};  // S01..S99, one-based, retained across window changes
  Slot slots_[kMultiBuddyMax];
  int8_t order_[kMultiBuddyMax] = {-1, -1, -1, -1};
  uint8_t visibleCount_ = 0;
  int8_t selectedSlot_ = -1;
  bool connected_ = false;
  uint32_t handshakeEpoch_ = 0;
  uint32_t nextInstanceSerial_ = 0;
  bool boardKnown_ = false;
  uint8_t trackedTotal_ = 0;
  uint8_t activeSessions_ = 0;
  uint8_t clients_ = 0;
  uint8_t windowCount_ = 0;
  uint8_t additionalSessions_ = 0;
  bool manualMode_ = false;
  bool overrideFocus_ = false;
};

}  // namespace buddy
