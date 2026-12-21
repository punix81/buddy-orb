#pragma once

#include <cstddef>
#include <cstdint>

#include "buddy/BuddyState.h"
#include "buddy/StateManager.h"

namespace buddy {

enum class SmartMode : uint8_t { Auto = 0, Manual = 1, BuddyOnly = 2 };
enum class SmartApp : uint8_t { Crypto = 0, Buddy = 1, ClockWeather = 2, Count = 3 };
enum class SmartNotificationKind : uint8_t {
  None = 0,
  Permission,
  UserInput,
  Error,
  TaskComplete,
};

constexpr uint32_t kSmartAutoReturnMs = 10000;

struct SmartAction {
  bool switchApp = false;
  SmartApp app = SmartApp::Crypto;
  bool notificationRaised = false;
  bool notificationCleared = false;
  bool activityStarted = false;
};

struct SmartMetricsText {
  char duration[12] = "--";
  char tokens[12] = "--";
  char sessions[8] = "--";
  char tools[12] = "--";
};

inline bool validSmartMode(SmartMode mode) {
  return static_cast<uint8_t>(mode) <= static_cast<uint8_t>(SmartMode::BuddyOnly);
}

inline bool validSmartApp(SmartApp app) {
  return static_cast<uint8_t>(app) < static_cast<uint8_t>(SmartApp::Count);
}

inline SmartMode nextSmartMode(SmartMode mode) {
  return static_cast<SmartMode>((static_cast<uint8_t>(mode) + 1) % 3);
}

const char* smartModeLabel(SmartMode mode);
const char* smartNotificationTitle(SmartNotificationKind kind);
void formatSmartDuration(uint32_t seconds, bool known, char* out, size_t capacity);
void formatSmartCount(uint64_t value, bool known, char* out, size_t capacity);
void formatSmartMetrics(const BuddyMetrics& metrics, const SessionBoard& sessions,
                        SmartMetricsText& out);

// Contextual app management and priority notification state machine.
// Pure logic: the caller owns rendering, navigation and NVS persistence.
class SmartBuddy {
 public:
  void begin(uint32_t now, SmartMode mode, SmartApp initialApp = SmartApp::Crypto);

  SmartAction update(uint32_t now, const StateManager& model, bool linkConnected,
                     bool appVisible = true);
  void setMode(SmartMode mode, uint32_t now);
  void onManualAppSelected(SmartApp app, uint32_t now);
  bool dismissNotification();

  SmartMode mode() const { return mode_; }
  SmartApp userApp() const { return userApp_; }
  SmartApp displayedApp() const { return displayed_; }
  SmartApp desiredApp() const;
  bool autoOverride() const { return autoOverride_; }
  bool returnPending() const { return returnPending_; }
  bool busy() const { return busy_; }
  bool suppressed() const { return suppressAuto_; }
  uint32_t activitySerial() const { return activitySerial_; }
  bool notificationVisible() const { return notificationVisible_; }
  SmartNotificationKind notificationKind() const { return notificationKind_; }
  uint32_t notificationSerial() const { return notificationSerial_; }
  // Navigation calls this after applying a display target itself (for example
  // returning from DIAG) so the controller does not emit a redundant switch.
  void setDisplayedApp(SmartApp app);

 private:
  SmartMode mode_ = SmartMode::Auto;
  SmartApp userApp_ = SmartApp::Crypto;
  SmartApp displayed_ = SmartApp::Crypto;
  bool autoOverride_ = false;
  bool returnPending_ = false;
  uint32_t restSince_ = 0;
  bool suppressAuto_ = false;
  bool buddyOnlyManual_ = false;
  bool busy_ = false;
  bool focusBusy_ = false;
  bool connected_ = false;
  char focusKey_[4] = {0};
  SmartNotificationKind lastEventKind_ = SmartNotificationKind::None;
  char lastEventFocus_[4] = {0};
  SmartNotificationKind notificationKind_ = SmartNotificationKind::None;
  bool notificationVisible_ = false;
  uint32_t activitySerial_ = 0;
  uint32_t notificationSerial_ = 0;
};

}  // namespace buddy
