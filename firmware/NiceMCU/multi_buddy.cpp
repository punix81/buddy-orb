#include "multi_buddy.h"

#include <cstdio>
#include <cstring>

namespace buddy {
namespace {

void copyAlias(char (&destination)[4], const char* source) {
  size_t i = 0;
  if (source != nullptr) {
    while (i < 3 && source[i] != '\0') {
      destination[i] = source[i];
      ++i;
    }
  }
  destination[i] = '\0';
}

void copySanitized(char* destination, size_t capacity, const char* source) {
  if (destination == nullptr || capacity == 0) return;
  size_t written = 0;
  if (source != nullptr) {
    for (size_t i = 0; source[i] != '\0' && written + 1 < capacity; ++i) {
      const unsigned char c = static_cast<unsigned char>(source[i]);
      if (c < 0x20 || c == 0x7F) continue;
      destination[written++] = static_cast<char>(c);
    }
  }
  destination[written] = '\0';
}

uint8_t aliasNumber(const char* alias) {
  if (alias == nullptr || alias[0] != 'S' || alias[1] < '0' || alias[1] > '9' ||
      alias[2] < '0' || alias[2] > '9') {
    return 1;
  }
  const int value = (alias[1] - '0') * 10 + (alias[2] - '0');
  return value >= 1 ? static_cast<uint8_t>(value) : 1;
}

}  // namespace

MultiCellRect multiCellRect(uint8_t count, uint8_t index) {
  const int16_t top = kMultiBuddyHeaderHeight;
  if (count <= 1) return {0, 0, 320, 240};
  if (count > kMultiBuddyMax) count = kMultiBuddyMax;
  if (count == 2) {
    return {static_cast<int16_t>(index < 2 ? index * 160 : 0), top, 160,
            static_cast<int16_t>(240 - top)};
  }
  constexpr int16_t cellHeight = (240 - kMultiBuddyHeaderHeight) / 2;  // 102
  if (count == 3) {
    if (index == 0) return {0, top, 160, cellHeight};
    if (index == 1) return {160, top, 160, cellHeight};
    return {80, static_cast<int16_t>(top + cellHeight), 160, cellHeight};
  }
  return {static_cast<int16_t>((index % 2) * 160),
          static_cast<int16_t>(top + (index / 2) * cellHeight), 160, cellHeight};
}

void MultiBuddyManager::reset() {
  for (uint8_t i = 0; i < kMultiBuddyMax; ++i) {
    slots_[i] = Slot{};
    order_[i] = -1;
  }
  std::memset(identities_, 0, sizeof identities_);
  visibleCount_ = 0;
  selectedSlot_ = -1;
  connected_ = false;
  handshakeEpoch_ = 0;
  boardKnown_ = false;
  trackedTotal_ = activeSessions_ = clients_ = windowCount_ = additionalSessions_ = 0;
  manualMode_ = overrideFocus_ = false;
}

int8_t MultiBuddyManager::findSlot(const char* alias) const {
  if (alias == nullptr) return -1;
  for (uint8_t i = 0; i < kMultiBuddyMax; ++i) {
    if (slots_[i].used && std::strcmp(slots_[i].view.alias, alias) == 0) {
      return static_cast<int8_t>(i);
    }
  }
  return -1;
}

void MultiBuddyManager::initSlot(uint8_t slotIndex, const char* alias, uint32_t now) {
  Slot& slot = slots_[slotIndex];
  slot = Slot{};
  slot.used = true;
  copyAlias(slot.view.alias, alias);
  slot.view.colorIndex = identities_[aliasNumber(alias)] - 1;
  slot.view.instanceSerial = ++nextInstanceSerial_;
  slot.view.state = BuddyState::Offline;
  slot.lastStatus = BuddyState::Offline;
  slot.lastSeenMs = now;
  slot.animation.begin(now - slot.view.colorIndex * kMultiBlinkStaggerMs - aliasNumber(alias) * 37u);
}

void MultiBuddyManager::updateNotifications(Slot& slot, BuddyState state, uint32_t now) {
  if (state != slot.lastStatus) {
    slot.lastStatus = state;
    if (state == BuddyState::PermissionRequired || state == BuddyState::UserInputRequired) {
      slot.view.alert = MultiAlert::Intervention;
      slot.successActive = false;
      ++slot.view.eventSerial;
    } else if (state == BuddyState::Error) {
      slot.view.alert = MultiAlert::Error;
      slot.successActive = false;
      ++slot.view.eventSerial;
    } else if (state == BuddyState::Success) {
      slot.view.alert = MultiAlert::Success;
      slot.successActive = true;
      slot.successSince = now;
      ++slot.view.eventSerial;
    } else {
      slot.view.alert = MultiAlert::None;
      slot.successActive = false;
    }
  } else if (slot.view.alert == MultiAlert::Success) {
    if (!slot.successActive || now - slot.successSince >= kMultiSuccessDurationMs) {
      slot.successActive = false;
      slot.view.alert = MultiAlert::None;
    }
  }
}

void MultiBuddyManager::update(uint32_t now, const StateManager& model, bool connected,
                               bool quiet, uint32_t handshakeEpoch) {
  if (!connected) {
    bool anyUsed = false;
    for (uint8_t i = 0; i < kMultiBuddyMax; ++i) anyUsed = anyUsed || slots_[i].used;
    if (connected_ || visibleCount_ != 0 || anyUsed || selectedSlot_ >= 0) reset();
    connected_ = false;
    boardKnown_ = false;
    trackedTotal_ = activeSessions_ = clients_ = windowCount_ = additionalSessions_ = 0;
    manualMode_ = overrideFocus_ = false;
    return;
  }

  const bool newConnection = !connected_;
  const bool newHandshake = connected_ && handshakeEpoch != handshakeEpoch_;
  if (newConnection || newHandshake) {
    reset();
    connected_ = true;
    handshakeEpoch_ = handshakeEpoch;
  }
  connected_ = true;

  const SessionBoard& board = model.sessions();
  boardKnown_ = board.known;
  trackedTotal_ = board.total;
  activeSessions_ = board.active;
  clients_ = board.clients;
  windowCount_ = board.count;
  additionalSessions_ = board.total > board.count
      ? static_cast<uint8_t>(board.total - board.count) : 0;
  manualMode_ = board.manualMode;
  overrideFocus_ = board.overrideFocus;

  for (uint8_t i = 0; i < kMultiBuddyMax; ++i) {
    slots_[i].view.focus = false;
    order_[i] = -1;
  }
  visibleCount_ = 0;

  if (!board.known) {
    selectedSlot_ = -1;
    return;
  }

  uint8_t rows[kMultiBuddyMax];
  uint8_t visibleRows = 0;
  for (uint8_t i = 0; i < board.count && i < kMultiBuddyMax; ++i) {
    if (!board.rows[i].disconnected) rows[visibleRows++] = i;
  }
  // Parse guarantees ascending aliases; keep the order explicit so a focus
  // change can never reorder the visible Buddies.
  for (uint8_t i = 1; i < visibleRows; ++i) {
    const uint8_t value = rows[i];
    uint8_t j = i;
    while (j > 0 && std::strcmp(board.rows[rows[j - 1]].alias,
                                board.rows[value].alias) > 0) {
      rows[j] = rows[j - 1];
      --j;
    }
    rows[j] = value;
  }

  // Reserve canonical identities and returning aliases before seating newcomers.
  uint8_t occupied = 0;
  for (uint8_t i = 0; i < visibleRows; ++i) {
    const auto n = aliasNumber(board.rows[rows[i]].alias);
    if (n <= kMultiBuddyMax) identities_[n] = n;
    if (identities_[n]) occupied |= 1 << (identities_[n] - 1);
  }
  for (uint8_t i = 0; i < visibleRows; ++i) {
    const auto n = aliasNumber(board.rows[rows[i]].alias);
    if (identities_[n]) continue;
    uint8_t id = (n - 1) % kMultiBuddyMax;
    while (occupied & (1 << id)) id = (id + 1) % kMultiBuddyMax;
    identities_[n] = id + 1;
    occupied |= 1 << id;
  }

  char focusAlias[4] = {0};
  if (board.focus >= 0 && board.focus < static_cast<int>(board.count) &&
      board.focus < static_cast<int>(kMultiBuddyMax)) {
    const SessionRow& focusRow = board.rows[board.focus];
    if (!focusRow.disconnected && focusRow.alias[0] != '\0') {
      copyAlias(focusAlias, focusRow.alias);
    }
  }

  auto aliasVisible = [&](const char* alias) {
    for (uint8_t i = 0; i < visibleRows; ++i) {
      if (std::strcmp(board.rows[rows[i]].alias, alias) == 0) return true;
    }
    return false;
  };

  if (selectedSlot_ >= 0) {
    if (selectedSlot_ >= kMultiBuddyMax || !slots_[selectedSlot_].used ||
        !aliasVisible(slots_[selectedSlot_].view.alias)) {
      selectedSlot_ = -1;
    }
  }

  for (uint8_t i = 0; i < visibleRows; ++i) {
    const SessionRow& row = board.rows[rows[i]];
    int8_t slotIndex = findSlot(row.alias);
    if (slotIndex < 0) {
      int8_t candidate = -1;
      for (uint8_t s = 0; s < kMultiBuddyMax; ++s) {
        if (!slots_[s].used) {
          candidate = static_cast<int8_t>(s);
          break;
        }
      }
      if (candidate < 0) {
        uint32_t oldestAge = 0;
        for (uint8_t s = 0; s < kMultiBuddyMax; ++s) {
          if (aliasVisible(slots_[s].view.alias)) continue;
          const uint32_t age = now - slots_[s].lastSeenMs;
          if (candidate < 0 || age > oldestAge) {
            candidate = static_cast<int8_t>(s);
            oldestAge = age;
          }
        }
      }
      if (candidate < 0) continue;
      initSlot(static_cast<uint8_t>(candidate), row.alias, now);
      slotIndex = candidate;
    }

    Slot& slot = slots_[slotIndex];
    slot.lastSeenMs = now;
    copySanitized(slot.view.model, sizeof(slot.view.model), row.model);
    slot.view.state = row.status;
    slot.view.focus = focusAlias[0] != '\0' && std::strcmp(row.alias, focusAlias) == 0;
    slot.view.inputKnown = row.inputKnown;
    slot.view.outputKnown = row.outputKnown;
    slot.view.input = row.inputKnown ? row.input : 0;
    slot.view.output = row.outputKnown ? row.output : 0;
    slot.animation.tick(now, row.status, quiet);
    updateNotifications(slot, row.status, now);
    order_[visibleCount_++] = slotIndex;
  }

  if (visibleCount_ < 2) selectedSlot_ = -1;
}

const MultiBuddyView& MultiBuddyManager::info(uint8_t index) const {
  static const MultiBuddyView empty;
  if (index >= visibleCount_) return empty;
  const int8_t slot = order_[index];
  if (slot < 0 || slot >= kMultiBuddyMax || !slots_[slot].used) return empty;
  return slots_[slot].view;
}

const MotionFrame& MultiBuddyManager::frame(uint8_t index) const {
  static const MotionFrame empty;
  if (index >= visibleCount_) return empty;
  const int8_t slot = order_[index];
  if (slot < 0 || slot >= kMultiBuddyMax) return empty;
  return slots_[slot].animation.frame();
}

bool MultiBuddyManager::due(uint8_t index, uint32_t now) const {
  if (index >= visibleCount_) return false;
  const int8_t slot = order_[index];
  if (slot < 0 || slot >= kMultiBuddyMax) return false;
  return slots_[slot].animation.due(
      now, slots_[slot].animation.intervalMs(slots_[slot].view.state));
}

bool MultiBuddyManager::takeStateChanged(uint8_t index) {
  if (index >= visibleCount_) return false;
  const int8_t slot = order_[index];
  if (slot < 0 || slot >= kMultiBuddyMax) return false;
  return slots_[slot].animation.takeStateChanged();
}

void MultiBuddyManager::markPushed(uint8_t index, uint32_t now) {
  if (index >= visibleCount_) return;
  const int8_t slot = order_[index];
  if (slot < 0 || slot >= kMultiBuddyMax) return;
  slots_[slot].animation.markPushed(now);
}

bool MultiBuddyManager::select(const char* alias) {
  if (alias == nullptr || visibleCount_ < 2) return false;
  for (uint8_t i = 0; i < visibleCount_; ++i) {
    const int8_t slot = order_[i];
    if (slot >= 0 && slot < kMultiBuddyMax &&
        std::strcmp(slots_[slot].view.alias, alias) == 0) {
      selectedSlot_ = slot;
      return true;
    }
  }
  return false;
}

void MultiBuddyManager::clearSelection() { selectedSlot_ = -1; }

bool MultiBuddyManager::hasSelection() const {
  return selectedSlot_ >= 0 && selectedSlot_ < kMultiBuddyMax &&
         slots_[selectedSlot_].used && selectedIndex() >= 0;
}

int8_t MultiBuddyManager::selectedIndex() const {
  if (selectedSlot_ < 0) return -1;
  for (uint8_t i = 0; i < visibleCount_; ++i) {
    if (order_[i] == selectedSlot_) return static_cast<int8_t>(i);
  }
  return -1;
}

const MultiBuddyView* MultiBuddyManager::selectedInfo() const {
  const int8_t index = selectedIndex();
  if (index < 0) return nullptr;
  return &info(static_cast<uint8_t>(index));
}

const MotionFrame* MultiBuddyManager::selectedFrame() const {
  const int8_t index = selectedIndex();
  if (index < 0) return nullptr;
  return &frame(static_cast<uint8_t>(index));
}

}  // namespace buddy
