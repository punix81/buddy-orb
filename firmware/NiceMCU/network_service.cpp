#include "console_log.h"
#include "network_service.h"

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "app.h"
#include "crypto_preferences.h"
#include "logic.h"
#include "service.h"
#include "state.h"

namespace {

std::atomic<bool> weatherActive{false};
constexpr uint32_t REFRESH_MS = 300000;
QueueHandle_t fileSnapshots = nullptr;
uint32_t versionPubliee = 0;
uint32_t debutConnexionMs = 0;

const Crypto* trouverCrypto(const char* id) {
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    if (strcmp(cryptos[i].id, id) == 0) {
      return &cryptos[i];
    }
  }
  return nullptr;
}

void publierSnapshot(StorageIssue stockage) {
  DashboardSnapshot s;
  s.weather.reading = meteo;
  s.weather.failed = echecsMeteo != 0;
  s.weather.zoneValid = fuseau.valide;
  s.weather.fullRule = fuseau.regleComplete;
  s.weather.zoneReceived = fuseau.recuMs;
  strlcpy(s.weather.place, config.lieu, sizeof(s.weather.place));
  s.version = ++versionPubliee;
  s.stockage = stockage;
  s.wifiConfiguree = config.wifiConfiguree;

  const Crypto* btc = trouverCrypto("bitcoin");
  const Crypto* eth = trouverCrypto("ethereum");
  s.btcDisponible = btc != nullptr && cryptoDisponible(*btc);
  s.ethDisponible = eth != nullptr && cryptoDisponible(*eth);

  s.btcUsd = btc != nullptr ? btc->usd : 0.0;
  s.ethUsd = eth != nullptr ? eth->usd : 0.0;
  s.btcChf = btc != nullptr ? btc->chf : 0.0;
  s.ethChf = eth != nullptr ? eth->chf : 0.0;
  s.btcVariationValide = btc != nullptr && btc->variationValide;
  s.ethVariationValide = eth != nullptr && eth->variationValide;
  s.btcVariation = btc != nullptr ? btc->variation24h : 0.0;
  s.ethVariation = eth != nullptr ? eth->variation24h : 0.0;
  s.btcQuantite = config.quantiteBitcoin;
  s.ethQuantite = config.quantiteEthereum;

  s.source[0] = btc ? btc->sourceTimestamp : 0;
  s.source[1] = eth ? eth->sourceTimestamp : 0;
  strlcpy(s.etat, cryptoEtat, sizeof(s.etat));

  if (fileSnapshots != nullptr) {
    xQueueOverwrite(fileSnapshots, &s);
  }
}

QueueHandle_t queues[2]{};

NetworkService service;
void tacheReseau(void*) {
  demarrerWiFi();
  const Crypto* assets[] = {trouverCrypto("bitcoin"), trouverCrypto("ethereum")};
  static History saved[2];
  bool spotReceived = false;
  uint32_t pausedAt = 0, pause = 0;
  uint32_t lastChart = 0, interval = 0;
  int asset = 0;
  StorageIssue stockage = storageInitialIssue(storageStatus());
  uint32_t dernierControleMs = millis();
  publierSnapshot(stockage);
  for (;;) {
    // Les E/S SD restent hors de la boucle tactile. Une requete HTTPS en cours
    // peut retarder ce controle ; aucune ecriture ni remontage automatique.
    if (millis() - dernierControleMs >= 5000) {
      dernierControleMs = millis();
      const StorageIssue nouveau = storageProbe();
      if (nouveau != stockage) {
        stockage = nouveau;
        publierSnapshot(stockage);
      }
    }
    if (!config.wifiConfiguree) {
      strlcpy(cryptoEtat, "WIFI NON CONFIGURE", sizeof(cryptoEtat));
      publierSnapshot(stockage);
      vTaskDelay(pdMS_TO_TICKS(5000));
      continue;
    }

    // CoinGecko backoff also applies to charts, but not to Open-Meteo.
    const uint32_t now = millis();
    const bool paused = now - pausedAt < pause;
    const uint32_t elapsed = now - cryptoDerniereTentativeMs;
    if (weatherActive.load() && requeteMeteoAutorisee(now) &&
        (paused || (cryptoTentativeFaite && elapsed < cryptoDelaiTentativeMs &&
                    cryptoDelaiTentativeMs - elapsed > 15000)) &&
        WiFi.status() == WL_CONNECTED && heureSynchronisee()) {
      recupererMeteo();
      publierSnapshot(stockage);
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (paused) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    pause = 0;
    const uint32_t tentativeAvant = cryptoDerniereTentativeMs;
    const uint32_t sources[] = {assets[0] ? assets[0]->sourceTimestamp : 0,
                                assets[1] ? assets[1]->sourceTimestamp : 0};
    const bool ok = recupererCryptos();
    const bool tentative = cryptoDerniereTentativeMs != tentativeAvant;
    if (ok) {
      // Le tableau de bord rafraichit toutes les cinq minutes apres un succes.
      cryptoDelaiTentativeMs = REFRESH_MS;
      spotReceived = true;
      // An omitted asset in a partial response keeps its old source timestamp.
      for (unsigned i = 0; i < 2; ++i) {
        const Crypto* asset = assets[i];
        if (asset && asset->sourceTimestamp > sources[i] && cryptoDisponible(*asset))
          observeCryptoPrice(static_cast<CryptoAsset>(i), asset->chf, asset->sourceTimestamp);
      }
    }
    if (ok || tentative) {
      publierSnapshot(stockage);
    }
    // Stagger the two histories. Spot quotes and their backoff take priority.
    if (!tentative && spotReceived && !cryptoErreurReseau &&
        millis()-lastChart >= interval && WiFi.status() == WL_CONNECTED &&
        heureSynchronisee() && millis()-cryptoDerniereTentativeMs < REFRESH_MS-30000) {
      History& h = saved[asset];
      int code = fetchHistory(asset == 0, h, pause);
      pausedAt = millis();
      h.record(code);
      h.expire(time(nullptr));
      xQueueOverwrite(queues[asset], &h);
      asset ^= 1;
      lastChart = pausedAt;
      interval = asset ? 5000UL : 1795000UL;
      BUDDY_LOG(printf("Reseau: pile libre min %u, heap min %u, bloc max %u octets.\n",
                    unsigned(uxTaskGetStackHighWaterMark(nullptr)),
                    unsigned(ESP.getMinFreeHeap()), unsigned(ESP.getMaxAllocHeap())));
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

}  // namespace

WifiState wifiEtat(const DashboardSnapshot& s) {
  if (!s.wifiConfiguree) return WifiState::NotConfigured;
  if (WiFi.status() == WL_CONNECTED) return WifiState::Connected;
  if (millis() - debutConnexionMs < 15000) return WifiState::Connecting;
  return WifiState::Disconnected;
}

void setWeatherActive(bool active) {
  weatherActive.store(active);
}

void startNetworkService() {
  static bool prepared = false;
  if (!prepared) {
    assurerCryptosDashboard();
    loadCryptoPreferences();
    prepared = true;
  }
  service.start(millis(), fileSnapshots, queues,
    [](bool chart) { return xQueueCreate(1, chart ? sizeof(History) : sizeof(DashboardSnapshot)); },
    [] {
      debutConnexionMs = millis();
      // Share CPU 0 with IDLE0 even while the HTTPS client polls for data.
      return xTaskCreatePinnedToCore(tacheReseau, "crypto", 16384, nullptr, tskIDLE_PRIORITY,
                                     nullptr, 0) == pdPASS;
    },
    [](QueueHandle_t q) { vQueueDelete(q); });
}

bool networkFailed() {
  return service.failed;
}

bool latestSnapshot(DashboardSnapshot& snapshot) {
  return fileSnapshots && xQueuePeek(fileSnapshots, &snapshot, 0) == pdTRUE;
}

bool receiveHistory(int asset, History& history) {
  return queues[asset] && xQueueReceive(queues[asset], &history, 0) == pdTRUE;
}
