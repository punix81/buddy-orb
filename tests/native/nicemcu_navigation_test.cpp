#include "../../firmware/NiceMCU/navigation.h"
#include "../../firmware/NiceMCU/crypto_controls.h"
#include "../../firmware/NiceMCU/crypto_preferences.h"
#include "../../firmware/NiceMCU/dashboard.h"
#include "../../firmware/NiceMCU/diagnostic.h"
#include "../../firmware/NiceMCU/network_service.h"
#include "../../firmware/NiceMCU/opencode.h"
#include <cassert>
#include <cstdio>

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
  puts("OK: NiceMCU navigation, held touches, diagnostics, Clock & Weather and notification priority");
}
