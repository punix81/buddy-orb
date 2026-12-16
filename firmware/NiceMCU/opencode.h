#pragma once

#include "touch.h"

void buddySerialBegin();
void buddySerialPoll();
void buddyBegin(bool resetHome);
void buddyUpdate(const TouchPoint* tap);
