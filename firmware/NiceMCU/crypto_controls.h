#pragma once

#include "crypto_dashboard.h"

struct Rect;

void drawPrivacyButton(const Rect& bounds, CryptoPrivacy privacy);
void openThresholdEditor(CryptoAsset asset);
bool touchThresholdEditor(int16_t x, int16_t y);
void drawPriceAlert(const PriceAlert& alert);
bool touchPriceAlert(int16_t x, int16_t y);
