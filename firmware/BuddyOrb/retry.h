#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

inline uint32_t retryDelay(const char* value, time_t now) {
  char* end = nullptr;
  uint64_t seconds = strtoull(value, &end, 10);
  if (*end || end == value) {
    struct tm utc{};
    end = strptime(value, "%a, %d %b %Y %H:%M:%S GMT", &utc);
    if (!end || *end) return 600000;
    struct tm current{};
    gmtime_r(&now, &current);
    // Both operands use the same local offset (standard time).
    current.tm_isdst = 0;
    double delta = difftime(mktime(&utc), mktime(&current));
    seconds = delta > 0 ? uint64_t(delta) : 0;
  }
  if (seconds < 60) return 60000;
  return seconds > 4294967 ? 4294967000UL : seconds * 1000;
}
