#include <Arduino.h>

#include "board_config.h"
#include "navigation.h"
#include "display.h"
#include "storage.h"
#include "touch.h"
#if BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("====================================");
  Serial.println("Buddy Orb - NiceMCU-32S-DEV_2.8IPS");
  Serial.println("Diagnostic + tableau de bord crypto");
  Serial.println("====================================");

  displayBegin();
  const bool tactileOk = touchBegin();

  StorageStatus stockage;
  storageBegin(stockage);
#if BUDDY_MEMORY_DIAG
  Serial.printf("MEM psram=%u\n", ESP.getPsramSize());
#endif

  navigationBegin(tactileOk, BUDDY_BOOT_DASHBOARD);
#if BUDDY_MEMORY_DIAG
  memoryDiag::report("setup");
#endif
}

void loop() {
#if BUDDY_MEMORY_DIAG
  memoryDiag::poll();
#endif
  static uint32_t lastPoll = 0;
  const uint32_t now = millis();
  if (now - lastPoll >= board::kTouchPollMs) {
    lastPoll = now;
    navigationUpdate(touchRead());
  }
  delay(1);
}
