#pragma once
#include <cstdint>
#include <cstddef>

namespace buddy {

constexpr uint32_t kDebounceMs = 35;
constexpr uint32_t kDoublePressWindowMs = 350;
constexpr uint32_t kLongPressMs = 1500;
constexpr uint32_t kVeryLongPressMs = 5000;
constexpr uint32_t kFrameIntervalActiveMs = 40;
constexpr uint32_t kFrameIntervalIdleMs = 66;
constexpr size_t kSerialLineMax = 2048;
constexpr uint8_t kProtocolMajor = 1;
constexpr uint32_t kHeartbeatMs = 2000;
constexpr uint32_t kLinkTimeoutMs = 6000;
constexpr uint32_t kHelloIntervalMs = 3000;
constexpr uint32_t kSuccessTtlMs = 4000;
constexpr uint32_t kErrorTtlMs = 30000;
constexpr uint32_t kInterruptedTtlMs = 10000;
constexpr size_t kMcpMaxEntries = 8;
constexpr size_t kMcpAliasMax = 12;
constexpr size_t kSessionWindowMax = 4;
constexpr size_t kSessionAliasMax = 8;
constexpr size_t kSessionModelMax = 20;

}  // namespace buddy
