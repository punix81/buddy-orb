#include "../../firmware/NiceMCU/multi_buddy.h"
#include "../../firmware/NiceMCU/smart_buddy.h"
#include "../../firmware/NiceMCU/buddy/ProtocolParser.h"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace buddy;

namespace {

SessionBoard makeBoard(uint8_t count, uint8_t total = 0, uint8_t active = 0,
                       int focus = 0, uint8_t clients = 1) {
  SessionBoard board;
  board.known = true;
  board.count = count;
  board.total = total == 0 ? count : total;
  board.active = active;
  board.clients = clients;
  board.focus = static_cast<int8_t>(focus);
  for (uint8_t i = 0; i < count; ++i) {
    snprintf(board.rows[i].alias, sizeof(board.rows[i].alias), "S%02u",
             static_cast<unsigned>(i + 1));
    board.rows[i].status = BuddyState::Idle;
  }
  return board;
}

void setRow(SessionBoard& board, uint8_t index, const char* alias, BuddyState state,
            bool detached = false) {
  std::strncpy(board.rows[index].alias, alias, sizeof(board.rows[index].alias) - 1);
  board.rows[index].alias[sizeof(board.rows[index].alias) - 1] = '\0';
  board.rows[index].status = state;
  board.rows[index].disconnected = detached;
}

struct Fixture {
  StateManager model;
  MultiBuddyManager multi;
  uint32_t now = 1000;
  uint32_t epoch = 1;
  bool connected = true;
  bool quiet = false;

  Fixture() {
    model.begin(0);
    model.mutableMetrics().sessionsKnown = true;
    model.mutableMetrics().activeSessions = 0;
  }

  void update(uint32_t time) {
    now = time;
    multi.update(time, model, connected, quiet, epoch);
  }

  void apply(const SessionBoard& board, uint32_t time) {
    model.setSessions(board);
    model.mutableMetrics().sessionsKnown = board.known;
    model.mutableMetrics().activeSessions = board.active;
    update(time);
  }
};

int8_t findVisible(const MultiBuddyManager& multi, const char* alias) {
  for (uint8_t i = 0; i < multi.count(); ++i) {
    if (std::strcmp(multi.info(i).alias, alias) == 0) return static_cast<int8_t>(i);
  }
  return -1;
}

void identityWindowTest() {
  Fixture f;
  auto board = makeBoard(4);
  setRow(board, 2, "S05", BuddyState::Idle);
  setRow(board, 3, "S09", BuddyState::Idle);
  f.apply(board, 100);
  for (int i = 0; i < 4; ++i) assert(f.multi.info(i).colorIndex == i);
  // Evict both aliases, then return without the original neighbours.
  f.apply(makeBoard(4), 200);
  board = makeBoard(2);
  setRow(board, 0, "S05", BuddyState::Working);
  setRow(board, 1, "S09", BuddyState::Thinking);
  f.apply(board, 300);
  assert(f.multi.info(0).colorIndex == 2 && f.multi.info(1).colorIndex == 3);
  ++f.epoch;
  f.apply(board, 400);
  assert(f.multi.info(0).colorIndex == 0 && f.multi.info(1).colorIndex == 1);
}

void layoutsTest() {
  const MultiCellRect full = multiCellRect(0, 0);
  assert(full.x == 0 && full.y == 0 && full.w == 320 && full.h == 240);
  const MultiCellRect one = multiCellRect(1, 0);
  assert(one.x == 0 && one.y == 0 && one.w == 320 && one.h == 240);
  const MultiCellRect two0 = multiCellRect(2, 0);
  const MultiCellRect two1 = multiCellRect(2, 1);
  assert(two0.x == 0 && two0.y == 36 && two0.w == 160 && two0.h == 204);
  assert(two1.x == 160 && two1.y == 36 && two1.w == 160 && two1.h == 204);
  const MultiCellRect three[] = {multiCellRect(3, 0), multiCellRect(3, 1), multiCellRect(3, 2)};
  assert(three[0].x == 0 && three[0].y == 36 && three[0].w == 160 && three[0].h == 102);
  assert(three[1].x == 160 && three[1].y == 36 && three[1].w == 160 && three[1].h == 102);
  assert(three[2].x == 80 && three[2].y == 138 && three[2].w == 160 && three[2].h == 102);
  assert(three[0].w == three[2].w && three[0].h == three[2].h);
  const MultiCellRect four[] = {multiCellRect(4, 0), multiCellRect(4, 1),
                                multiCellRect(4, 2), multiCellRect(4, 3)};
  assert(four[0].x == 0 && four[0].y == 36 && four[0].w == 160 && four[0].h == 102);
  assert(four[1].x == 160 && four[1].y == 36 && four[1].w == 160 && four[1].h == 102);
  assert(four[2].x == 0 && four[2].y == 138 && four[2].w == 160 && four[2].h == 102);
  assert(four[3].x == 160 && four[3].y == 138 && four[3].w == 160 && four[3].h == 102);
  for (const auto& a : four) {
    assert(a.x >= 0 && a.y >= 36 && a.x + a.w <= 320 && a.y + a.h <= 240);
  }
  auto overlaps = [](const MultiCellRect& a, const MultiCellRect& b) {
    return a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
  };
  for (uint8_t i = 0; i < 4; ++i) {
    for (uint8_t j = i + 1; j < 4; ++j) {
      assert(!overlaps(four[i], four[j]));
    }
  }
  for (uint8_t i = 0; i < 3; ++i) {
    for (uint8_t j = i + 1; j < 3; ++j) {
      assert(!overlaps(three[i], three[j]));
    }
  }
}

void transitionCountsTest() {
  Fixture f;
  SessionBoard empty = makeBoard(0);
  f.apply(empty, 1000);
  assert(f.multi.count() == 0 && !f.multi.hasSelection());

  SessionBoard one = makeBoard(1, 1, 0, 0, 1);
  one.rows[0].status = BuddyState::Idle;
  f.apply(one, 1100);
  assert(f.multi.count() == 1 && f.multi.info(0).state == BuddyState::Idle);
  assert(f.multi.info(0).focus && f.multi.trackedTotal() == 1);
  const uint32_t s01Instance = f.multi.info(0).instanceSerial;

  SessionBoard two = makeBoard(2, 2, 1, 0, 1);
  two.rows[0].status = BuddyState::Idle;
  two.rows[1].status = BuddyState::Working;
  f.apply(two, 1200);
  assert(f.multi.count() == 2 && f.multi.info(1).state == BuddyState::Working);
  assert(f.multi.info(0).state == BuddyState::Idle);  // not copied from focus
  assert(f.multi.info(0).instanceSerial == s01Instance);
  assert(f.multi.info(1).instanceSerial > s01Instance);
  const uint32_t s02Instance = f.multi.info(1).instanceSerial;
  assert(f.multi.frame(0).elapsedMs != f.multi.frame(1).elapsedMs);

  SessionBoard three = makeBoard(3, 3, 2, 0, 2);
  three.rows[0].status = BuddyState::Idle;
  three.rows[1].status = BuddyState::Working;
  three.rows[2].status = BuddyState::PermissionRequired;
  f.apply(three, 1300);
  assert(f.multi.count() == 3);
  assert(f.multi.info(0).instanceSerial == s01Instance);
  assert(f.multi.info(1).instanceSerial == s02Instance);
  assert(f.multi.info(2).alert == MultiAlert::Intervention);

  SessionBoard four = makeBoard(4, 4, 3, 1, 1);
  four.rows[0].status = BuddyState::Thinking;
  four.rows[1].status = BuddyState::Working;
  four.rows[2].status = BuddyState::PermissionRequired;
  four.rows[3].status = BuddyState::Success;
  f.apply(four, 1400);
  assert(f.multi.count() == 4);
  assert(f.multi.info(0).state == BuddyState::Thinking);
  assert(f.multi.info(1).state == BuddyState::Working);
  assert(f.multi.info(2).state == BuddyState::PermissionRequired);
  assert(f.multi.info(3).state == BuddyState::Success);
  assert(f.multi.info(1).focus && !f.multi.info(0).focus);
  assert(f.multi.info(3).alert == MultiAlert::Success);
  const uint32_t s02Elapsed = f.multi.frame(1).elapsedMs;

  f.apply(three, 2000);
  assert(f.multi.count() == 3);
  assert(f.multi.info(1).instanceSerial == s02Instance);
  assert(f.multi.frame(1).elapsedMs > s02Elapsed);
  f.apply(two, 2100);
  assert(f.multi.count() == 2 && f.multi.info(0).alias[2] == '1');
  assert(f.multi.info(0).instanceSerial == s01Instance);
  f.apply(one, 2200);
  assert(f.multi.count() == 1 && f.multi.info(0).instanceSerial == s01Instance);
  f.apply(empty, 2300);
  assert(f.multi.count() == 0);
}

void focusAndIdentityTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 4, 0, 2);
  board.rows[0].status = BuddyState::Thinking;
  board.rows[1].status = BuddyState::Working;
  board.rows[2].status = BuddyState::Generating;
  board.rows[3].status = BuddyState::Idle;
  f.apply(board, 1000);
  uint32_t instances[4];
  uint32_t events[4];
  for (uint8_t i = 0; i < 4; ++i) {
    instances[i] = f.multi.info(i).instanceSerial;
    events[i] = f.multi.info(i).eventSerial;
  }
  assert(f.multi.select("S02"));
  assert(f.multi.selectedIndex() == 1);
  const uint32_t selectedBefore = instances[1];
  assert(f.multi.selectedInfo() != nullptr &&
         std::strcmp(f.multi.selectedInfo()->alias, "S02") == 0);
  assert(f.multi.selectedFrame() != nullptr);

  board.focus = 2;
  f.apply(board, 1500);
  for (uint8_t i = 0; i < 4; ++i) {
    assert(f.multi.info(i).instanceSerial == instances[i]);
    assert(f.multi.info(i).eventSerial == events[i]);
    assert(f.multi.info(i).alias[2] == static_cast<char>('1' + i));
    assert(!f.multi.info(i).focus || i == 2);
  }
  assert(f.multi.info(2).focus);
  assert(f.multi.selectedIndex() == 1 &&
         f.multi.selectedInfo()->instanceSerial == selectedBefore);
  assert(f.multi.frame(0).elapsedMs < f.multi.frame(3).elapsedMs);
  // Local selection never changes the bridge focus index.
  assert(f.model.sessions().focus == 2);
}

void detachedAndReplacementTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 3, 0, 1);
  board.rows[0].status = BuddyState::Working;
  setRow(board, 1, "S02", BuddyState::Error, true);
  board.rows[2].status = BuddyState::Idle;
  board.rows[3].status = BuddyState::Success;
  f.apply(board, 1000);
  assert(f.multi.count() == 3);
  assert(findVisible(f.multi, "S02") < 0);
  assert(findVisible(f.multi, "S01") == 0);
  assert(findVisible(f.multi, "S03") == 1);
  assert(findVisible(f.multi, "S04") == 2);
  assert(!f.multi.select("S02"));
  assert(f.multi.select("S03"));
  assert(f.multi.selectedInfo()->alias[2] == '3');

  SessionBoard replacement = makeBoard(4, 5, 2, 0, 1);
  setRow(replacement, 0, "S02", BuddyState::Idle);
  setRow(replacement, 1, "S03", BuddyState::Idle);
  setRow(replacement, 2, "S04", BuddyState::Success);
  setRow(replacement, 3, "S05", BuddyState::Working);
  replacement.focus = 3;
  f.apply(replacement, 2000);
  assert(f.multi.count() == 4);
  assert(findVisible(f.multi, "S02") == 0);
  assert(findVisible(f.multi, "S03") == 1);
  assert(findVisible(f.multi, "S04") == 2);
  assert(findVisible(f.multi, "S05") == 3);
  assert(findVisible(f.multi, "S01") < 0);
  assert(f.multi.selectedIndex() == 1);  // S03 selection survived and stayed local
  assert(f.multi.info(3).focus);

  // A selected session that disappears closes the expanded view.
  assert(f.multi.select("S04"));
  SessionBoard withoutS04 = makeBoard(3, 3, 1, 0, 1);
  f.apply(withoutS04, 2100);
  assert(!f.multi.hasSelection() && f.multi.selectedIndex() < 0);
  assert(f.multi.selectedFrame() == nullptr);

  // A selected session that becomes detached closes the expanded view too.
  f.apply(makeBoard(2, 2, 1, 0, 1), 2200);
  assert(f.multi.select("S02"));
  SessionBoard detached = makeBoard(2, 2, 1, 1, 1);
  setRow(detached, 1, "S02", BuddyState::Working, true);
  f.apply(detached, 2300);
  assert(!f.multi.hasSelection());
  assert(f.multi.count() == 1);
}

void moreThanFourTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 7, 3, 0, 2);
  setRow(board, 0, "S02", BuddyState::Idle);
  setRow(board, 1, "S03", BuddyState::Working);
  setRow(board, 2, "S04", BuddyState::Error);
  setRow(board, 3, "S05", BuddyState::Idle);
  f.apply(board, 1000);
  assert(f.multi.count() == 4);
  assert(f.multi.trackedTotal() == 7);
  assert(f.multi.activeSessions() == 3);
  assert(f.multi.clients() == 2);
  assert(f.multi.windowCount() == 4);
  assert(f.multi.additionalSessions() == 3);
  assert(std::strcmp(f.multi.info(0).alias, "S02") == 0);
  assert(std::strcmp(f.multi.info(3).alias, "S05") == 0);

  SessionBoard four = makeBoard(4, 4, 0, 0, 1);
  f.apply(four, 1100);
  assert(f.multi.additionalSessions() == 0);
  assert(f.multi.trackedTotal() == 4 && f.multi.count() == 4);
}

void notificationsTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 3, 0, 1);
  board.rows[0].status = BuddyState::PermissionRequired;
  board.rows[1].status = BuddyState::Error;
  board.rows[2].status = BuddyState::Success;
  board.rows[3].status = BuddyState::Working;
  f.apply(board, 2000);
  assert(f.multi.info(0).alert == MultiAlert::Intervention);
  assert(f.multi.info(1).alert == MultiAlert::Error);
  assert(f.multi.info(2).alert == MultiAlert::Success);
  assert(f.multi.info(3).alert == MultiAlert::None);
  assert(f.multi.info(0).eventSerial == 1);
  assert(f.multi.info(1).eventSerial == 1);
  assert(f.multi.info(2).eventSerial == 1);
  assert(f.multi.info(3).eventSerial == 0);

  f.apply(board, 2100);  // repeated snapshots are deduplicated per session
  assert(f.multi.info(0).eventSerial == 1 && f.multi.info(1).eventSerial == 1 &&
         f.multi.info(2).eventSerial == 1);
  assert(f.multi.info(2).alert == MultiAlert::Success);

  board.focus = 1;  // focus change must not duplicate alerts
  f.apply(board, 2200);
  assert(f.multi.info(0).eventSerial == 1 && f.multi.info(1).eventSerial == 1);
  assert(f.multi.info(1).focus && !f.multi.info(0).focus);

  f.apply(board, 2000 + kMultiSuccessDurationMs - 1);
  assert(f.multi.info(2).alert == MultiAlert::Success);
  f.apply(board, 2000 + kMultiSuccessDurationMs);
  assert(f.multi.info(2).alert == MultiAlert::None);
  assert(f.multi.info(2).eventSerial == 1);
  f.apply(board, 2000 + kMultiSuccessDurationMs + 500);
  assert(f.multi.info(2).alert == MultiAlert::None && f.multi.info(2).eventSerial == 1);

  board.rows[0].status = BuddyState::Working;
  f.apply(board, 8000);
  assert(f.multi.info(0).alert == MultiAlert::None);
  board.rows[0].status = BuddyState::PermissionRequired;
  f.apply(board, 8100);
  assert(f.multi.info(0).alert == MultiAlert::Intervention &&
         f.multi.info(0).eventSerial == 2);
  board.rows[1].status = BuddyState::Working;
  f.apply(board, 8200);
  assert(f.multi.info(1).alert == MultiAlert::None);
  board.rows[1].status = BuddyState::Error;
  f.apply(board, 8300);
  assert(f.multi.info(1).alert == MultiAlert::Error &&
         f.multi.info(1).eventSerial == 2);
  assert(f.multi.info(0).eventSerial == 2);

  // Quiet mode keeps the visual alert indicators while animations are pinned.
  f.quiet = true;
  f.apply(board, 8400);
  assert(f.multi.frame(0).quiet);
  assert(f.multi.info(0).alert == MultiAlert::Intervention);
  assert(f.multi.info(1).alert == MultiAlert::Error);
  f.quiet = false;

  // Detached sessions are excluded from the alert grid.
  SessionBoard detached = board;
  setRow(detached, 1, "S02", BuddyState::Error, true);
  f.apply(detached, 8500);
  assert(f.multi.count() == 3);
  assert(findVisible(f.multi, "S02") < 0);
}

void selectionTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 2, 0, 1);
  f.apply(board, 1000);
  assert(!f.multi.hasSelection() && f.multi.selectedIndex() < 0);

  // Tap simulation through the published cell rectangles.
  const MultiCellRect cell = multiCellRect(4, 2);
  const int16_t tapX = cell.x + cell.w / 2;
  const int16_t tapY = cell.y + cell.h / 2;
  for (uint8_t i = 0; i < 4; ++i) {
    const MultiCellRect candidate = multiCellRect(4, i);
    if (candidate.contains(tapX, tapY)) {
      assert(f.multi.select(f.multi.info(i).alias));
      assert(f.multi.selectedIndex() == static_cast<int8_t>(i));
      break;
    }
  }
  assert(f.multi.hasSelection() && std::strcmp(f.multi.selectedInfo()->alias, "S03") == 0);
  assert(f.multi.selectedFrame() != nullptr);
  assert(!f.multi.select("S99"));

  // Selection persists across focus/state changes but stays local.
  board.focus = 2;
  board.rows[0].status = BuddyState::Working;
  f.apply(board, 2000);
  assert(f.multi.selectedInfo()->alias[2] == '3');
  assert(f.model.sessions().focus == 2);
  f.multi.clearSelection();
  assert(!f.multi.hasSelection());
  assert(f.multi.selectedFrame() == nullptr);

  // Reducing to one session returns to the single-session layout logic.
  f.apply(makeBoard(2, 2, 1, 1, 1), 3000);
  assert(f.multi.select("S02"));
  f.apply(makeBoard(1, 1, 0, 0, 1), 4000);
  assert(f.multi.count() == 1 && !f.multi.hasSelection());
}

void handshakeAndReconnectTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 1, 0, 1);
  board.rows[0].status = BuddyState::PermissionRequired;
  f.apply(board, 1000);
  uint32_t maxInstance = 0;
  for (uint8_t i = 0; i < 4; ++i) {
    assert(f.multi.info(i).instanceSerial > maxInstance);
    maxInstance = f.multi.info(i).instanceSerial;
  }
  assert(f.multi.info(0).eventSerial == 1);
  assert(f.multi.select("S02"));
  assert(f.multi.hasSelection());

  f.connected = false;
  f.update(1100);
  assert(f.multi.count() == 0 && !f.multi.hasSelection());
  assert(f.multi.trackedTotal() == 0 && f.multi.activeSessions() == 0);

  f.connected = true;
  f.epoch = 2;
  f.apply(board, 1200);
  assert(f.multi.count() == 4 && !f.multi.hasSelection());
  for (uint8_t i = 0; i < 4; ++i) {
    assert(f.multi.info(i).instanceSerial > maxInstance);
    maxInstance = f.multi.info(i).instanceSerial;
  }
  assert(f.multi.info(0).eventSerial == 1);

  // A new handshake while connected rebuilds alias associations.
  assert(f.multi.select("S01"));
  f.epoch = 3;
  SessionBoard renamed = makeBoard(4, 4, 1, 0, 1);
  setRow(renamed, 0, "S05", BuddyState::Idle);
  setRow(renamed, 1, "S06", BuddyState::Working);
  setRow(renamed, 2, "S07", BuddyState::Error);
  setRow(renamed, 3, "S08", BuddyState::Idle);
  f.apply(renamed, 1300);
  assert(f.multi.count() == 4 && !f.multi.hasSelection());
  assert(std::strcmp(f.multi.info(0).alias, "S05") == 0);
  for (uint8_t i = 0; i < 4; ++i) {
    assert(f.multi.info(i).instanceSerial > maxInstance);
    maxInstance = f.multi.info(i).instanceSerial;
  }
  assert(f.multi.info(2).alert == MultiAlert::Error);
}

void smartModesCompatibilityTest() {
  Fixture f;
  SessionBoard board = makeBoard(4, 4, 1, 1, 1);
  board.rows[0].status = BuddyState::Idle;
  board.rows[1].status = BuddyState::Working;
  board.rows[2].status = BuddyState::Idle;
  board.rows[3].status = BuddyState::Idle;
  f.apply(board, 1000);
  assert(f.multi.count() == 4 && f.multi.info(1).state == BuddyState::Working);

  SmartBuddy smart;
  smart.begin(1000, SmartMode::Auto, SmartApp::Crypto);
  f.model.setState(BuddyState::Working, 1100);
  f.model.mutableMetrics().sessionsKnown = true;
  f.model.mutableMetrics().activeSessions = 1;
  SmartAction action = smart.update(1100, f.model, true, true);
  assert(action.activityStarted && action.switchApp && action.app == SmartApp::Buddy);
  f.update(1100);
  assert(f.multi.count() == 4);
  f.model.setState(BuddyState::Idle, 2000);
  f.model.mutableMetrics().activeSessions = 0;
  board.active = 0;
  for (uint8_t i = 0; i < 4; ++i) board.rows[i].status = BuddyState::Idle;
  f.apply(board, 2000);
  smart.update(2000, f.model, true, true);
  action = smart.update(12000, f.model, true, true);
  assert(action.switchApp && action.app == SmartApp::Crypto);
  assert(f.multi.count() == 4);

  smart.begin(1000, SmartMode::Manual, SmartApp::Crypto);
  action = smart.update(1100, f.model, true, true);
  assert(!action.switchApp);
  assert(f.multi.count() == 4);

  smart.begin(1000, SmartMode::BuddyOnly, SmartApp::Crypto);
  assert(smart.displayedApp() == SmartApp::Buddy && smart.desiredApp() == SmartApp::Buddy);
  action = smart.update(1100, f.model, true, true);
  assert(!action.switchApp);
  assert(f.multi.count() == 4);
}

void millisWrapTest() {
  Fixture f;
  const uint32_t start = UINT32_MAX - 2000u;
  SessionBoard board = makeBoard(2, 2, 1, 0, 1);
  board.rows[0].status = BuddyState::Success;
  board.rows[1].status = BuddyState::Idle;
  f.apply(board, start);
  assert(f.multi.count() == 2);
  assert(f.multi.info(0).alert == MultiAlert::Success);
  assert(f.multi.info(0).eventSerial == 1);

  f.apply(board, start + kMultiSuccessDurationMs - 1u);
  assert(f.multi.info(0).alert == MultiAlert::Success);
  f.apply(board, start + kMultiSuccessDurationMs);
  assert(f.multi.info(0).alert == MultiAlert::None);
  f.apply(board, start + kMultiSuccessDurationMs + 100u);  // wraps past UINT32_MAX
  assert(f.multi.info(0).alert == MultiAlert::None && f.multi.info(0).eventSerial == 1);

  // A new event after wrap is still delivered.
  board.rows[0].status = BuddyState::Working;
  f.apply(board, 1000);
  board.rows[0].status = BuddyState::Error;
  f.apply(board, 1100);
  assert(f.multi.info(0).alert == MultiAlert::Error && f.multi.info(0).eventSerial == 2);

  // Animation contexts and selection remain valid across the wrap.
  assert(f.multi.select("S02"));
  f.apply(board, 1200);
  assert(f.multi.hasSelection() && f.multi.selectedInfo()->alias[2] == '2');
}

void wireProtocolTest() {
  StateManager model;
  model.begin(0);
  ProtocolParser parser;
  parser.begin(1, "0.2.1");
  auto feed = [&](const char* line, uint32_t now) {
    return parser.handleLine(line, std::strlen(line), now, model);
  };
  assert(parser.handshakeEpoch() == 0);
  assert(feed(R"({"v":1,"type":"ready","seq":1,"data":{"bridge":"0.3.0","proto":1,"run":"8f2c1a4b"}})", 1000) == ParseCode::Ok);
  assert(parser.handshakeEpoch() == 1);
  assert(feed(R"({"v":1,"type":"config","seq":2,"data":{"autoReturnSeconds":60,"gestures":{"debounceMs":35,"doublePressWindowMs":350,"longPressMs":1500,"veryLongPressMs":5000},"source":"live"}})", 1001) == ParseCode::Ok);
  assert(feed(R"({"v":1,"type":"state","seq":3,"data":{"status":"working","activeSessions":3,"connection":{"bridge":"ready","opencode":"connected"},"versions":{"bridge":"0.3.0","protocol":1},"source":"live"}})", 1002) == ParseCode::Ok);
  const char* sessionsLine = R"({"v":1,"type":"sessions","seq":4,"data":{"mode":"auto","total":5,"active":3,"clients":2,"focus":0,"list":[{"a":"S01","m":"Model1","s":"working","k":1,"ti":1200},{"a":"S02","m":"Model2","s":"idle","d":1},{"a":"S03","m":"Model3","s":"permission_required","k":3,"ti":10,"to":20},{"a":"S04","m":"Model4","s":"error"}]}})";
  assert(feed(sessionsLine, 1003) == ParseCode::Ok);
  assert(parser.sessionsSupported());
  assert(model.sessions().known && model.sessions().count == 4);
  assert(parser.handshakeEpoch() == 1);

  MultiBuddyManager multi;
  multi.update(1004, model, true, false, parser.handshakeEpoch());
  assert(multi.count() == 3);
  assert(findVisible(multi, "S02") < 0);
  assert(multi.info(0).alias[2] == '1' && multi.info(0).inputKnown &&
         multi.info(0).input == 1200 && !multi.info(0).outputKnown);
  assert(multi.info(2).alert == MultiAlert::Error);
  assert(multi.info(1).alert == MultiAlert::Intervention);
  assert(multi.trackedTotal() == 5 && multi.activeSessions() == 3 &&
         multi.clients() == 2 && multi.additionalSessions() == 1);

  // A second ready (seq 1) starts a new bridge session and bumps the epoch.
  assert(feed(R"({"v":1,"type":"ready","seq":1,"data":{"bridge":"0.3.0","proto":1,"run":"8f2c1a4b"}})", 1100) == ParseCode::Ok);
  assert(parser.handshakeEpoch() == 2);
  const uint32_t before = multi.info(0).instanceSerial;
  multi.update(1200, model, true, false, parser.handshakeEpoch());
  assert(multi.count() == 3);
  assert(multi.info(0).instanceSerial > before);
}

}  // namespace

int main() {
  identityWindowTest();
  layoutsTest();
  transitionCountsTest();
  focusAndIdentityTest();
  detachedAndReplacementTest();
  moreThanFourTest();
  notificationsTest();
  selectionTest();
  handshakeAndReconnectTest();
  smartModesCompatibilityTest();
  millisWrapTest();
  wireProtocolTest();
  puts("OK: Multi-Buddy layouts, transitions, identities, focus, detached sessions, alerts, selection, handshake, modes and millis wrap");
  return 0;
}
