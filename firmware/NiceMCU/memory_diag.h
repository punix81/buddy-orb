#pragma once

#include <Arduino.h>
#include <atomic>

namespace memoryDiag {

// One HTTPS client on CPU 0. The UI loop samples it independently on CPU 1.
inline std::atomic<uint32_t> requestMinimum{0};

inline void report(const char* phase) {
  Serial.printf("MEM ms=%lu phase=%s heap=%u minBoot=%u bloc=%u pileMin=%u\n",
                millis(), phase, ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                ESP.getMaxAllocHeap(), unsigned(uxTaskGetStackHighWaterMark(nullptr)));
}

class Request {
 public:
  explicit Request(const char* phase) : phase_(phase) {
    requestMinimum.store(ESP.getFreeHeap());
  }

  ~Request() {
    const uint32_t minimum = requestMinimum.exchange(0);
    Serial.printf("MEM https=%s minEchantillon=%u\n", phase_, minimum);
    report(phase_);
  }

 private:
  const char* phase_;
};

inline void poll() {
  static uint32_t lastSample = 0;
  static uint32_t lastReport = 0;
  const uint32_t now = millis();
  if (now - lastSample < 10) return;
  lastSample = now;
  uint32_t minimum = requestMinimum.load();
  if (minimum) {
    const uint32_t freeHeap = ESP.getFreeHeap();
    if (freeHeap < minimum) requestMinimum.compare_exchange_strong(minimum, freeHeap);
  }
  if (now - lastReport >= 60000) {
    lastReport = now;
    report("ui");
  }
}

}  // namespace memoryDiag
