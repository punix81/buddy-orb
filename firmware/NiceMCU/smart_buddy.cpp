#include "smart_buddy.h"

#include <cstdio>
#include <cstring>

namespace buddy {
namespace {

bool isBusyState(BuddyState state) {
  switch (state) {
    case BuddyState::Thinking:
    case BuddyState::Generating:
    case BuddyState::Working:
    case BuddyState::PermissionRequired:
    case BuddyState::UserInputRequired:
    case BuddyState::Compacting:
    case BuddyState::Retrying:
      return true;
    default:
      return false;
  }
}

void copyKey(char (&destination)[4], const char* source) {
  size_t i = 0;
  if (source != nullptr) {
    while (i < 3 && source[i] != '\0') {
      destination[i] = source[i];
      ++i;
    }
  }
  destination[i] = '\0';
}

}  // namespace

const char* smartModeLabel(SmartMode mode) {
  switch (mode) {
    case SmartMode::Auto: return "AUTO";
    case SmartMode::Manual: return "MANUEL";
    case SmartMode::BuddyOnly: return "BUDDY ONLY";
  }
  return "AUTO";
}

const char* smartNotificationTitle(SmartNotificationKind kind) {
  switch (kind) {
    case SmartNotificationKind::Permission: return "AUTORISATION REQUISE";
    case SmartNotificationKind::UserInput: return "REPONSE ATTENDUE";
    case SmartNotificationKind::Error: return "ERREUR OPENCODE";
    case SmartNotificationKind::TaskComplete: return "TACHE TERMINEE";
    case SmartNotificationKind::None: break;
  }
  return "";
}

void formatSmartDuration(uint32_t seconds, bool known, char* out, size_t capacity) {
  if (out == nullptr || capacity == 0) return;
  if (!known) {
    snprintf(out, capacity, "--");
    return;
  }
  if (seconds >= 3600) {
    snprintf(out, capacity, "%lu:%02lu:%02lu",
             static_cast<unsigned long>(seconds / 3600),
             static_cast<unsigned long>((seconds / 60) % 60),
             static_cast<unsigned long>(seconds % 60));
  } else {
    snprintf(out, capacity, "%02lu:%02lu",
             static_cast<unsigned long>(seconds / 60),
             static_cast<unsigned long>(seconds % 60));
  }
}

void formatSmartCount(uint64_t value, bool known, char* out, size_t capacity) {
  if (out == nullptr || capacity == 0) return;
  if (!known) {
    snprintf(out, capacity, "--");
    return;
  }
  const char suffix[] = " kMB";
  unsigned unit = 0;
  uint64_t scale = 1;
  while (unit < 3 && value >= 1000 * scale - scale / 20) {
    scale *= 1000;
    ++unit;
  }
  if (unit == 0) {
    snprintf(out, capacity, "%llu", static_cast<unsigned long long>(value));
    return;
  }
  const uint64_t tenths = (10 * value + scale / 2) / scale;
  snprintf(out, capacity, "%llu.%llu%c",
           static_cast<unsigned long long>(tenths / 10),
           static_cast<unsigned long long>(tenths % 10), suffix[unit]);
}

void formatSmartMetrics(const BuddyMetrics& metrics, const SessionBoard& sessions,
                        SmartMetricsText& out) {
  formatSmartDuration(metrics.elapsedSeconds, metrics.elapsedKnown,
                      out.duration, sizeof(out.duration));
  formatSmartCount(metrics.tokens.total, metrics.tokens.totalKnown,
                   out.tokens, sizeof(out.tokens));

  bool sessionsKnown = metrics.sessionsKnown;
  uint16_t activeSessions = metrics.activeSessions;
  if (!sessionsKnown && sessions.known) {
    sessionsKnown = true;
    activeSessions = sessions.active;
  }
  if (sessionsKnown) {
    snprintf(out.sessions, sizeof(out.sessions), "%u",
             static_cast<unsigned>(activeSessions));
  } else {
    snprintf(out.sessions, sizeof(out.sessions), "--");
  }

  const ToolUsage& tools = metrics.tools;
  bool toolsKnown = false;
  uint64_t used = 0;
  if (tools.known & (1u << 0)) {
    used += tools.success;
    toolsKnown = true;
  }
  if (tools.known & (1u << 1)) {
    used += tools.failed;
    toolsKnown = true;
  }
  if (tools.known & (1u << 2)) {
    used += tools.running;
    toolsKnown = true;
  }
  formatSmartCount(used, toolsKnown, out.tools, sizeof(out.tools));
}

void SmartBuddy::begin(uint32_t now, SmartMode mode, SmartApp initialApp) {
  mode_ = validSmartMode(mode) ? mode : SmartMode::Auto;
  userApp_ = validSmartApp(initialApp) ? initialApp : SmartApp::Crypto;
  displayed_ = mode_ == SmartMode::BuddyOnly ? SmartApp::Buddy : userApp_;
  autoOverride_ = false;
  returnPending_ = false;
  restSince_ = now;
  suppressAuto_ = false;
  buddyOnlyManual_ = false;
  busy_ = false;
  focusBusy_ = false;
  connected_ = false;
  focusKey_[0] = '\0';
  lastEventKind_ = SmartNotificationKind::None;
  lastEventFocus_[0] = '\0';
  notificationKind_ = SmartNotificationKind::None;
  notificationVisible_ = false;
  activitySerial_ = 0;
  notificationSerial_ = 0;
}

void SmartBuddy::setMode(SmartMode mode, uint32_t now) {
  if (!validSmartMode(mode) || mode_ == mode) return;
  const bool keepBuddyInManual =
      mode_ == SmartMode::Auto && autoOverride_ && mode == SmartMode::Manual;
  mode_ = mode;
  restSince_ = now;
  autoOverride_ = false;
  returnPending_ = false;
  suppressAuto_ = false;
  buddyOnlyManual_ = false;
  if (keepBuddyInManual) userApp_ = SmartApp::Buddy;
}

void SmartBuddy::setDisplayedApp(SmartApp app) {
  if (validSmartApp(app)) displayed_ = app;
}

void SmartBuddy::onManualAppSelected(SmartApp app, uint32_t now) {
  if (!validSmartApp(app)) return;
  userApp_ = app;
  displayed_ = app;
  restSince_ = now;
  returnPending_ = false;
  if (mode_ == SmartMode::Auto) {
    autoOverride_ = false;
    suppressAuto_ = busy_;
  } else if (mode_ == SmartMode::BuddyOnly) {
    buddyOnlyManual_ = app != SmartApp::Buddy;
    suppressAuto_ = busy_ && app != SmartApp::Buddy;
  } else {
    suppressAuto_ = false;
  }
}

bool SmartBuddy::dismissNotification() {
  if (!notificationVisible_) return false;
  notificationVisible_ = false;
  notificationKind_ = SmartNotificationKind::None;
  return true;
}

SmartApp SmartBuddy::desiredApp() const {
  if (mode_ == SmartMode::BuddyOnly) {
    return buddyOnlyManual_ ? userApp_ : SmartApp::Buddy;
  }
  if (mode_ == SmartMode::Auto && autoOverride_) return SmartApp::Buddy;
  return userApp_;
}

SmartAction SmartBuddy::update(uint32_t now, const StateManager& model, bool linkConnected,
                               bool appVisible) {
  SmartAction action;

  if (linkConnected != connected_) {
    connected_ = linkConnected;
    if (!connected_) {
      busy_ = false;
      focusBusy_ = false;
      focusKey_[0] = '\0';
      lastEventKind_ = SmartNotificationKind::None;
      lastEventFocus_[0] = '\0';
      if (notificationVisible_) {
        notificationVisible_ = false;
        notificationKind_ = SmartNotificationKind::None;
        action.notificationCleared = true;
      }
    }
  }

  const BuddyState state = connected_ ? model.state() : BuddyState::Offline;
  const BuddyMetrics& metrics = model.metrics();
  const SessionBoard& board = model.sessions();

  bool activeKnown = false;
  uint16_t activeCount = 0;
  if (connected_) {
    if (metrics.sessionsKnown) {
      activeKnown = true;
      activeCount = metrics.activeSessions;
    } else if (board.known) {
      activeKnown = true;
      activeCount = board.active;
    }
  }
  bool rowBusy = false;
  if (connected_ && board.known) {
    for (uint8_t i = 0; i < board.count && i < kSessionWindowMax; ++i) {
      if (!board.rows[i].disconnected && isBusyState(board.rows[i].status)) {
        rowBusy = true;
        break;
      }
    }
  }
  const bool stateBusy = connected_ && isBusyState(state);
  const bool activeBusy = connected_ && activeKnown && activeCount > 0;
  const bool busyNow = stateBusy || activeBusy || rowBusy;

  char focusKey[4] = {0};
  bool focusKnown = false;
  bool focusBusyNow = false;
  if (connected_ && board.known && board.focus >= 0 &&
      board.focus < static_cast<int>(board.count) &&
      board.focus < static_cast<int>(kSessionWindowMax)) {
    const SessionRow& row = board.rows[board.focus];
    if (row.alias[0] != '\0') {
      copyKey(focusKey, row.alias);
      focusKnown = true;
      focusBusyNow = !row.disconnected && isBusyState(row.status);
    }
  }

  bool started = false;
  if (connected_) {
    if (busyNow && !busy_) started = true;
    if (busyNow && focusKnown && focusKey_[0] != '\0' && focusBusyNow &&
        strcmp(focusKey, focusKey_) != 0) {
      started = true;
    }
    if (busyNow && focusKnown && focusKey_[0] != '\0' && focusBusyNow &&
        !focusBusy_ && strcmp(focusKey, focusKey_) == 0) {
      started = true;
    }
  }
  busy_ = busyNow;
  if (focusKnown) {
    copyKey(focusKey_, focusKey);
  } else {
    focusKey_[0] = '\0';
  }
  focusBusy_ = focusKnown && focusBusyNow;

  if (started) {
    ++activitySerial_;
    action.activityStarted = true;
    suppressAuto_ = false;
    returnPending_ = false;
    if (mode_ == SmartMode::Auto) {
      if (userApp_ != SmartApp::Buddy) {
        if (!autoOverride_) autoOverride_ = true;
      } else {
        autoOverride_ = false;
      }
    } else if (mode_ == SmartMode::BuddyOnly) {
      buddyOnlyManual_ = false;
    }
  }

  if (connected_) {
    SmartNotificationKind candidate = SmartNotificationKind::None;
    if (state == BuddyState::PermissionRequired || metrics.pendingPermissions > 0) {
      candidate = SmartNotificationKind::Permission;
    } else if (state == BuddyState::UserInputRequired || metrics.pendingQuestions > 0) {
      candidate = SmartNotificationKind::UserInput;
    } else if (state == BuddyState::Error) {
      candidate = SmartNotificationKind::Error;
    } else if (state == BuddyState::Success) {
      candidate = SmartNotificationKind::TaskComplete;
    }

    if (candidate == SmartNotificationKind::None) {
      lastEventKind_ = SmartNotificationKind::None;
      lastEventFocus_[0] = '\0';
      // A completion banner belongs to the transient SUCCESS state (and its
      // bridge TTL). Release the screen once the state leaves SUCCESS so the
      // banner cannot keep the underlying view frozen indefinitely.
      if (notificationVisible_ &&
          notificationKind_ == SmartNotificationKind::TaskComplete) {
        notificationVisible_ = false;
        notificationKind_ = SmartNotificationKind::None;
        action.notificationCleared = true;
      }
    } else {
      bool isNew = candidate != lastEventKind_;
      if (!isNew && focusKnown && focusKey[0] != '\0' && lastEventFocus_[0] != '\0' &&
          strcmp(focusKey, lastEventFocus_) != 0) {
        isNew = true;
      }
      if (isNew) {
        lastEventKind_ = candidate;
        copyKey(lastEventFocus_, focusKey);
        notificationKind_ = candidate;
        notificationVisible_ = true;
        ++notificationSerial_;
        action.notificationRaised = true;
      } else if (focusKnown && focusKey[0] != '\0' && lastEventFocus_[0] == '\0') {
        // The first sessions frame often follows the state snapshot. Upgrade
        // the dedup key without presenting the same event twice.
        copyKey(lastEventFocus_, focusKey);
      }
    }
  }

  // STATE and SESSIONS arrive separately. Wait for agreement before clearing
  // a prompt or returning from an automatic switch.
  const bool closed = connected_ && board.allDetached() && !busyNow &&
                      (state == BuddyState::Idle || state == BuddyState::Offline) &&
                      !metrics.pendingPermissions && !metrics.pendingQuestions;
  if (closed && notificationVisible_) {
    dismissNotification();
    action.notificationCleared = true;
  }
  const bool stableRest = !connected_ || (state == BuddyState::Idle && !busyNow);
  if (mode_ == SmartMode::Auto && autoOverride_) {
    if (closed) {
      autoOverride_ = false;
      returnPending_ = false;
    } else if (stableRest) {
      if (!returnPending_) {
        returnPending_ = true;
        restSince_ = now;
      }
      if (now - restSince_ >= kSmartAutoReturnMs) {
        autoOverride_ = false;
        returnPending_ = false;
      }
    } else {
      returnPending_ = false;
    }
  } else {
    returnPending_ = false;
  }

  const SmartApp target = desiredApp();
  if (appVisible && target != displayed_) {
    action.switchApp = true;
    action.app = target;
    displayed_ = target;
  }
  return action;
}

}  // namespace buddy
