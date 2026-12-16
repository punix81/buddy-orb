#include "../../firmware/NiceMCU/buddy/BridgeLink.h"
#include "../../firmware/NiceMCU/buddy/AnimationEngine.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>

using namespace buddy;

struct SerialStub {
  std::string rx, tx;
  int availableForWrite() const { return 11; }
  int available() const { return !rx.empty(); }
  int read() {
    const char next = rx.front();
    rx.erase(0, 1);
    return next;
  }
  size_t write(const uint8_t* data, size_t count) {
    count = std::min<size_t>(count, 5);
    tx.append(reinterpret_cast<const char*>(data), count);
    return count;
  }
};

int main() {
  BridgeLink link;
  SerialStub port;
  const uint32_t start = UINT32_MAX - 600;
  link.begin(start, 19);
  auto exchange = [&](uint32_t elapsed, const std::string& input) {
    port.rx += input;
    port.tx.clear();
    for (int i = 0; i < 150; ++i) link.poll(port, start + elapsed);
    assert(port.rx.empty());
    return port.tx;
  };
  const auto hello = exchange(0, "");
  assert(hello.find(R"("type":"hello","seq":1)") != std::string::npos && hello.back() == '\n');
  assert(exchange(1, R"({"v":1,"type":"ready","seq":1,)").empty());
  assert(!link.connected());
  const auto reply = exchange(2, R"("data":{"bridge":"0.2.0","proto":1,"run":"8f2c1a4b"}})" "\r\n");
  assert(link.connected() && reply.find(R"("ack":1)") != std::string::npos);
  exchange(10, R"({"v":1,"type":"config","seq":2,"data":{"quietMode":true,"source":"mock",)"
               R"("autoReturnSeconds":60,"gestures":{"debounceMs":35,"doublePressWindowMs":350,)"
               R"("longPressMs":1500,"veryLongPressMs":5000}}})" "\n");
  assert(link.quiet());
  const std::string state = R"({"v":1,"type":"state","seq":3,"data":{"status":"thinking",
    "activeSessions":1,"connection":{"bridge":"ready","opencode":"connected"},
    "versions":{"bridge":"0.2.0","protocol":1},"source":"mock"}})";
  std::string line = state;
  line.erase(std::remove(line.begin(), line.end(), '\n'), line.end());
  exchange(20, line + "\n");
  assert(link.state().state() == BuddyState::Thinking && link.state().mockSource());
  assert(exchange(25, std::string(2048, 'x') + "\n").find("E_TOO_LONG") != std::string::npos);
  assert(exchange(30, line + "\n").find(R"("ack":3)") != std::string::npos);
  assert(exchange(40, R"({"v":1,"type":"heartbeat","seq":5})" "\n").find("resync") != std::string::npos);
  assert(exchange(2000, "").find("heartbeat") != std::string::npos);
  assert(exchange(6030, "").find("hello") != std::string::npos);
  assert(!link.connected() && link.state().state() == BuddyState::Offline && !link.quiet());
  assert(exchange(9030, "") == hello);

  AnimationEngine animation;
  animation.begin(start);
  animation.tick(start, BuddyState::Working, false);
  assert(animation.takeStateChanged());
  animation.tick(start + 360, BuddyState::Working, false);
  assert(!animation.takeStateChanged() && animation.frame().activityStep == 1);
  animation.tick(start + 3700, BuddyState::Idle, false);
  assert(animation.frame().lid == 255);
  animation.tick(start + 3700, BuddyState::Idle, true);
  assert(animation.frame().lid == 0);
  puts("OK: Buddy NDJSON, partial I/O, overflow, duplicate, resync, timeout, wrap and animation");
}
