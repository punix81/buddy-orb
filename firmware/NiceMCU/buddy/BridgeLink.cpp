#include "BridgeLink.h"

namespace buddy {

void BridgeLink::begin(uint32_t now, uint32_t boot) {
  parser_.begin(boot, "1.4.0");
  state_.begin(now);
  used_ = pending_ = sent_ = 0;
  dropping_ = quiet_ = false;
  lastHello_ = now - kHelloIntervalMs;
  lastError_ = now - 1000;
}

void BridgeLink::queue(size_t length) {
  if (!length || length >= sizeof(output_)) return;
  output_[length] = '\n';
  pending_ = length + 1;
}

void BridgeLink::schedule(uint32_t now) {
  if (connected() && now - lastValid_ >= kLinkTimeoutMs) {
    state_.begin(now);
    state_.setMock(false);
    state_.setConfigMock(false);
    quiet_ = false;
    used_ = 0;
    dropping_ = false;
    parser_.resetSession();
  }
  if (!connected() && now - lastHello_ >= kHelloIntervalMs) {
    parser_.resetSession();
    queue(parser_.encodeHello(output_, sizeof(output_)));
    lastHeartbeat_ = lastHello_ = now;
  } else if (connected() && now - lastHeartbeat_ >= kHeartbeatMs) {
    queue(parser_.encodeHeartbeat(output_, sizeof(output_)));
    lastHeartbeat_ = now;
  }
}

bool BridgeLink::consume(char byte, uint32_t now) {
  if (byte == '\r') return false;
  if (byte != '\n') {
    if (used_ >= sizeof(input_) - 1) dropping_ = true;
    if (!dropping_) input_[used_++] = byte;
    return false;
  }
  input_[used_] = 0;
  const ParseCode result = dropping_ ? ParseCode::TooLong
                                    : parser_.handleLine(input_, used_, now, state_);
  used_ = 0;
  dropping_ = false;
  if (result == ParseCode::Ok && connected()) {
    lastValid_ = now;
    state_.setLink(LinkState::Connected, state_.bridge(), state_.opencode());
  }
  reply(result, now);
  return true;
}

void BridgeLink::reply(ParseCode result, uint32_t now) {
  ProtocolConfig config;
  if (parser_.takeConfig(config)) {
    if (config.quietSet) quiet_ = config.quiet;
    state_.setConfigMock(config.mock);
  }
  uint32_t ack, expected, received;
  if (parser_.takeResync(expected, received)) {
    queue(parser_.encodeResync(output_, sizeof(output_), "seq_gap", expected, received));
    return;
  }
  if (parser_.takeAck(ack)) {
    const char* warning = nullptr;
    parser_.takeWarning(warning);
    queue(parser_.encodeAck(output_, sizeof(output_), ack, warning));
    return;
  }
  if (now - lastError_ < 1000) return;
  const char* code;
  switch (result) {
    case ParseCode::TooLong: code = "E_TOO_LONG"; break;
    case ParseCode::UnknownType: code = "E_UNKNOWN_TYPE"; break;
    case ParseCode::VersionError: code = "E_VERSION"; break;
    case ParseCode::BoundsError: code = "E_BOUNDS"; break;
    case ParseCode::ParseError: code = "E_PARSE"; break;
    default: return;
  }
  lastError_ = now;
  queue(parser_.encodeError(output_, sizeof(output_), code, result == ParseCode::VersionError,
                            "invalid frame"));
}

}  // namespace buddy
