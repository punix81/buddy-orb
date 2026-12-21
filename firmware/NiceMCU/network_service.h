#pragma once

#include "candles.h"
#include "status.h"
#include "models.h"

struct WeatherSnapshot {
  Meteo reading;
  bool failed = false;
  bool zoneValid = false;
  bool fullRule = false;
  uint32_t zoneReceived = 0;
  char place[sizeof(Configuration::lieu)]{};

  bool hasTimeZone(uint32_t now) const {
    return zoneValid && (fullRule || now - zoneReceived <= FUSEAU_OFFSET_MAX_MS);
  }
  bool fresh(uint32_t now) const {
    return reading.valide && now - reading.recuMs <= METEO_MAX_AGE_MS;
  }
};

void setWeatherActive(bool active);

struct DashboardSnapshot {
  WeatherSnapshot weather;
  uint32_t version = 0;
  StorageIssue stockage = StorageIssue::None;
  bool wifiConfiguree = false;
  bool btcDisponible = false;
  bool ethDisponible = false;
  bool btcVariationValide = false;
  bool ethVariationValide = false;
  double btcUsd = 0.0;
  double ethUsd = 0.0;
  double btcChf = 0.0;
  double ethChf = 0.0;
  double btcQuantite = -1.0;
  double ethQuantite = -1.0;
  double btcVariation = 0.0;
  double ethVariation = 0.0;
  uint32_t source[2]{};
  char etat[24] = "";
};

void startNetworkService();
bool networkFailed();
WifiState wifiEtat(const DashboardSnapshot& snapshot);
bool latestSnapshot(DashboardSnapshot& snapshot);
bool receiveHistory(int asset, History& history);
