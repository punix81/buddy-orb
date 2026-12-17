#include <Arduino.h>
#include "clock_weather.h"
#include "dashboard_draw.h"
#include "display.h"
#include "network_service.h"
#include "app.h"
#include "weather_art.h"

namespace {
// Keep the previous text so only changed strips cross the SPI bus.
struct Line {
  int16_t x, y, w, h;
  uint16_t ink, background;
  TextSize size;
  char previous[48]{};

  void draw(const char* text, bool force) {
    if (!force && strcmp(previous, text) == 0) return;
    snprintf(previous, sizeof(previous), "%s", text);
    texteAjuste(previous, x, y, w, h, ink, background, size, TextAlign::Center);
  }
};

Line place{68, 4, 184, 28, BLANC, FOND, TextSize::Small};
Line calendar{12, 105, 182, 14, BLANC, 0x0844, TextSize::Default};
Line temperature{73, 161, 98, 28, BLANC, FOND, TextSize::Medium};
Line feelsLike{73, 191, 98, 18, GRIS, FOND, TextSize::Default};
Line condition{180, 162, 132, 25, CYAN, FOND, TextSize::Small};
Line age{180, 191, 132, 18, GRIS, FOND, TextSize::Default};
Line status{12, 218, 296, 18, AMBRE, FOND, TextSize::Default};
uint32_t lastPoll;

void refresh(bool force) {
  if (!force && millis() - lastPoll < 200) return;
  DashboardSnapshot snapshot;
  const bool ready = latestSnapshot(snapshot);
  const uint32_t now = millis();
  lastPoll = now;
  const auto& weather = snapshot.weather;
  const auto& reading = weather.reading;
  place.draw(weather.place[0] ? weather.place : "Clock & Weather", force);

  const time_t utc = time(nullptr);
  struct tm local;
  char text[48];
  const bool synced = heureSynchronisee();
  if (synced && weather.hasTimeZone(now) && localtime_r(&utc, &local)) {
    strftime(text, sizeof(text), "%H%M%S", &local);
    weatherArt::timeDigits(text, force);
    static const char* days[] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
    char date[32];
    strftime(date, sizeof(date), "%d/%m/%Y   UTC%z", &local);
    snprintf(text, sizeof(text), "%s %s", days[local.tm_wday], date);
    calendar.draw(text, force);
  } else {
    weatherArt::timeDigits("------", force);
    calendar.draw(synced ? "En attente du fuseau" : "En attente de l'heure", force);
  }

  const bool fresh = weather.fresh(now);
  static int previousCode = -1;
  const int code = fresh ? reading.code : -1;
  if (force || code != previousCode) weatherArt::symbol(code);
  previousCode = code;
  if (fresh) {
    snprintf(text, sizeof(text), "%.1f C", reading.temperature);
    temperature.draw(text, force);
    snprintf(text, sizeof(text), "Ressenti %.1f C", reading.ressenti);
    feelsLike.draw(text, force);
    condition.draw(libelleMeteo(reading.code), force);
    snprintf(text, sizeof(text), "Open-Meteo / %lu min", (unsigned long)((now - reading.recuMs) / 60000));
    age.draw(text, force);
  } else {
    temperature.draw("-- C", force);
    feelsLike.draw("Ressenti --", force);
    condition.draw(reading.valide ? "Releve expire" : "Pas de releve", force);
    age.draw("Open-Meteo", force);
  }

  const WifiState wifi = wifiEtat(snapshot);
  const char* message = "";
  if (networkFailed()) message = "Service reseau indisponible";
  else if (!ready) message = "Demarrage du reseau...";
  else if (snapshot.stockage != StorageIssue::None || wifi != WifiState::Connected)
    message = dashboardStatus(snapshot.stockage, wifi, "").title;
  else if (!synced) message = "Synchronisation NTP...";
  else if (weather.failed) message = "Open-Meteo incomplet / reessai automatique";
  else if (!fresh) message = "Chargement Open-Meteo...";
  status.ink = *message ? AMBRE : CYAN;
  status.draw(*message ? message : "WI-FI  //  CONNECTE     +     HEURE LOCALE", force);
}
}  // namespace

void clockWeatherBegin(bool) {
  tft.fillScreen(FOND);
  for (int x : {4, 258}) {
    tft.fillRect(x, 5, 58, 24, CARTE);
    tft.drawFastHLine(x, 5, 58, FILET);
    tft.drawFastHLine(x, 28, 58, FILET);
    tft.drawFastVLine(x == 4 ? x : x+57, 5, 24, x == 4 ? CYAN : PINK);
  }
  texteAjuste("APPS", 6, 7, 54, 20, CYAN, CARTE, TextSize::Default, TextAlign::Center);
  texteAjuste("DIAG", 260, 7, 54, 20, BLANC, CARTE, TextSize::Default, TextAlign::Center);
  weatherArt::skyline();
  tft.drawFastVLine(175, 164, 41, FILET);
  tft.drawFastHLine(12, 214, 296, FILET);
  refresh(true);
}

void clockWeatherUpdate(const TouchPoint*) {
  refresh(false);
}
