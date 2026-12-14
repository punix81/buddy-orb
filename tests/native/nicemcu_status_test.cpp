#include <cassert>
#include <cstdio>
#include <cstring>
#include "../../firmware/NiceMCU/status.h"

int main() {
  StorageStatus s;
  // Un fichier invalide doit expliquer aussi l'absence de Wi-Fi.
  assert(storageInitialIssue(s) == StorageIssue::CardUnavailable);
  s.mounted = true;
  assert(storageInitialIssue(s) == StorageIssue::ConfigMissing);
  s.configPresent = true;
  assert(storageInitialIssue(s) == StorageIssue::ConfigUnreadable);
  s.configReadable = true;
  std::strcpy(s.configError, "JSON InvalidInput");
  assert(storageInitialIssue(s) == StorageIssue::InvalidJson);
  std::strcpy(s.configError, "coordonnees numeriques requises");
  assert(storageInitialIssue(s) == StorageIssue::InvalidConfig);
  s.configValid = true;
  assert(storageInitialIssue(s) == StorageIssue::None);

  const StorageIssue issues[] = {StorageIssue::CardUnavailable, StorageIssue::ConfigMissing,
    StorageIssue::ConfigUnreadable, StorageIssue::InvalidJson, StorageIssue::InvalidConfig};
  const WifiState wifiStates[] = {WifiState::NotConfigured, WifiState::Connecting,
    WifiState::Disconnected, WifiState::Connected};
  for (auto issue : issues) {
    for (auto wifi : wifiStates) {
      const auto m = dashboardStatus(issue, wifi, "OK");
      assert(m.alert && m.storageFault);
      assert(std::strlen(m.title) && std::strlen(m.action));
      assert(std::strstr(m.action, "redemarrer") || std::strstr(m.action, "Diag"));
    }
  }
  const auto json = dashboardStatus(StorageIssue::InvalidJson, WifiState::NotConfigured, "");
  assert(std::strcmp(json.title, "JSON invalide") == 0);
  const auto connecting = dashboardStatus(StorageIssue::None, WifiState::Connecting, "");
  assert(!connecting.alert && !connecting.storageFault);
  const auto disconnected = dashboardStatus(StorageIssue::None, WifiState::Disconnected, "OK");
  assert(disconnected.alert && !disconnected.storageFault);
  assert(std::strstr(disconnected.title, "Wi-Fi"));
  const auto missingWifi = dashboardStatus(StorageIssue::None, WifiState::NotConfigured, "");
  assert(missingWifi.alert && std::strstr(missingWifi.action, "config.json"));
  const auto ntp = dashboardStatus(StorageIssue::None, WifiState::Connected, "RESEAU / HEURE");
  assert(ntp.alert && std::strstr(ntp.title, "Heure"));
  const auto api = dashboardStatus(StorageIssue::None, WifiState::Connected, "HTTP 429");
  assert(api.alert && std::strstr(api.title, "cours"));
  const auto partial = dashboardStatus(StorageIssue::None, WifiState::Connected, "REPONSE PARTIELLE");
  assert(partial.alert && std::strstr(partial.title, "partiels"));
  const auto recovered = dashboardStatus(StorageIssue::None, WifiState::Connected, "OK");
  assert(!recovered.alert && !recovered.storageFault && !recovered.title[0]);
  puts("OK: NiceMCU SD/config priority, JSON vs config errors, Wi-Fi, NTP, API and recovery");
}
