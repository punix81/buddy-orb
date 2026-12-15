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
  bool failed = false;

  void record(int code) { failed = code != 200; }
  uint32_t age(uint32_t now) const { return now > end ? now - end : 0; }
  bool expire(uint32_t now) {
    if (!count || (age(now) <= 7200 && uint64_t(now)+120 >= end)) return false;
    count = 0;
    return true;
  }
};

// CoinGecko dates each half-hour by its closing time. Reject gaps rather
// than drawing consecutive candles for non-consecutive periods.
inline bool parseHistory(const char* json, History& cache, uint32_t now) {
  History out{};
  // ArduinoJson stops at the first complete array.
  struct Reader {
    const char* pos;
    int read() { return *pos ? *pos++ : -1; }
    size_t readBytes(char* dest, size_t n) {
      size_t i = 0;
      while (i < n && *pos) dest[i++] = *pos++;
      return i;
    }
  } reader{json};
  JsonDocument doc;
  if (deserializeJson(doc, reader) || reader.pos[strspn(reader.pos, " \t\r\n")]) return false;
  JsonArrayConst rows = doc.as<JsonArrayConst>();
  if (rows.size() != 48) return false;

  for (JsonArrayConst row : rows) {
    if (row.size() != 5 || !row[0].is<uint64_t>()) return false;
    uint64_t seconds = row[0].as<uint64_t>() / 1000;
    if (row[0].as<uint64_t>() % 1800000 || seconds > uint64_t(now) + 120 || (out.count && seconds != out.end + 1800)) return false;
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
  if (out.age(now) > 3600 || (cache.count && out.end < cache.end)) return false;
  cache = out;
  return true;
}

int fetchHistory(bool btc, History& result, uint32_t& retry);
