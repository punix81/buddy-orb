#include "clock_weather.h"
#include "weather_art.h"
#include "dashboard_draw.h"
#include "display.h"
#include "network_service.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <map>

uint32_t fakeMs = 1000;
Adafruit_ST7789 tft;
DashboardSnapshot data;
WifiState wifi = WifiState::Connected;
bool synced = false;
std::map<std::pair<int,int>, std::string> lines;
const std::string& line(int x, int y) { return lines.at({x,y}); }
int draws = 0;
std::string digits;
int symbolCode;
void weatherArt::skyline() {}
void weatherArt::timeDigits(const char* value, bool) { digits = value; }
void weatherArt::symbol(int code) { symbolCode = code; }

bool latestSnapshot(DashboardSnapshot& snapshot) { snapshot = data; return true; }
bool networkFailed() { return false; }
bool heureSynchronisee() { return synced; }
WifiState wifiEtat(const DashboardSnapshot&) { return wifi; }

void texteAjuste(const char* text, int16_t x, int16_t y, int16_t w, int16_t h,
                 uint16_t, uint16_t, TextSize, TextAlign) {
  assert(x >= 0 && y >= 0 && x + w <= 320 && y + h <= 240 && w <= 296 && h <= 38);
  lines[{x,y}] = text;
  ++draws;
}

int main() {
  clockWeatherBegin(true);
  assert(digits == "------" && line(12, 218) == "Synchronisation NTP...");
  const int initial = draws;
  fakeMs += 200;
  clockWeatherUpdate(nullptr);
  assert(initial == draws);
  synced = true;
  data.weather.reading = {true, 8.5f, 6.0f, 61, fakeMs};
  fakeMs += 200;
  clockWeatherUpdate(nullptr);
  assert(digits == "------" && line(73, 161) == "8.5 C" && line(180, 162) == "Pluie" && symbolCode == 61);
  data.weather.zoneValid = true;
  data.weather.fullRule = true;
  wifi = WifiState::Disconnected;
  fakeMs += 60000;
  clockWeatherUpdate(nullptr);
  assert(digits != "------" && line(12, 218) == "Wi-Fi indisponible");
  assert(line(73, 161) == "8.5 C" && line(180, 191) == "Open-Meteo / 1 min");
  fakeMs += METEO_MAX_AGE_MS;
  clockWeatherUpdate(nullptr);
  assert(line(73, 161) == "-- C" && line(73, 191) == "Ressenti --" && line(180, 162) == "Releve expire" && symbolCode == -1);
  assert(digits != "------");
  puts("OK: NiceMCU clock, partial weather, offline cache, expired readings and redraws");
}
