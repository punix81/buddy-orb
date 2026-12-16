#include <Arduino.h>

#include "board_config.h"
#include "crypto_preferences.h"
#include "dashboard.h"
#include "diagnostic.h"
#include "display.h"
#include "logic.h"
#include "storage.h"
#include "touch.h"
#if BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif

namespace {

enum class Mode {
  Diagnostic,
  Dashboard
};

Mode mode = Mode::Diagnostic;
bool tactileOk = false;
bool dashboardInitialise = false;

void ouvrirDashboard() {
  if (!dashboardInitialise) {
    assurerCryptosDashboard();
    loadCryptoPreferences();
    dashboardInitialise = true;
  }
  dashboardStartNetwork();
  dashboardBegin();
  mode = Mode::Dashboard;
}

void ouvrirDiagnostic() {
  diagnosticBegin(tactileOk);
  mode = Mode::Diagnostic;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("====================================");
  Serial.println("Buddy Orb - NiceMCU-32S-DEV_2.8IPS");
  Serial.println("Diagnostic + tableau de bord crypto");
  Serial.println("====================================");

  displayBegin();
  tactileOk = touchBegin();

  StorageStatus stockage;
  storageBegin(stockage);
#if BUDDY_MEMORY_DIAG
  Serial.printf("MEM psram=%u\n", ESP.getPsramSize());
#endif

#if BUDDY_BOOT_DASHBOARD
  ouvrirDashboard();
#else
  ouvrirDiagnostic();
#endif
#if BUDDY_MEMORY_DIAG
  memoryDiag::report("setup");
#endif
}

void loop() {
#if BUDDY_MEMORY_DIAG
  memoryDiag::poll();
#endif
  const bool changer = mode == Mode::Diagnostic
    ? diagnosticUpdate()
    : dashboardUpdate();

  if (changer) {
    if (mode == Mode::Diagnostic) {
      ouvrirDashboard();
    } else {
      ouvrirDiagnostic();
    }
  }

  delay(1);
}
