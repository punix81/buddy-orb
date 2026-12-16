#include "console_log.h"
#include <Arduino.h>
#include <WiFi.h>
#include "app.h"

void demarrerWiFi() {
  if (!config.wifiConfiguree) {
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(config.ssid, config.motDePasse);

  configTzTime(fuseau.valide ? fuseau.posix : "UTC0", "pool.ntp.org", "time.cloudflare.com");
  BUDDY_LOG(println("WiFi et synchronisation NTP demarres en arriere-plan."));
}

bool assurerWiFi(uint16_t delaiMaxMs) {
  if (!config.wifiConfiguree) {
    return false;
  }

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  WiFi.reconnect();

  uint32_t debut = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - debut < delaiMaxMs
  ) {
    delay(200);
  }

  if (WiFi.status() == WL_CONNECTED) {
    BUDDY_LOG(println("WiFi connecte."));
    return true;
  }

  BUDDY_LOG(println("WiFi indisponible."));
  return false;
}

bool heureSynchronisee() {
  return time(nullptr) > 1700000000;  // Apres 2023 : heure valide.
}

bool assurerHeure(uint16_t delaiMaxMs) {
  if (heureSynchronisee()) {
    return true;
  }

  configTzTime(fuseau.valide ? fuseau.posix : "UTC0",
               "pool.ntp.org", "time.cloudflare.com");

  uint32_t debut = millis();

  while (
    !heureSynchronisee() &&
    millis() - debut < delaiMaxMs
  ) {
    delay(200);
  }

  if (!heureSynchronisee()) {
    BUDDY_LOG(println("Heure NTP indisponible (TLS impossible)."));
    return false;
  }

  BUDDY_LOG(println("Heure NTP synchronisee."));
  return true;
}
