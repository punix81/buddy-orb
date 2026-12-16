#pragma once

#include "crypto_dashboard.h"

using CryptoAlertHandler = void (*)(const PriceAlert&);

void dashboardBegin();
bool dashboardUpdate();
void dashboardStartNetwork();
// Optional output called once when the corresponding visual notification opens.
void dashboardSetAlertHandler(CryptoAlertHandler handler);
