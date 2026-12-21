#pragma once

#include "touch.h"
#include "crypto_dashboard.h"

void dashboardBegin(bool resetHome);
void dashboardUpdate(const TouchPoint* tap);
bool dashboardEditing();
bool dashboardHome();

using CryptoAlertHandler = void (*)(const PriceAlert&);
void dashboardSetAlertHandler(CryptoAlertHandler handler);
