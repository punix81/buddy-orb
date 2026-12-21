#include "navigation.h"

#include <Arduino.h>

#include "crypto_controls.h"
#include "crypto_preferences.h"
#include "dashboard.h"
#include "diagnostic.h"
#include "network_service.h"
#include "opencode.h"
#include "clock_weather.h"
#include "smart_preferences.h"

namespace {

enum class Screen { App, Applications, Diagnostic };
constexpr AppView CryptoView = {dashboardBegin, dashboardUpdate, dashboardEditing, dashboardHome};
constexpr AppView OpenCode = {
  buddyBegin, buddyUpdate, [] { return false; }, [] { return true; }
};
constexpr AppView ClockWeather = {
  clockWeatherBegin, clockWeatherUpdate, [] { return false; }, [] { return true; }
};
const AppView* current = &CryptoView;
Screen active = Screen::App;
bool waitForRelease = false;
bool touchReady = false;
bool held = false;
bool notifying = false;
bool noticeOnScreen = false;
buddy::SmartNotificationKind noticeKind = buddy::SmartNotificationKind::None;
CryptoAlertHandler alertHandler = nullptr;

const AppView* viewFor(buddy::SmartApp app) {
  switch (app) {
    case buddy::SmartApp::Buddy: return &OpenCode;
    case buddy::SmartApp::ClockWeather: return &ClockWeather;
    case buddy::SmartApp::Crypto:
    default: return &CryptoView;
  }
}

buddy::SmartApp appForView(const AppView* view) {
  if (view == &OpenCode) return buddy::SmartApp::Buddy;
  if (view == &ClockWeather) return buddy::SmartApp::ClockWeather;
  return buddy::SmartApp::Crypto;
}

void show(Screen screen, bool resetHome = false) {
  active = screen;
  setWeatherActive(active == Screen::App && current == &ClockWeather);
  switch (active) {
    case Screen::App:
      startNetworkService();
      current->begin(resetHome);
      break;
    case Screen::Applications: drawApplications(); break;
    case Screen::Diagnostic:
      waitForRelease = held;
      diagnosticBegin(touchReady);
      break;
  }
}

void cycleMode(uint32_t now) {
  buddy::SmartBuddy& smart = buddySmartController();
  const buddy::SmartMode next = buddy::nextSmartMode(smart.mode());
  smart.setMode(next, now);
  saveSmartMode(next);
  if (active == Screen::Applications) {
    drawApplications();
    return;
  }
  if (active != Screen::App || current->modal()) return;
  const buddy::SmartAction action = smart.update(now, buddyModel(), buddyConnected(), !notifying);
  if (action.switchApp) current = viewFor(action.app);
  noticeOnScreen = false;
  noticeKind = buddy::SmartNotificationKind::None;
  show(Screen::App, false);
}

}  // namespace

const AppEntry Applications[] = {
  {"Crypto Dashboard", {12, 48, 296, 54}, &CryptoView},
  {"OpenCode Buddy", {12, 110, 296, 54}, &OpenCode},
  {"Clock & Weather", {12, 172, 296, 54}, &ClockWeather}
};

void dashboardSetAlertHandler(CryptoAlertHandler handler) {
  alertHandler = handler;
}

void navigationBegin(bool touchOk, bool bootDashboard) {
  touchReady = touchOk;
  held = false;
  notifying = false;
  noticeOnScreen = false;
  noticeKind = buddy::SmartNotificationKind::None;
  const buddy::SmartMode mode = loadSmartMode();
  const buddy::SmartApp initial = mode == buddy::SmartMode::BuddyOnly
      ? buddy::SmartApp::Buddy : buddy::SmartApp::Crypto;
  buddy::SmartBuddy& smart = buddySmartController();
  smart.begin(millis(), mode, initial);
  current = viewFor(smart.displayedApp());
  show(bootDashboard ? Screen::App : Screen::Diagnostic, true);
}

void navigationUpdate(const TouchPoint& point) {
  const uint32_t now = millis();
  buddy::SmartBuddy& smart = buddySmartController();
  const bool modal = active == Screen::App && current->modal();
  const bool smartUi = active == Screen::App && !notifying && !modal;
  const buddy::SmartAction smartAction =
      smart.update(now, buddyModel(), buddyConnected(), smartUi);
  // In the adaptive multi-Buddy view, per-session borders carry independent
  // notifications; do not cover the grid with the legacy global banner.
  if (active == Screen::App && current == &OpenCode && buddyMultiVisible() &&
      smart.notificationVisible()) {
    smart.dismissNotification();
  }

  if (networkFailed()) startNetworkService();
  const bool tap = point.readOk && point.pressed && !held;
  if (point.readOk) held = point.pressed;

  if (notifying) {
    if (tap && touchPriceAlert(point.x, point.y)) {
      notifying = false;
      show(active);
    }
    return;
  }

  if (active == Screen::Diagnostic) {
    // A finger held over DIAG must not validate a diagnostic corner on entry.
    if (waitForRelease) {
      if (held) return;
      waitForRelease = false;
    }
    if (diagnosticUpdate(point)) {
      const buddy::SmartApp target = smart.desiredApp();
      current = viewFor(target);
      smart.setDisplayedApp(target);
      show(Screen::App, true);
    }
    return;
  }

  if (active == Screen::App && current->modal()) {
    current->update(tap ? &point : nullptr);
    return;
  }

  if (active == Screen::App) {
    bool switched = false;
    if (smartAction.switchApp) {
      const AppView* target = viewFor(smartAction.app);
      if (current != target) {
        current = target;
        show(Screen::App, false);
      }
      noticeOnScreen = false;
      noticeKind = buddy::SmartNotificationKind::None;
      switched = true;
    }
    if (noticeOnScreen && !smart.notificationVisible()) {
      noticeOnScreen = false;
      noticeKind = buddy::SmartNotificationKind::None;
      show(Screen::App, false);
      return;
    }
    if (smart.notificationVisible()) {
      const buddy::SmartNotificationKind kind = smart.notificationKind();
      if (!noticeOnScreen || noticeKind != kind || switched) {
        buddyDrawNotification(kind);
        noticeOnScreen = true;
        noticeKind = kind;
      }
      if (tap && BuddyNoticeClose.contient(point.x, point.y)) {
        if (smart.dismissNotification()) {
          noticeOnScreen = false;
          noticeKind = buddy::SmartNotificationKind::None;
          show(Screen::App, false);
        }
        return;
      }
      return;
    }
    if (switched) return;
  }

  PriceAlert alert;
  if (takeCryptoAlert(alert)) {
    notifying = true;
    setWeatherActive(false);
    drawPriceAlert(alert);
    if (alertHandler) alertHandler(alert);
    return;
  }

  if (active == Screen::Applications) {
    if (!tap) return;
    if (AppsButton.contient(point.x, point.y)) {
      show(Screen::App);
      return;
    }
    if (AppsModeButton.contient(point.x, point.y)) {
      cycleMode(now);
      return;
    }
    for (const auto& app : Applications) {
      if (app.view && app.bounds.contient(point.x, point.y)) {
        smart.onManualAppSelected(appForView(app.view), now);
        current = app.view;
        show(Screen::App);
        return;
      }
    }
    return;
  }

  if (tap && current == &OpenCode && BuddyModeButton.contient(point.x, point.y)) {
    if (buddyExpandedActive()) {
      buddyCloseExpanded();
      show(Screen::App, false);
    } else {
      cycleMode(now);
    }
  } else if (tap && DiagButton.contient(point.x, point.y)) {
    show(Screen::Diagnostic);
  } else if (tap && current->home() && AppsButton.contient(point.x, point.y)) {
    show(Screen::Applications);
  } else {
    current->update(tap ? &point : nullptr);
  }
}
