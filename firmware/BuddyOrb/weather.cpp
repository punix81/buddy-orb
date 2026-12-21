#include <Arduino.h>
#include <WiFi.h>
#include "http_body.h"
#include "app.h"
#include "console_log.h"
#if defined(BUDDY_TARGET_NICEMCU) && BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif
#include <WiFiClientSecure.h>
#include "certificates.h"

// La meteo et le fuseau partagent le meme cache et le meme recul apres erreur.
bool recupererMeteo() {
  if (!requeteMeteoAutorisee(millis())) return false;
  auto echec = []() { terminerRequeteMeteo(false, millis()); return false; };
  if (!assurerWiFi(5000) || !assurerHeure(8000)) return echec();
#if defined(BUDDY_TARGET_NICEMCU) && BUDDY_MEMORY_DIAG
  memoryDiag::Request measure("weather");
#endif
  char url[256];
  snprintf(url, sizeof(url),
    "https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f"
    "&current=temperature_2m,apparent_temperature,weather_code&timezone=auto",
    config.latitude, config.longitude);
  WiFiClientSecure client;
  client.setCACert(CA_ISRG);
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(5000);
  if (!http.begin(client, url)) return echec();
  int codeHTTP = http.GET();
  if (codeHTTP != HTTP_CODE_OK) {
    BUDDY_LOG(printf("Open-Meteo : echec HTTP (%d).\n", codeHTTP));
    http.end();
    return echec();
  }
  const char* charge = readJsonBody(http);
  http.end();
  JsonDocument doc;
  if (deserializeJson(doc, charge) || !doc.is<JsonObject>()) {
    BUDDY_LOG(println("Open-Meteo : reponse JSON invalide."));
    return echec();
  }
  bool zoneRecue = memoriserFuseauHoraire(doc.as<JsonObjectConst>(), time(nullptr), millis());
  bool meteoRecue = appliquerMeteo(doc["current"].as<JsonObjectConst>(), millis());
  terminerRequeteMeteo(zoneRecue && meteoRecue, millis());
  if (zoneRecue) BUDDY_LOG(printf("Heure : fuseau %s (%s).\n", fuseau.nom, fuseau.posix));
  if (meteoRecue) BUDDY_LOG(printf("Meteo : %.1f C (ressenti %.1f C), code %d.\n",
                               meteo.temperature, meteo.ressenti, meteo.code));
  return zoneRecue || meteoRecue;
}

bool meteoDisponible() {
  return meteo.valide && millis() - meteo.recuMs <= METEO_MAX_AGE_MS;
}

#ifndef BUDDY_TARGET_NICEMCU
bool afficherMeteoTransition() {
  if (!config.wifiConfiguree || config.dureeMeteoMs == 0) return false;
  if (!meteo.valide || millis() - meteo.recuMs >= METEO_CACHE_MAX_MS) recupererMeteo();
  // Une panne reseau ne masque pas un releve encore valable.
  if (!meteoDisponible()) return false;
  afficherMeteo();
  uint32_t debut = millis();
  while (millis() - debut < config.dureeMeteoMs) {
    if (boutonTactilePresse()) return true;
    delay(TOUCH_POLL_MS);
  }
  return false;
}
#endif
