#include <Arduino.h>
#include <SD.h>
#include "app.h"

bool chargerConfiguration() {
  File fichier = SD.open(CONFIG_PATH, FILE_READ);
  if (!fichier) {
    snprintf(configErreur, sizeof(configErreur), "fichier introuvable");
    Serial.println("Configuration absente : animations seules.");
    return false;
  }
  JsonDocument doc;
  DeserializationError erreur = deserializeJson(doc, fichier);
  fichier.close();
  if (erreur) {
    snprintf(configErreur, sizeof(configErreur), "JSON invalide (%s)", erreur.c_str());
    Serial.printf("Configuration : %s.\n", configErreur);
    return false;
  }
  if (!appliquerConfiguration(doc.as<JsonObjectConst>(), configErreur, sizeof(configErreur))) {
    Serial.printf("Configuration : %s.\n", configErreur);
    return false;
  }
  Serial.printf("%s : GIF=%u, meteo=%lu s, heure=%lu s ; %u crypto(s).\n",
                PROJECT_NAME,
                config.bouclesParGif, (unsigned long)(config.dureeMeteoMs / 1000),
                (unsigned long)(config.dureeHeureMs / 1000), nombreCryptos);
  // Les identifiants et mots de passe WiFi ne sont jamais journalises.
  return true;
}
