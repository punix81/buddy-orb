#include "../../firmware/NiceMCU/candles.h"
#include "../../firmware/NiceMCU/service.h"
#include "retry.h"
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
  assert(!parseHistory((day+"!").c_str(), h, now));
  assert(!parseHistory("[[1800000000000,12,14,9,11]]", h, now));
  auto bad = day;
  bad.replace(bad.rfind("11.75"),5,"99.99");
  assert(!parseHistory(bad.c_str(),h,now));
  assert(h.count == 48 && h.end == now && h.bars[47].close == 11.75f);
  History eth{};
  assert(!parseHistory("broken", eth, now) && !eth.count);
  assert(parseHistory(day.c_str(), eth, now));
  for (int code : {-1,429,500}) {
    h.record(code);
    assert(h.failed && h.count==48 && h.bars[47].close==11.75f);
    assert(!eth.failed && eth.count==48);
  }
  assert(!h.expire(now+7200) && h.expire(now+7201) && !h.count && eth.count==48);
  assert(retryDelay("7200",now)==7200000);
  assert(retryDelay("",now)==600000);
  assert(retryDelay("Thu, 01 Jan 1970 01:00:00 GMT",0)==3600000);
  for (int fail=1; fail<=4; ++fail) {
    NetworkService service;
    int step=0, live=0, tasks=0;
    int* snapshot=nullptr;
    int* queues[2]{};
    auto start = [&](uint32_t ms) {
      service.start(ms,snapshot,queues,
        [&](bool)->int* { if (++step==fail) return nullptr; ++live; return &live; },
        [&] { if (++step==fail) return false; ++tasks; return true; },
        [&](int*) { --live; });
    };
    start(UINT32_MAX-1000);
    assert(service.failed && !live && !snapshot && !queues[0] && !queues[1]);
    start(50);
    assert(!tasks && !live);
    start(30000);
    start(90000);
    assert(service.running && !service.failed && live==3 && tasks==1);
  }
  puts("OK: NiceMCU OHLC day, timestamps, gaps, bounds and malformed responses");
}
