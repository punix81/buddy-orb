#include "../../firmware/NiceMCU/navigation.h"
#include "../../firmware/NiceMCU/crypto_controls.h"
#include "../../firmware/NiceMCU/crypto_preferences.h"
#include "../../firmware/NiceMCU/dashboard.h"
#include "../../firmware/NiceMCU/diagnostic.h"
#include "../../firmware/NiceMCU/network_service.h"
#include "../../firmware/NiceMCU/opencode.h"
#include <Arduino.h>
#include <Preferences.h>
#include <cassert>
#include <cstdio>

uint32_t fakeMs = 1000;
static buddy::SmartBuddy navigationSmart;
static buddy::StateManager navigationModel;
static bool navigationConnected = false;
static int buddyNoticeDraws = 0;
static buddy::SmartNotificationKind buddyNoticeKind = buddy::SmartNotificationKind::None;
static bool navigationMultiVisible = false;
static bool navigationExpandedActive = false;
static int expandedClosed = 0;
buddy::SmartBuddy& buddySmartController() { return navigationSmart; }
const buddy::StateManager& buddyModel() { return navigationModel; }
bool buddyConnected() { return navigationConnected; }
void buddyDrawNotification(buddy::SmartNotificationKind kind) {
  buddyNoticeKind = kind;
  ++buddyNoticeDraws;
}
bool buddyMultiVisible() { return navigationMultiVisible; }
bool buddyExpandedActive() { return navigationExpandedActive; }
void buddyCloseExpanded() { ++expandedClosed; }

namespace {
bool weatherActive;
int weatherDraws, weatherTicks;
int buddyDraws, buddyTicks, dashboardDraws, dashboardTaps, menuDraws, diagTaps, alertDraws, outputs;
bool pending, editing, home = true, networkStarted;

void sample(bool pressed, int16_t x = 0, int16_t y = 0) {
  navigationUpdate({true, pressed, 0, 0, x, y});
}

void tap(int16_t x, int16_t y) {
  sample(true, x, y);
  sample(false);
}
}  // namespace

void setWeatherActive(bool active) { weatherActive = active; }
void clockWeatherBegin(bool) { assert(weatherActive); ++weatherDraws; }
void clockWeatherUpdate(const TouchPoint*) { ++weatherTicks; }
void buddyBegin(bool) { ++buddyDraws; }
void buddyUpdate(const TouchPoint*) { ++buddyTicks; }
void dashboardBegin(bool resetHome) {
  if (resetHome) home = true;
  ++dashboardDraws;
}
void dashboardUpdate(const TouchPoint* point) {
  if (point) ++dashboardTaps;
}
bool dashboardEditing() { return editing; }
bool dashboardHome() { return home; }
void startNetworkService() { networkStarted = true; }
bool networkFailed() { return false; }
void drawApplications() { ++menuDraws; }
void diagnosticBegin(bool touchOk) { assert(touchOk); }
bool diagnosticUpdate(const TouchPoint& point) {
  if (point.pressed) ++diagTaps;
  return point.pressed && point.y == 225;
}
bool takeCryptoAlert(PriceAlert&) {
  if (!pending) return false;
  pending = false;
  return true;
}
void drawPriceAlert(const PriceAlert&) { ++alertDraws; }
bool touchPriceAlert(int16_t, int16_t y) { return y == 190; }

int main() {
  Preferences::nvs.clear();
  navigationBegin(true, false);
  assert(!networkStarted);
  tap(100, 225);
  assert(networkStarted && dashboardDraws == 1);

  sample(true, 20, 15);
  navigationUpdate({});  // A failed read does not release the finger.
  sample(true, 100, 70);
  assert(menuDraws == 1 && dashboardDraws == 1);
  sample(false);
  tap(100, 165);
  assert(dashboardDraws == 1 && dashboardTaps == 0);

  dashboardSetAlertHandler([](const PriceAlert&) { ++outputs; });
  pending = true;
  sample(false);
  tap(30, 15);
  assert(alertDraws == 1 && outputs == 1 && dashboardDraws == 1);
  tap(160, 190);
  assert(menuDraws == 2);
  tap(100, 70);
  assert(dashboardDraws == 2);
  tap(20, 15);
  tap(20, 15);
  assert(menuDraws == 3 && dashboardDraws == 3);

  home = false;
  tap(20, 15);
  assert(dashboardTaps == 1 && menuDraws == 3);
  editing = true;
  pending = true;
  tap(280, 20);
  assert(dashboardTaps == 2 && pending);
  editing = false;
  sample(false);
  assert(alertDraws == 2 && outputs == 2);
  tap(160, 190);
  assert(dashboardDraws == 4 && !home);

  sample(true, 280, 20);
  sample(true, 100, 225);
  assert(diagTaps == 1);
  sample(false);
  tap(100, 225);
  assert(diagTaps == 2 && dashboardDraws == 5 && home);
  tap(20, 15);
  tap(100, 130);
  assert(buddyDraws == 1 && buddyTicks == 1);
  pending = true;
  sample(false);
  assert(alertDraws == 3 && outputs == 3 && buddyTicks == 1);
  tap(160, 190);
  assert(buddyDraws == 2);
  tap(20, 15);
  tap(100, 70);
  assert(dashboardDraws == 6);
  tap(15, 10);
  tap(100, 200);
  assert(weatherActive && weatherDraws == 1 && weatherTicks == 1);
  pending = true;
  sample(false);
  assert(!weatherActive && alertDraws == 4 && weatherTicks == 1);
  tap(160, 190);
  assert(weatherActive && weatherDraws == 2);
  tap(15, 10);
  assert(!weatherActive);
  tap(15, 10);
  assert(weatherActive && weatherDraws == 3);
  tap(280, 20);
  assert(!weatherActive);

  WeatherSnapshot weather;
  assert(!weather.hasTimeZone(0) && !weather.fresh(0));
  weather.zoneValid = weather.reading.valide = true;
  const uint32_t start = UINT32_MAX - 100;
  weather.zoneReceived = weather.reading.recuMs = start;
  assert(weather.hasTimeZone(start + FUSEAU_OFFSET_MAX_MS));
  assert(!weather.hasTimeZone(start + FUSEAU_OFFSET_MAX_MS + 1));
  weather.fullRule = true;
  assert(weather.hasTimeZone(start + FUSEAU_OFFSET_MAX_MS + 1));
  assert(weather.fresh(start + METEO_MAX_AGE_MS));
  assert(!weather.fresh(start + METEO_MAX_AGE_MS + 1));

  // Smart Buddy navigation integration: AUTO switch/restore, Weather return,
  // MANUAL discreet notification with tactile local close, and mode restore.
  Preferences::nvs.clear();
  navigationModel.begin(0);
  navigationModel.setState(buddy::BuddyState::Idle, 0);
  navigationModel.mutableMetrics().sessionsKnown = true;
  navigationModel.mutableMetrics().activeSessions = 0;
  navigationConnected = true;
  fakeMs = 1000;
  navigationBegin(true, true);
  assert(navigationSmart.mode() == buddy::SmartMode::Auto);
  const int baseDashboard = dashboardDraws;
  const int baseBuddy = buddyDraws;
  const int baseWeather = weatherDraws;

  navigationModel.setState(buddy::BuddyState::Working, 1200);
  navigationModel.mutableMetrics().activeSessions = 1;
  fakeMs = 1300;
  sample(false);
  assert(buddyDraws == baseBuddy + 1);
  assert(navigationSmart.displayedApp() == buddy::SmartApp::Buddy);

  navigationModel.setState(buddy::BuddyState::Idle, 2000);
  navigationModel.mutableMetrics().activeSessions = 0;
  fakeMs = 2000;
  sample(false);
  fakeMs = 11999;
  sample(false);
  assert(dashboardDraws == baseDashboard);
  fakeMs = 12000;
  sample(false);
  assert(dashboardDraws == baseDashboard + 1);
  assert(navigationSmart.displayedApp() == buddy::SmartApp::Crypto);

  // Weather -> Buddy -> Weather.
  tap(20, 15);   // APPS
  tap(100, 200); // Clock & Weather
  assert(weatherActive && weatherDraws == baseWeather + 1);
  navigationModel.setState(buddy::BuddyState::Working, 13000);
  navigationModel.mutableMetrics().activeSessions = 1;
  fakeMs = 13100;
  sample(false);
  assert(!weatherActive && buddyDraws == baseBuddy + 2);
  navigationModel.setState(buddy::BuddyState::Idle, 14000);
  navigationModel.mutableMetrics().activeSessions = 0;
  fakeMs = 14000;
  sample(false);
  fakeMs = 24000;
  sample(false);
  assert(weatherActive && weatherDraws == baseWeather + 2);

  // Switch to MANUAL from the Applications header, select Crypto, then verify
  // a permission notification is shown without switching app and closes
  // locally on touch.
  tap(20, 15);  // APPS
  tap(200, 15); // MODE AUTO -> MANUEL
  assert(navigationSmart.mode() == buddy::SmartMode::Manual);
  assert(Preferences::nvs.at("opencode/appMode") == 1);
  tap(100, 70); // Crypto Dashboard row
  assert(!weatherActive && dashboardDraws == baseDashboard + 2);
  const int beforeNoticeDashboard = dashboardDraws;

  navigationModel.setState(buddy::BuddyState::PermissionRequired, 25000);
  navigationModel.mutableMetrics().pendingPermissions = 1;
  navigationModel.mutableMetrics().activeSessions = 1;
  fakeMs = 25100;
  sample(false);
  assert(buddyNoticeDraws == 1 && buddyNoticeKind == buddy::SmartNotificationKind::Permission);
  assert(dashboardDraws == beforeNoticeDashboard);
  fakeMs = 25200;
  sample(false); // repeated snapshot: no second notification
  assert(buddyNoticeDraws == 1);
  tap(BuddyNoticeClose.x + 2, BuddyNoticeClose.y + 2);
  assert(dashboardDraws == beforeNoticeDashboard + 1);
  navigationModel.setState(buddy::BuddyState::Idle, 26000);
  navigationModel.mutableMetrics().pendingPermissions = 0;
  navigationModel.mutableMetrics().activeSessions = 0;
  fakeMs = 26100;
  sample(false);
  assert(buddyNoticeDraws == 1);

  // Reboot restores MANUAL, then BUDDY ONLY forces Buddy on boot.
  navigationBegin(true, true);
  assert(navigationSmart.mode() == buddy::SmartMode::Manual);
  Preferences::nvs["opencode/appMode"] = 2;
  const int beforeBuddyOnly = buddyDraws;
  navigationBegin(true, true);
  assert(navigationSmart.mode() == buddy::SmartMode::BuddyOnly);
  assert(navigationSmart.displayedApp() == buddy::SmartApp::Buddy);
  assert(buddyDraws == beforeBuddyOnly + 1);

  // In the adaptive multi-Buddy view, the header centre closes an expanded
  // session without cycling the mode and the legacy global banner is suppressed.
  navigationExpandedActive = true;
  navigationMultiVisible = true;
  const buddy::SmartMode modeBeforeBack = navigationSmart.mode();
  const int buddyDrawsBeforeBack = buddyDraws;
  fakeMs += 10;
  tap(BuddyModeButton.x + 5, 15);
  assert(expandedClosed == 1);
  assert(buddyDraws == buddyDrawsBeforeBack + 1);
  assert(navigationSmart.mode() == modeBeforeBack);
  navigationExpandedActive = false;

  navigationModel.setState(buddy::BuddyState::PermissionRequired, fakeMs);
  navigationModel.mutableMetrics().pendingPermissions = 1;
  navigationModel.mutableMetrics().activeSessions = 1;
  const int noticesBeforeMulti = buddyNoticeDraws;
  fakeMs += 10;
  sample(false);
  assert(!navigationSmart.notificationVisible());
  assert(buddyNoticeDraws == noticesBeforeMulti);
  navigationModel.setState(buddy::BuddyState::Idle, fakeMs);
  navigationModel.mutableMetrics().pendingPermissions = 0;
  navigationModel.mutableMetrics().activeSessions = 0;
  navigationMultiVisible = false;

  // A completion banner clears itself when the transient SUCCESS state ends,
  // redrawing the underlying view without any touch.
  const int noticesBeforeComplete = buddyNoticeDraws;
  const int buddyBeforeComplete = buddyDraws;
  navigationModel.setState(buddy::BuddyState::Success, fakeMs + 10);
  fakeMs += 10;
  sample(false);
  assert(buddyNoticeDraws == noticesBeforeComplete + 1);
  assert(buddyNoticeKind == buddy::SmartNotificationKind::TaskComplete);
  navigationModel.setState(buddy::BuddyState::Idle, fakeMs + 10);
  fakeMs += 10;
  sample(false);
  assert(!navigationSmart.notificationVisible());
  assert(buddyDraws == buddyBeforeComplete + 1);
  assert(buddyNoticeDraws == noticesBeforeComplete + 1);

  // A permission banner whose prompt was answered in OpenCode also releases
  // the frozen view without any touch.
  const int noticesBeforeResolved = buddyNoticeDraws;
  const int buddyBeforeResolved = buddyDraws;
  navigationModel.setState(buddy::BuddyState::PermissionRequired, fakeMs + 10);
  navigationModel.mutableMetrics().pendingPermissions = 1;
  navigationModel.mutableMetrics().activeSessions = 1;
  fakeMs += 10;
  sample(false);
  assert(buddyNoticeDraws == noticesBeforeResolved + 1);
  assert(buddyNoticeKind == buddy::SmartNotificationKind::Permission);
  navigationModel.setState(buddy::BuddyState::Thinking, fakeMs + 10);
  navigationModel.mutableMetrics().pendingPermissions = 0;
  fakeMs += 10;
  sample(false);
  assert(!navigationSmart.notificationVisible());
  assert(buddyDraws == buddyBeforeResolved + 1);
  assert(buddyNoticeDraws == noticesBeforeResolved + 1);
  puts("OK: NiceMCU navigation, held touches, diagnostics, Clock & Weather and notification priority");
}
