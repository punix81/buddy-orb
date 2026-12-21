#include "console_log.h"
#include <Arduino.h>

#include "board_config.h"
#include "navigation.h"
#include "opencode.h"
#include "display.h"
#include "storage.h"
#include "touch.h"
#if BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif

void setup() {
#if !BUDDY_MEMORY_DIAG
  Serial.setRxBufferSize(4096);
#endif
  Serial.begin(115200);
  delay(1500);

  BUDDY_LOG(println());
  BUDDY_LOG(println("===================================="));
  BUDDY_LOG(println("Buddy Orb - NiceMCU-32S-DEV_2.8IPS"));
  BUDDY_LOG(println("Diagnostic + tableau de bord crypto"));
  BUDDY_LOG(println("===================================="));

  displayBegin();
  const bool tactileOk = touchBegin();

  StorageStatus stockage;
  storageBegin(stockage);
#if BUDDY_MEMORY_DIAG
  BUDDY_LOG(printf("MEM psram=%u\n", ESP.getPsramSize()));
#endif

  buddySerialBegin();
  navigationBegin(tactileOk, BUDDY_BOOT_DASHBOARD);
#if BUDDY_MEMORY_DIAG
  memoryDiag::report("setup");
#endif
}

void loop() {
  buddySerialPoll();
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
