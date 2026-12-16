#include "console_log.h"
#include "storage.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <SPI.h>

#include "board_config.h"
#include "logic.h"
#include "state.h"
#include "status.h"

namespace {

// Bus SPI2/HSPI distinct du bus VSPI de l'ecran.
SPIClass sdSPI(HSPI);
StorageStatus statutGlobal;

void fermerBus() {
  SD.end();
  sdSPI.end();
}

bool monterCarte(StorageStatus& status) {
  const int8_t broches[] = {board::kSdCsIntegrated, board::kSdCsExternal};
  const uint32_t frequences[] = {board::kSdHz, board::kSdHzFallback};

  for (const int8_t cs : broches) {
    for (const uint32_t frequence : frequences) {
      sdSPI.begin(board::kSdClock, board::kSdMiso, board::kSdMosi, cs);
      if (SD.begin(cs, sdSPI, frequence)) {
        status.mounted = true;
        status.csPin = cs;
        status.frequency = frequence;
        status.cardSizeMB = SD.cardSize() / (1024ULL * 1024ULL);
        BUDDY_LOG(printf("microSD : montee sur CS=%d a %lu Hz (%llu Mo).\n",
                      cs, (unsigned long)frequence,
                      (unsigned long long)status.cardSizeMB));
        return true;
      }
      BUDDY_LOG(printf("microSD : echec CS=%d a %lu Hz.\n",
                    cs, (unsigned long)frequence));
      fermerBus();
    }
  }
  return false;
}

void lireConfiguration(StorageStatus& status) {
  if (!SD.exists("/config.json")) {
    status.configPresent = false;
    snprintf(status.configError, sizeof(status.configError), "absent");
    BUDDY_LOG(println("Configuration : /config.json absent."));
    return;
  }

  status.configPresent = true;
  File fichier = SD.open("/config.json", FILE_READ);
  if (!fichier) {
    status.configReadable = false;
    snprintf(status.configError, sizeof(status.configError), "inaccessible");
    BUDDY_LOG(println("Configuration : /config.json present mais inaccessible."));
    return;
  }

  status.configBytes = static_cast<uint32_t>(fichier.size());
  if (status.configBytes == 0) {
    status.configReadable = false;
    snprintf(status.configError, sizeof(status.configError), "fichier vide");
    fichier.close();
    BUDDY_LOG(println("Configuration : /config.json vide."));
    return;
  }

  JsonDocument doc;
  const DeserializationError erreur = deserializeJson(doc, fichier);
  fichier.close();

  status.configReadable = true;
  if (erreur) {
    status.configValid = false;
    snprintf(status.configError, sizeof(status.configError),
             "JSON %s", erreur.c_str());
    BUDDY_LOG(printf("Configuration : JSON invalide (%s).\n", erreur.c_str()));
    return;
  }

  status.configValid = appliquerConfiguration(
    doc.as<JsonObjectConst>(), configErreur, sizeof(configErreur));
  if (status.configValid) {
    snprintf(status.configError, sizeof(status.configError), "ok");
    BUDDY_LOG(printf("Configuration : /config.json lisible (%lu octets), %u crypto(s), WiFi %s.\n",
                  (unsigned long)status.configBytes, (unsigned)nombreCryptos,
                  config.wifiConfiguree ? "configure (SSID masque)" : "non configure"));
  } else {
    snprintf(status.configError, sizeof(status.configError), "%s", configErreur);
    BUDDY_LOG(printf("Configuration : refusee (%s).\n", configErreur));
  }
}

}  // namespace

bool storageBegin(StorageStatus& status) {
  statutGlobal = StorageStatus{};
  if (!monterCarte(statutGlobal)) {
    snprintf(statutGlobal.configError, sizeof(statutGlobal.configError), "SD non montee");
    BUDDY_LOG(println("microSD : aucune carte montee sur CS=5/27 (10/4 MHz)."));
    status = statutGlobal;
    return false;
  }

  lireConfiguration(statutGlobal);
  status = statutGlobal;
  return true;
}

const StorageStatus& storageStatus() {
  return statutGlobal;
}

StorageIssue storageProbe() {
  if (!statutGlobal.mounted) return StorageIssue::CardUnavailable;
  // cardType() est un etat memorise : une vraie lecture detecte aussi un retrait.
  uint8_t secteur[512];
  if (!SD.readRAW(secteur, 0)) return StorageIssue::CardUnavailable;
  if (!SD.exists("/config.json")) return StorageIssue::ConfigMissing;
  File fichier = SD.open("/config.json", FILE_READ);
  if (!fichier || fichier.read() < 0) return StorageIssue::ConfigUnreadable;
  // La configuration active reste celle du demarrage. Un fichier corrige
  // necessite un redemarrage ; ne pas recharger les quantites ou le Wi-Fi ici.
  return storageInitialIssue(statutGlobal);
}
