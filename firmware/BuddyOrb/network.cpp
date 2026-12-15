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
  Serial.println("WiFi et synchronisation NTP demarres en arriere-plan.");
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
    Serial.println("WiFi connecte.");
    return true;
  }

  Serial.println("WiFi indisponible.");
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
    Serial.println("Heure NTP indisponible (TLS impossible).");
    return false;
  }

  Serial.println("Heure NTP synchronisee.");
  return true;
}
