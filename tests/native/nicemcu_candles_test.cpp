#include "../../firmware/NiceMCU/candles.h"
#include <cassert>
#include <cstdio>
#include <string>

int main() {
  History h{};
  constexpr uint32_t now = 1800000000;
  std::string day = "[";
  for (int i = 47; i >= 0; --i) {
    day += "[" + std::to_string((now - 1800 * i) * 1000ULL) + ",12.25,13,11,11.75]";
    day += i ? "," : "]";
  }
  assert(parseHistory(day.c_str(), h, now));
  assert(h.count == 48 && h.end == now && h.bars[47].close == 11.75f);
  assert(!parseHistory(day.c_str(), h, now + 3601));
  assert(!parseHistory(day.c_str(), h, now - 1800));
  assert(!parseHistory("[]", h, now));
  assert(!parseHistory("[[1800000000000,12,10,9,11]]", h, now));
  assert(!parseHistory("[[1800000000000,12,14,9,null]]", h, now));
  assert(!parseHistory("[[1799996400000,12,14,9,11],[1800000000000,12,14,9,11]]", h, now));
  assert(!parseHistory("{\"error\":429}", h, now));
  puts("OK: NiceMCU OHLC day, timestamps, gaps, bounds and malformed responses");
}
