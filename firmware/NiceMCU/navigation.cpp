#include "navigation.h"

#include "crypto_controls.h"
#include "crypto_preferences.h"
#include "dashboard.h"
#include "diagnostic.h"
#include "network_service.h"
#include "opencode.h"
#include "clock_weather.h"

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
CryptoAlertHandler alertHandler = nullptr;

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
  current = &CryptoView;
  show(bootDashboard ? Screen::App : Screen::Diagnostic, true);
}

void navigationUpdate(const TouchPoint& point) {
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
      current = &CryptoView;
      show(Screen::App, true);
    }
    return;
  }

  if (active == Screen::App && current->modal()) {
    current->update(tap ? &point : nullptr);
    return;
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
    for (const auto& app : Applications) {
      if (app.view && app.bounds.contient(point.x, point.y)) {
        current = app.view;
        show(Screen::App);
        return;
      }
    }
    return;
  }

  if (tap && DiagButton.contient(point.x, point.y)) {
    show(Screen::Diagnostic);
  } else if (tap && current->home() && AppsButton.contient(point.x, point.y)) {
    show(Screen::Applications);
  } else {
    current->update(tap ? &point : nullptr);
  }
}
