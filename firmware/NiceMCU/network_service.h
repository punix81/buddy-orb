#pragma once

#include "candles.h"
#include "status.h"

struct DashboardSnapshot {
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
