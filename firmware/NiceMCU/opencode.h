#pragma once

#include "rect.h"
#include "smart_buddy.h"
#include "touch.h"

inline constexpr Rect BuddyModeButton = {66, 0, 188, 36};
inline constexpr Rect BuddyNoticeClose = {242, 190, 60, 34};

void buddySerialBegin();
void buddySerialPoll();
void buddyBegin(bool resetHome);
void buddyUpdate(const TouchPoint* tap);
const buddy::StateManager& buddyModel();
bool buddyConnected();
buddy::SmartBuddy& buddySmartController();
void buddyDrawNotification(buddy::SmartNotificationKind kind);
bool buddyMultiVisible();
bool buddyExpandedActive();
void buddyCloseExpanded();
