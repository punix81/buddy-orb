#pragma once

#include "ProtocolParser.h"

namespace buddy {

// The UI loop owns the UART and model, even when another app is visible.
class BridgeLink {
 public:
  void begin(uint32_t now, uint32_t boot);
  const StateManager& state() const { return state_; }
  bool connected() const { return parser_.linkReady(); }
  bool quiet() const { return quiet_; }
  uint32_t handshakeEpoch() const { return parser_.handshakeEpoch(); }

  template<class Port>
  void poll(Port& port, uint32_t now) {
    state_.tick(now);
    if (sent_ < pending_) {
      const int space = port.availableForWrite();
      if (space <= 0) return;
      const size_t remaining = pending_ - sent_;
      const size_t count = remaining < size_t(space) ? remaining : size_t(space);
      sent_ += port.write(reinterpret_cast<const uint8_t*>(output_ + sent_), count);
      if (sent_ < pending_) return;
    }
    sent_ = pending_ = 0;
    schedule(now);
    // Limit work per loop and preserve partial input across display updates.
    for (unsigned i = 0; i < 512 && !pending_ && port.available(); ++i) {
      const int byte = port.read();
      if (byte < 0) break;
      if (consume(char(byte), now)) break;
    }
  }

 private:
  void schedule(uint32_t now);
  bool consume(char byte, uint32_t now);
  void reply(ParseCode result, uint32_t now);
  void queue(size_t length);

  StateManager state_;
  ProtocolParser parser_;
  char input_[kSerialLineMax]{};
  char output_[320]{};
  size_t used_ = 0, pending_ = 0, sent_ = 0;
  uint32_t lastHello_ = 0, lastHeartbeat_ = 0, lastValid_ = 0, lastError_ = 0;
  bool dropping_ = false, quiet_ = false;
};

}  // namespace buddy
