#pragma once

#include <cstdint>

#include "BuddyConfig.h"

namespace buddy {

// The normalized vocabulary the firmware understands. It contains no OpenCode
// event names: the bridge is responsible for mapping OpenCode to this enum.
enum class BuddyState : uint8_t {
  Offline = 0,
  Idle,
  Thinking,
  Generating,
  Working,
  PermissionRequired,
  UserInputRequired,
  Success,
  Error,
  Compacting,
  Retrying,
  Interrupted,
  Count,
};

enum class ScreenId : uint8_t {
  Buddy = 0,
  Session,
  Tokens,
  Tools,
  Mcp,
  System,
  // Appended, never inserted: the numeric value is persisted in NVS as the
  // last screen and the six historical dashboards keep their indices.
  Sessions,
  Count,
};

enum class LinkState : uint8_t { Disconnected = 0, Connected };
enum class BridgeState : uint8_t { Unknown = 0, Ready, Degraded };
enum class OpenCodeState : uint8_t { Unknown = 0, Connected, Offline };

enum class McpStatus : uint8_t {
  Unknown = 0,
  Connected,
  Pending,
  Disabled,
  Failed,
  NeedsAuth,
};

struct TokenUsage {
  bool inputKnown = false;
  bool outputKnown = false;
  bool totalKnown = false;
  uint32_t input = 0;
  uint32_t output = 0;
  uint64_t total = 0;
  bool contextAvailable = false;
  int16_t contextPercent = -1;
};

struct ToolUsage {
  // Success, failed, running, then read/edit/shell/search/MCP/other.
  uint16_t known = 0;
  uint32_t success = 0;
  uint32_t failed = 0;
  uint8_t running = 0;
  uint32_t read = 0;
  uint32_t edit = 0;
  uint32_t shell = 0;
  uint32_t search = 0;
  uint32_t mcp = 0;
  uint32_t other = 0;
};

struct McpEntry {
  char alias[kMcpAliasMax + 1] = {0};
  McpStatus status = McpStatus::Unknown;
};

struct McpSummary {
  bool known = false;
  bool mock = false;
  uint8_t online = 0;
  uint8_t total = 0;
  uint8_t count = 0;
  McpEntry entries[kMcpMaxEntries];
};

// One row of the SESSIONS window, exactly as the bridge sent it: a stable alias,
// a sanitized model, a status, two 32-bit counters and a detached flag. No
// session id, path or prompt is representable here.
struct SessionRow {
  char alias[kSessionAliasMax + 1] = {0};
  char model[kSessionModelMax + 1] = {0};
  BuddyState status = BuddyState::Idle;
  bool inputKnown = false;
  bool outputKnown = false;
  bool disconnected = false;
  uint32_t input = 0;
  uint32_t output = 0;
};

struct SessionBoard {
  bool known = false;
  bool manualMode = false;
  bool overrideFocus = false;
  bool totalKnown = false;
  bool totalPartial = false;
  uint8_t total = 0;
  uint8_t active = 0;
  uint8_t clients = 0;
  uint8_t count = 0;
  int8_t focus = -1;
  int8_t manual = -1;
  uint64_t totalTokens = 0;
  SessionRow rows[kSessionWindowMax];

  // A partial window may hide a live session. Idle rows are still connected.
  bool allDetached() const {
    if (!known || active || count > kSessionWindowMax || (total > count && clients)) return false;
    for (uint8_t i = 0; i < count; ++i) {
      if (!rows[i].disconnected) return false;
    }
    return true;
  }
};

struct BuddyMetrics {
  bool sessionsKnown = false;
  bool elapsedKnown = false;
  uint16_t activeSessions = 0;
  uint32_t elapsedSeconds = 0;
  uint8_t pendingPermissions = 0;
  uint8_t pendingQuestions = 0;
  uint8_t notifications = 0;
  uint8_t retryAttempt = 0;
  TokenUsage tokens;
  ToolUsage tools;
  McpSummary mcp;
};

struct Versions {
  char firmware[17] = "0.1.0";
  char bridge[17] = "--";
  char opencode[17] = "--";
  uint8_t protocol = 1;
  bool bridgeKnown = false;
  // Optional, gated by the `state.opencodeVersion` capability: an older bridge
  // never sends it and the row stays "--".
  bool opencodeKnown = false;
};

}  // namespace buddy
