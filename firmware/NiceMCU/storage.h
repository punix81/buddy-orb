#pragma once
#include <stdint.h>

struct StorageStatus {
  bool mounted = false;
  int8_t csPin = -1;
  uint32_t frequency = 0;
  uint64_t cardSizeMB = 0;

  bool configPresent = false;
  bool configReadable = false;
  bool configValid = false;
  uint32_t configBytes = 0;
  char configError[80] = "non verifie";
};

enum class StorageIssue : uint8_t {
  None, CardUnavailable, ConfigMissing, ConfigUnreadable, InvalidJson, InvalidConfig
};

// Lecture seule ; appelee par la tache reseau, jamais par le chemin tactile.
StorageIssue storageProbe();

bool storageBegin(StorageStatus& status);
const StorageStatus& storageStatus();
