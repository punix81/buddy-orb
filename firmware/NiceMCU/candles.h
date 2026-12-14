#pragma once
#include <ArduinoJson.h>
#include <math.h>

struct Candle {
  float open, high, low, close;
};

struct History {
  Candle bars[48];
  uint32_t end = 0;
  uint8_t count = 0;
};

// CoinGecko dates each half-hour by its closing time. Reject gaps rather
// than drawing consecutive candles for non-consecutive periods.
inline bool parseHistory(const char* json, History& out, uint32_t now) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  JsonArrayConst rows = doc.as<JsonArrayConst>();
  if (!rows.size() || rows.size() > 48) return false;
  out.count = 0;
  for (JsonArrayConst row : rows) {
    if (row.size() != 5 || !row[0].is<uint64_t>()) return false;
    uint64_t seconds = row[0].as<uint64_t>() / 1000;
    if (seconds > now + 120 || (out.count && seconds != out.end + 1800)) return false;
    for (int i = 1; i <= 4; ++i) {
      if (!row[i].is<float>() || !isfinite(row[i].as<float>()) || row[i].as<float>() <= 0)
        return false;
    }
    Candle c{row[1].as<float>(), row[2].as<float>(), row[3].as<float>(), row[4].as<float>()};
    if (c.low > c.open || c.low > c.close || c.high < c.open || c.high < c.close)
      return false;
    out.bars[out.count++] = c;
    out.end = seconds;
  }
  return out.end + 3600 >= now;
}

int fetchHistory(bool btc, History& result);
