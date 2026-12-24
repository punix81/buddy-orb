#include "../../firmware/NiceMCU/smart_buddy.h"
#include "../../firmware/NiceMCU/smart_preferences.h"
#include "../../firmware/NiceMCU/buddy/ProtocolParser.h"

#include <Preferences.h>

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace buddy;

namespace {

struct Harness {
  StateManager model;
  SmartBuddy smart;
  bool connected = true;
  uint32_t now = 1000;

  Harness(SmartMode mode = SmartMode::Auto, SmartApp app = SmartApp::Crypto) {
    model.begin(0);
    model.setState(BuddyState::Idle, 0);
    model.mutableMetrics().sessionsKnown = true;
    model.mutableMetrics().activeSessions = 0;
    smart.begin(now, mode, app);
  }

  void setState(BuddyState state) { model.setState(state, now); }
  void setActive(uint16_t count) {
    auto& metrics = model.mutableMetrics();
    metrics.sessionsKnown = true;
    metrics.activeSessions = count;
  }
  void setSessions(const SessionBoard& board) { model.setSessions(board); }
  SmartAction tick(uint32_t time, bool appVisible = true) {
    now = time;
    return smart.update(time, model, connected, appVisible);
  }
};

SessionBoard twoSessions(BuddyState first, BuddyState second, int focus = 0) {
  SessionBoard board;
  board.known = true;
  board.total = 2;
  board.active = (first != BuddyState::Idle || second != BuddyState::Idle) ? 2 : 0;
  board.count = 2;
  board.focus = static_cast<int8_t>(focus);
  std::strcpy(board.rows[0].alias, "S01");
  board.rows[0].status = first;
  std::strcpy(board.rows[1].alias, "S02");
  board.rows[1].status = second;
  return board;
}

void appSwitchAndReturnTest() {
  Harness h(SmartMode::Auto, SmartApp::Crypto);
  SmartAction a = h.tick(2000);
  assert(!a.switchApp && h.smart.displayedApp() == SmartApp::Crypto);

  h.setState(BuddyState::Working);
  h.setActive(1);
  a = h.tick(2100);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  assert(h.smart.autoOverride() && h.smart.activitySerial() == 1);

  a = h.tick(2200);  // Repeated snapshot must not restart or re-switch.
  assert(!a.activityStarted && !a.switchApp && h.smart.activitySerial() == 1);

  // Long task (more than 10 simulated minutes) keeps Buddy displayed.
  for (uint32_t t = 10 * 60 * 1000; t <= 12 * 60 * 1000; t += 30000) {
    a = h.tick(t);
    assert(!a.switchApp && !a.activityStarted && !h.smart.returnPending());
  }
  assert(h.smart.displayedApp() == SmartApp::Buddy && h.smart.activitySerial() == 1);

  h.setState(BuddyState::Idle);
  h.setActive(0);
  a = h.tick(1000000);
  assert(!a.switchApp && h.smart.returnPending());
  a = h.tick(1009999);
  assert(!a.switchApp && h.smart.returnPending());
  a = h.tick(1010000);
  assert(a.switchApp && a.app == SmartApp::Crypto);
  assert(!h.smart.autoOverride() && !h.smart.returnPending());

  // Two successive tasks separated by a rest shorter than 10 s.
  h.setState(BuddyState::Working);
  h.setActive(1);
  a = h.tick(1020000);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  h.setState(BuddyState::Idle);
  h.setActive(0);
  a = h.tick(1030000);
  assert(h.smart.returnPending());
  a = h.tick(1035000);
  assert(h.smart.returnPending() && !a.switchApp);
  h.setState(BuddyState::Working);
  h.setActive(1);
  a = h.tick(1036000);
  assert(a.activityStarted && h.smart.activitySerial() == 3 && !h.smart.returnPending());
  assert(!a.switchApp && h.smart.displayedApp() == SmartApp::Buddy);
  h.setState(BuddyState::Idle);
  h.setActive(0);
  h.tick(1040000);
  a = h.tick(1050000);
  assert(a.switchApp && a.app == SmartApp::Crypto);
}

void weatherReturnAndManualOverrideTest() {
  Harness h(SmartMode::Auto, SmartApp::Crypto);
  h.smart.onManualAppSelected(SmartApp::ClockWeather, 1500);
  assert(h.smart.displayedApp() == SmartApp::ClockWeather);
  h.setState(BuddyState::Working);
  h.setActive(1);
  auto a = h.tick(2000);
  assert(a.switchApp && a.app == SmartApp::Buddy);
  h.setState(BuddyState::Idle);
  h.setActive(0);
  h.tick(3000);
  a = h.tick(13000);
  assert(a.switchApp && a.app == SmartApp::ClockWeather);

  // Manual change during a task is respected and suppresses another automatic
  // switch for the same activity, including Thinking -> Working transitions.
  h.setState(BuddyState::Working);
  h.setActive(1);
  a = h.tick(20000);
  assert(a.switchApp && a.app == SmartApp::Buddy);
  h.smart.onManualAppSelected(SmartApp::ClockWeather, 20100);
  assert(h.smart.displayedApp() == SmartApp::ClockWeather && h.smart.suppressed());
  a = h.tick(20200);
  assert(!a.switchApp && h.smart.displayedApp() == SmartApp::ClockWeather);
  h.setState(BuddyState::Thinking);
  a = h.tick(20300);
  assert(!a.switchApp && !a.activityStarted);
  h.setState(BuddyState::Working);
  a = h.tick(20400);
  assert(!a.switchApp && !a.activityStarted);
  h.setState(BuddyState::Idle);
  h.setActive(0);
  a = h.tick(20500);
  assert(!a.switchApp && !h.smart.returnPending());
  // A new activity re-arms AUTO switching.
  h.setState(BuddyState::Working);
  h.setActive(1);
  a = h.tick(30000);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  assert(h.smart.activitySerial() == 3);
}

void multipleSessionsAndFocusTest() {
  Harness h(SmartMode::Auto, SmartApp::Crypto);
  SessionBoard board = twoSessions(BuddyState::Working, BuddyState::Working, 0);
  h.setSessions(board);
  h.setActive(2);
  h.setState(BuddyState::Working);
  auto a = h.tick(2000);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  const uint32_t firstActivity = h.smart.activitySerial();

  // The fourth row/window refresh without a focus change is not a new activity.
  board.focus = 0;
  board.rows[0].inputKnown = true;
  board.rows[0].input = 1500;
  h.setSessions(board);
  a = h.tick(2100);
  assert(!a.activityStarted && !a.switchApp);

  // A manual selection during the activity stays respected until a new focus
  // activity appears.
  h.smart.onManualAppSelected(SmartApp::Crypto, 2200);
  a = h.tick(2300);
  assert(!a.switchApp && h.smart.displayedApp() == SmartApp::Crypto);
  board.focus = 1;
  h.setSessions(board);
  a = h.tick(2400);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  assert(h.smart.activitySerial() == firstActivity + 1);

  // A background active session keeps the companion in Buddy even while the
  // focused session is idle.
  SessionBoard background = twoSessions(BuddyState::Idle, BuddyState::Working, 0);
  h.setSessions(background);
  h.setActive(2);
  h.setState(BuddyState::Idle);
  a = h.tick(3000);
  assert(!a.switchApp && !h.smart.returnPending());
  assert(h.smart.displayedApp() == SmartApp::Buddy);

  // Only when every session is at rest does the 10 s return start.
  SessionBoard idle = twoSessions(BuddyState::Idle, BuddyState::Idle, 0);
  h.setSessions(idle);
  h.setActive(0);
  h.setState(BuddyState::Idle);
  a = h.tick(4000);
  assert(h.smart.returnPending() && !a.switchApp);
  a = h.tick(14000);
  assert(a.switchApp && a.app == SmartApp::Crypto);
}

void lastClientExitTest() {
  Harness h(SmartMode::Auto, SmartApp::ClockWeather);
  auto board = twoSessions(BuddyState::PermissionRequired, BuddyState::Idle);
  board.clients = 2;
  h.setSessions(board);
  h.setState(BuddyState::PermissionRequired);
  assert(h.tick(2000).switchApp && h.smart.notificationVisible());
  board.rows[0].disconnected = true;
  board.clients = 1;
  board.active = 0;
  h.setSessions(board);
  h.setState(BuddyState::Idle);
  const auto resolved = h.tick(2100);
  assert(!resolved.switchApp && !board.allDetached());
  assert(resolved.notificationCleared && !h.smart.notificationVisible());
  board.rows[1].disconnected = true;
  board.total = 5;
  assert(!board.allDetached());  // another session may be outside the window
  board.clients = 0;
  h.setSessions(board);
  h.setState(BuddyState::Offline);
  const auto exit = h.tick(2200);
  assert(exit.switchApp && exit.app == SmartApp::ClockWeather);
  assert(!exit.notificationCleared && !h.smart.notificationVisible());
  assert(!h.tick(2300).switchApp);
  board = twoSessions(BuddyState::Working, BuddyState::Idle);
  h.setSessions(board);
  assert(h.tick(2400).switchApp);
  board = SessionBoard{};
  board.known = true;
  h.setSessions(board);
  h.setState(BuddyState::Idle);
  assert(h.tick(2500).switchApp);
  for (auto mode : {SmartMode::Manual, SmartMode::BuddyOnly}) {
    Harness pinned(mode, SmartApp::Buddy);
    pinned.setSessions(board);
    assert(!pinned.tick(3000).switchApp && pinned.smart.displayedApp() == SmartApp::Buddy);
  }
}

void notificationsTest() {
  Harness h(SmartMode::Auto, SmartApp::Crypto);
  h.setState(BuddyState::PermissionRequired);
  h.setActive(1);
  h.model.mutableMetrics().pendingPermissions = 1;
  auto a = h.tick(2000);
  assert(a.activityStarted && a.switchApp && a.app == SmartApp::Buddy);
  assert(a.notificationRaised && h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::Permission);
  assert(h.smart.notificationSerial() == 1);

  a = h.tick(2100);  // Repeated snapshot of the same permission.
  assert(!a.notificationRaised && h.smart.notificationSerial() == 1);
  assert(h.smart.dismissNotification());
  assert(!h.smart.notificationVisible());
  a = h.tick(2200);  // Local close only; the same event must not re-notify.
  assert(!a.notificationRaised && h.smart.notificationSerial() == 1);
  assert(h.model.state() == BuddyState::PermissionRequired);

  h.model.mutableMetrics().pendingPermissions = 0;
  h.setState(BuddyState::Idle);
  h.setActive(0);
  h.tick(2300);
  h.setState(BuddyState::PermissionRequired);
  h.setActive(1);
  h.model.mutableMetrics().pendingPermissions = 1;
  a = h.tick(2400);
  assert(a.notificationRaised && h.smart.notificationSerial() == 2);

  // A focus change while the same kind of request is shown is a new event.
  Harness focused(SmartMode::Auto, SmartApp::Crypto);
  SessionBoard board = twoSessions(BuddyState::PermissionRequired, BuddyState::PermissionRequired, 0);
  focused.setSessions(board);
  focused.setActive(2);
  focused.setState(BuddyState::PermissionRequired);
  focused.model.mutableMetrics().pendingPermissions = 1;
  a = focused.tick(2000);
  assert(a.notificationRaised && focused.smart.notificationSerial() == 1);
  focused.smart.dismissNotification();
  board.focus = 1;
  focused.setSessions(board);
  a = focused.tick(2100);
  assert(a.notificationRaised && focused.smart.notificationSerial() == 2);

  // Manual mode never switches app, but still presents every kind of priority
  // notification exactly once per event.
  Harness manual(SmartMode::Manual, SmartApp::Crypto);
  manual.setState(BuddyState::Working);
  manual.setActive(1);
  a = manual.tick(2000);
  assert(!a.switchApp && !a.notificationRaised);
  manual.setState(BuddyState::UserInputRequired);
  manual.model.mutableMetrics().pendingQuestions = 1;
  a = manual.tick(2100);
  assert(!a.switchApp && a.notificationRaised && a.app == SmartApp::Crypto);
  assert(manual.smart.notificationKind() == SmartNotificationKind::UserInput);
  manual.smart.dismissNotification();
  a = manual.tick(2200);
  assert(!a.notificationRaised);
  manual.model.mutableMetrics().pendingQuestions = 0;
  manual.setState(BuddyState::Error);
  a = manual.tick(2300);
  assert(a.notificationRaised && manual.smart.notificationKind() == SmartNotificationKind::Error);
  a = manual.tick(2400);
  assert(!a.notificationRaised);
  manual.setState(BuddyState::Idle);
  manual.tick(2500);
  manual.setState(BuddyState::Success);
  a = manual.tick(2600);
  assert(a.notificationRaised &&
         manual.smart.notificationKind() == SmartNotificationKind::TaskComplete);
  a = manual.tick(2700);
  assert(!a.notificationRaised);
  manual.setState(BuddyState::Idle);
  manual.tick(2800);
  manual.setState(BuddyState::Success);
  a = manual.tick(2900);
  assert(a.notificationRaised && manual.smart.notificationSerial() == 4);
}

void taskCompleteNotificationExpiryTest() {
  Harness h(SmartMode::Manual, SmartApp::Crypto);
  h.setState(BuddyState::Success);
  SmartAction a = h.tick(2000);
  assert(a.notificationRaised && h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::TaskComplete);

  // The bridge reports SUCCESS only for its terminal TTL. Once the state
  // leaves SUCCESS the completion banner must release the view by itself.
  h.setState(BuddyState::Idle);
  a = h.tick(2100);
  assert(a.notificationCleared && !h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::None);
  a = h.tick(2200);
  assert(!a.notificationCleared && !a.notificationRaised);

  // A fresh task completion raises a new banner and clears on a new phase too.
  h.setState(BuddyState::Working);
  h.tick(2300);
  h.setState(BuddyState::Success);
  a = h.tick(2400);
  assert(a.notificationRaised && h.smart.notificationVisible());
  h.setState(BuddyState::Thinking);
  a = h.tick(2500);
  assert(a.notificationCleared && !h.smart.notificationVisible());

  // Prompt and error banners also clear when the event is resolved without a
  // touch, otherwise the underlying view would stay frozen.
  h.setState(BuddyState::PermissionRequired);
  a = h.tick(2600);
  assert(a.notificationRaised && h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::Permission);
  h.setState(BuddyState::Idle);
  a = h.tick(2700);
  assert(a.notificationCleared && !h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::None);

  h.setState(BuddyState::Error);
  a = h.tick(2800);
  assert(a.notificationRaised && h.smart.notificationVisible());
  assert(h.smart.notificationKind() == SmartNotificationKind::Error);
  h.setState(BuddyState::Idle);
  a = h.tick(2900);
  assert(a.notificationCleared && !h.smart.notificationVisible());
}

void disconnectReconnectTest() {
  Harness h(SmartMode::Auto, SmartApp::Crypto);
  h.setState(BuddyState::PermissionRequired);
  h.setActive(1);
  h.model.mutableMetrics().pendingPermissions = 1;
  auto a = h.tick(2000);
  assert(a.switchApp && a.notificationRaised);

  h.connected = false;
  h.model.begin(2100);
  assert(!h.model.metrics().sessionsKnown && h.model.metrics().activeSessions == 0);
  assert(!h.model.versions().bridgeKnown);
  a = h.tick(2200);
  assert(a.notificationCleared && !h.smart.notificationVisible());
  assert(!h.smart.busy());

  // An active reconnect cancels the pending AUTO return and starts a new task.
  h.model.setState(BuddyState::Working, 2300);
  h.model.mutableMetrics().sessionsKnown = true;
  h.model.mutableMetrics().activeSessions = 1;
  h.connected = true;
  a = h.tick(2400);
  assert(a.activityStarted && !a.switchApp && !h.smart.returnPending());
  assert(h.smart.displayedApp() == SmartApp::Buddy);

  // Disconnect during a task, then return to the user app after 10 s offline.
  h.connected = false;
  h.model.begin(3000);
  a = h.tick(3100);
  assert(!a.switchApp && h.smart.returnPending());
  a = h.tick(13100);
  assert(a.switchApp && a.app == SmartApp::Crypto);

  // Reconnect in Idle: the connection recovers without an unwanted switch.
  h.connected = true;
  h.model.begin(14000);
  h.model.setState(BuddyState::Idle, 14000);
  h.model.mutableMetrics().sessionsKnown = true;
  h.model.mutableMetrics().activeSessions = 0;
  a = h.tick(14100);
  assert(!a.switchApp && h.smart.displayedApp() == SmartApp::Crypto);
}

void modePersistenceAndBuddyOnlyTest() {
  Preferences::nvs.clear();
  Preferences::writeFails = false;
  assert(loadSmartMode() == SmartMode::Auto);

  {
    SmartBuddy smart;
    smart.begin(1000, loadSmartMode(), SmartApp::Crypto);
    smart.setMode(SmartMode::Manual, 1100);
    assert(saveSmartMode(smart.mode()));
    assert(Preferences::nvs.at("opencode/appMode") == 1);
  }
  {
    SmartBuddy smart;
    smart.begin(2000, loadSmartMode(), SmartApp::Crypto);
    assert(smart.mode() == SmartMode::Manual);
    StateManager model;
    model.begin(2000);
    model.setState(BuddyState::Working, 2000);
    model.mutableMetrics().sessionsKnown = true;
    model.mutableMetrics().activeSessions = 1;
    const SmartAction action = smart.update(2100, model, true, true);
    assert(!action.switchApp && !action.notificationRaised);
  }

  assert(saveSmartMode(SmartMode::BuddyOnly));
  assert(loadSmartMode() == SmartMode::BuddyOnly);
  {
    SmartBuddy smart;
    smart.begin(3000, loadSmartMode(), SmartApp::Crypto);
    assert(smart.displayedApp() == SmartApp::Buddy);
    assert(smart.desiredApp() == SmartApp::Buddy);
    StateManager model;
    model.begin(3000);
    model.setState(BuddyState::Idle, 3000);
    model.mutableMetrics().sessionsKnown = true;
    model.mutableMetrics().activeSessions = 0;
    SmartAction action = smart.update(3100, model, true, true);
    assert(!action.switchApp && smart.displayedApp() == SmartApp::Buddy);
    smart.onManualAppSelected(SmartApp::ClockWeather, 3200);
    assert(smart.displayedApp() == SmartApp::ClockWeather);
    model.setState(BuddyState::Working, 3300);
    model.mutableMetrics().activeSessions = 1;
    action = smart.update(3300, model, true, true);
    assert(action.activityStarted && action.switchApp && action.app == SmartApp::Buddy);
    // At rest, BUDDY ONLY keeps Buddy permanently.
    model.setState(BuddyState::Idle, 4000);
    model.mutableMetrics().activeSessions = 0;
    smart.update(4000, model, true, true);
    action = smart.update(20000, model, true, true);
    assert(!action.switchApp && smart.displayedApp() == SmartApp::Buddy);
  }

  // Changing AUTO -> MANUAL while the Buddy override is visible keeps Buddy on
  // screen under manual control instead of jumping on the mode change.
  {
    SmartBuddy smart;
    smart.begin(5000, SmartMode::Auto, SmartApp::Crypto);
    StateManager model;
    model.begin(5000);
    model.setState(BuddyState::Working, 5000);
    model.mutableMetrics().sessionsKnown = true;
    model.mutableMetrics().activeSessions = 1;
    SmartAction action = smart.update(5100, model, true, true);
    assert(action.switchApp && action.app == SmartApp::Buddy);
    smart.setMode(SmartMode::Manual, 5200);
    assert(smart.displayedApp() == SmartApp::Buddy);
    assert(smart.desiredApp() == SmartApp::Buddy);
    action = smart.update(5300, model, true, true);
    assert(!action.switchApp);
  }

  Preferences::nvs["opencode/appMode"] = 99;
  assert(loadSmartMode() == SmartMode::Auto);
  Preferences::writeFails = true;
  assert(!saveSmartMode(SmartMode::Manual));
  assert(loadSmartMode() == SmartMode::Auto);
  Preferences::writeFails = false;
  assert(!saveSmartMode(static_cast<SmartMode>(7)));
}

void millisWrapTest() {
  const uint32_t begin = 0xFFFFF800u;
  const uint32_t busyAt = begin + 100u;
  const uint32_t restAt = 0xFFFFFE00u;
  StateManager model;
  model.begin(begin);
  model.mutableMetrics().sessionsKnown = true;
  model.mutableMetrics().activeSessions = 0;
  model.setState(BuddyState::Idle, begin);
  SmartBuddy smart;
  smart.begin(begin, SmartMode::Auto, SmartApp::Crypto);

  model.setState(BuddyState::Working, busyAt);
  model.mutableMetrics().activeSessions = 1;
  SmartAction action = smart.update(busyAt, model, true, true);
  assert(action.activityStarted && action.switchApp && action.app == SmartApp::Buddy);

  model.setState(BuddyState::Idle, restAt);
  model.mutableMetrics().activeSessions = 0;
  action = smart.update(restAt, model, true, true);
  assert(!action.switchApp && smart.returnPending());
  action = smart.update(restAt + 9999u, model, true, true);
  assert(!action.switchApp && smart.returnPending());
  action = smart.update(restAt + 10000u, model, true, true);
  assert(action.switchApp && action.app == SmartApp::Crypto);
  assert(!smart.returnPending());
}

void formattingTest() {
  char out[24];
  formatSmartDuration(0, true, out, sizeof(out));
  assert(std::strcmp(out, "00:00") == 0);
  formatSmartDuration(125, true, out, sizeof(out));
  assert(std::strcmp(out, "02:05") == 0);
  formatSmartDuration(3725, true, out, sizeof(out));
  assert(std::strcmp(out, "1:02:05") == 0);
  formatSmartDuration(10, false, out, sizeof(out));
  assert(std::strcmp(out, "--") == 0);
  formatSmartCount(0, true, out, sizeof(out));
  assert(std::strcmp(out, "0") == 0);
  formatSmartCount(1500, true, out, sizeof(out));
  assert(std::strcmp(out, "1.5k") == 0);
  formatSmartCount(1234567, true, out, sizeof(out));
  assert(std::strcmp(out, "1.2M") == 0);
  formatSmartCount(42, false, out, sizeof(out));
  assert(std::strcmp(out, "--") == 0);

  Harness h;
  h.model.mutableMetrics().elapsedKnown = true;
  h.model.mutableMetrics().elapsedSeconds = 65;
  h.model.mutableMetrics().tokens.totalKnown = true;
  h.model.mutableMetrics().tokens.total = 18400;
  h.model.mutableMetrics().activeSessions = 2;
  h.model.mutableMetrics().tools.known = 7;
  h.model.mutableMetrics().tools.success = 21;
  h.model.mutableMetrics().tools.failed = 1;
  h.model.mutableMetrics().tools.running = 1;
  SmartMetricsText text;
  formatSmartMetrics(h.model.metrics(), h.model.sessions(), text);
  assert(std::strcmp(text.duration, "01:05") == 0);
  assert(std::strcmp(text.tokens, "18.4k") == 0);
  assert(std::strcmp(text.sessions, "2") == 0);
  assert(std::strcmp(text.tools, "23") == 0);
}

void wireProtocolTest() {
  StateManager model;
  model.begin(0);
  ProtocolParser parser;
  parser.begin(1, "0.2.1");
  auto feed = [&](const char* line, uint32_t now) {
    return parser.handleLine(line, std::strlen(line), now, model);
  };
  assert(feed(R"({"v":1,"type":"ready","seq":1,"data":{"bridge":"0.3.0","proto":1,"run":"8f2c1a4b"}})", 1000) == ParseCode::Ok);
  assert(feed(R"({"v":1,"type":"config","seq":2,"data":{"autoReturnSeconds":60,"gestures":{"debounceMs":35,"doublePressWindowMs":350,"longPressMs":1500,"veryLongPressMs":5000},"source":"live"}})", 1001) == ParseCode::Ok);
  const char* stateLine = R"({"v":1,"type":"state","seq":3,"data":{"status":"working","activeSessions":2,"connection":{"bridge":"ready","opencode":"connected"},"versions":{"bridge":"0.3.0","protocol":1},"source":"live","elapsedSeconds":125,"tokens":{"input":1000,"output":500},"tools":{"success":2,"failed":1,"running":1}}})";
  assert(feed(stateLine, 1002) == ParseCode::Ok);
  const char* sessionsLine = R"({"v":1,"type":"sessions","seq":4,"data":{"mode":"auto","total":2,"active":2,"clients":1,"focus":0,"list":[{"a":"S01","m":"Model","s":"working","k":0},{"a":"S02","m":"Model2","s":"idle"}]}})";
  assert(feed(sessionsLine, 1003) == ParseCode::Ok);
  assert(model.sessions().known && model.sessions().count == 2);
  assert(model.sessions().focus == 0 && std::strcmp(model.sessions().rows[0].alias, "S01") == 0);
  assert(model.metrics().elapsedKnown && model.metrics().elapsedSeconds == 125);

  SmartBuddy smart;
  smart.begin(1000, SmartMode::Auto, SmartApp::Crypto);
  const SmartAction action = smart.update(1004, model, true, true);
  assert(action.activityStarted && action.switchApp && action.app == SmartApp::Buddy);
  SmartMetricsText text;
  formatSmartMetrics(model.metrics(), model.sessions(), text);
  assert(std::strcmp(text.duration, "02:05") == 0);
  assert(std::strcmp(text.tokens, "1.5k") == 0);
  assert(std::strcmp(text.sessions, "2") == 0);
  assert(std::strcmp(text.tools, "4") == 0);
}

}  // namespace

int main() {
  appSwitchAndReturnTest();
  weatherReturnAndManualOverrideTest();
  multipleSessionsAndFocusTest();
  lastClientExitTest();
  notificationsTest();
  taskCompleteNotificationExpiryTest();
  disconnectReconnectTest();
  modePersistenceAndBuddyOnlyTest();
  millisWrapTest();
  formattingTest();
  wireProtocolTest();
  puts("OK: Smart Buddy modes, auto return, manual override, sessions/focus, notifications, USB recovery, NVS mode and millis wrap");
  return 0;
}
