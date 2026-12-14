#pragma once

#include <string.h>
#include "storage.h"

// Politique d'affichage sans dependance au materiel : une erreur SD/config
// prime sur l'absence de Wi-Fi qu'elle peut provoquer.
inline StorageIssue storageInitialIssue(const StorageStatus& s) {
  if (!s.mounted) return StorageIssue::CardUnavailable;
  if (!s.configPresent) return StorageIssue::ConfigMissing;
  if (!s.configReadable) return StorageIssue::ConfigUnreadable;
  if (!s.configValid) return strncmp(s.configError, "JSON ", 5) == 0
    ? StorageIssue::InvalidJson : StorageIssue::InvalidConfig;
  return StorageIssue::None;
}

enum class WifiState { NotConfigured, Connecting, Disconnected, Connected };

struct StatusMessage {
  const char* title;
  const char* action;
  bool alert;
  bool storageFault;
};

inline StatusMessage dashboardStatus(StorageIssue storage, WifiState wifi,
                                      const char* cours) {
  switch (storage) {
    case StorageIssue::CardUnavailable:
      return {"Carte SD indisponible", "Verifier la SD puis redemarrer", true, true};
    case StorageIssue::ConfigMissing:
      return {"config.json absent", "Ajouter config.json puis redemarrer", true, true};
    case StorageIssue::ConfigUnreadable:
      return {"config.json illisible", "Verifier le fichier puis redemarrer", true, true};
    case StorageIssue::InvalidJson:
      return {"JSON invalide", "Corriger config.json puis redemarrer", true, true};
    case StorageIssue::InvalidConfig:
      return {"Configuration invalide", "Verifier config.json - details dans Diag", true, true};
    case StorageIssue::None:
      break;
  }
  switch (wifi) {
    case WifiState::NotConfigured:
      return {"Wi-Fi non configure", "Renseigner le Wi-Fi dans config.json", true, false};
    case WifiState::Connecting:
      return {"Connexion Wi-Fi...", "Connexion en cours", false, false};
    case WifiState::Disconnected:
      return {"Wi-Fi indisponible", "Verifier le reseau et le mot de passe", true, false};
    case WifiState::Connected:
      break;
  }
  if (strcmp(cours, "RESEAU / HEURE") == 0)
    return {"Heure reseau indisponible", "Reessai automatique - voir Diag", true, false};
  if (strcmp(cours, "REPONSE PARTIELLE") == 0)
    return {"Cours partiels", "Reessai automatique - voir Diag", true, false};
  if (!cours[0] || strcmp(cours, "ATTENTE RESEAU") == 0)
    return {"Chargement des cours...", "Recuperation des cours en cours", false, false};
  if (strcmp(cours, "OK") != 0)
    return {"Service cours indisponible", "Reessai automatique - voir Diag", true, false};
  return {"", "", false, false};
}
