#pragma once

#include "crypto_dashboard.h"

// Preferences and their UI copies belong to the display task.
void loadCryptoPreferences();
CryptoPrivacy cryptoPrivacy();
bool setCryptoPrivacy(CryptoPrivacy privacy);
PriceThreshold cryptoThreshold(CryptoAsset asset, AlertDirection direction);
bool setCryptoThreshold(CryptoAsset asset, AlertDirection direction, PriceThreshold threshold);

// Only the network task supplies new validated samples. The UI consumes alerts.
void observeCryptoPrice(CryptoAsset asset, double price, uint32_t source);
bool takeCryptoAlert(PriceAlert& alert);
