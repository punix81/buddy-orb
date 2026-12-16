#include "crypto_preferences.h"

#include <Preferences.h>
#include <freertos/FreeRTOS.h>

namespace {

constexpr const char* Namespace = "crypto-dash";
constexpr const char* PrivacyKey = "privacy";
constexpr const char* ThresholdKeys[2][2] = {{"btc-upper", "btc-lower"}, {"eth-upper", "eth-lower"}};

CryptoPrivacy privacy;
PriceThreshold thresholds[2][2];
PriceAlerts alerts;
portMUX_TYPE alertMux = portMUX_INITIALIZER_UNLOCKED;

}  // namespace

void loadCryptoPreferences() {
  Preferences preferences;
  // Create the namespace on first boot, before any settings have been saved.
  if (!preferences.begin(Namespace)) return;
  privacy = CryptoPrivacy(preferences.getBool(PrivacyKey, false));
  for (unsigned asset = 0; asset < 2; ++asset) {
    for (unsigned direction = 0; direction < 2; ++direction) {
      auto& threshold = thresholds[asset][direction];
      threshold = PriceThreshold::unpack(preferences.getUInt(ThresholdKeys[asset][direction], 0));
      alerts.configure(static_cast<CryptoAsset>(asset), static_cast<AlertDirection>(direction),
                       threshold);
    }
  }
}

CryptoPrivacy cryptoPrivacy() {
  return privacy;
}

bool setCryptoPrivacy(CryptoPrivacy next) {
  if (next.hidden() == privacy.hidden()) return true;
  // Apply immediately even if NVS fails. Hiding must work in the current session.
  privacy = next;
  Preferences preferences;
  return preferences.begin(Namespace) && preferences.putBool(PrivacyKey, next.hidden()) != 0;
}

PriceThreshold cryptoThreshold(CryptoAsset asset, AlertDirection direction) {
  return thresholds[static_cast<unsigned>(asset)][static_cast<unsigned>(direction)];
}

bool setCryptoThreshold(CryptoAsset asset, AlertDirection direction, PriceThreshold threshold) {
  if (threshold.cents > PriceThreshold::MaxCents || (threshold.enabled && !threshold.cents))
    return false;
  const unsigned index = static_cast<unsigned>(asset);
  const unsigned side = static_cast<unsigned>(direction);
  auto& saved = thresholds[index][side];
  if (saved.packed() == threshold.packed()) return true;
  Preferences preferences;
  if (!preferences.begin(Namespace) ||
      !preferences.putUInt(ThresholdKeys[index][side], threshold.packed())) return false;
  saved = threshold;
  portENTER_CRITICAL(&alertMux);
  alerts.configure(asset, direction, threshold);
  portEXIT_CRITICAL(&alertMux);
  return true;
}

void observeCryptoPrice(CryptoAsset asset, double price, uint32_t source) {
  portENTER_CRITICAL(&alertMux);
  alerts.observe(asset, price, source, true);
  portEXIT_CRITICAL(&alertMux);
}

bool takeCryptoAlert(PriceAlert& alert) {
  portENTER_CRITICAL(&alertMux);
  const bool pending = alerts.take(alert);
  portEXIT_CRITICAL(&alertMux);
  return pending;
}
