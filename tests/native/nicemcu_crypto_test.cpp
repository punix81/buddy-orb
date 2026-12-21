#include "crypto_dashboard.h"
#include "crypto_preferences.h"
#include "logic.h"
#include "state.h"

#include <Preferences.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

constexpr auto BTC = CryptoAsset::Bitcoin;
constexpr auto ETH = CryptoAsset::Ethereum;
constexpr auto Upper = AlertDirection::Upper;
constexpr auto Lower = AlertDirection::Lower;

void near(double actual, double expected) {
  assert(std::abs(actual - expected) < 1e-9);
}

void performanceTest() {
  HoldingQuote holdings[] = {{2, 110, 10, true, true}, {1, 220, 10, true, true}};
  auto p = evaluatePortfolio(holdings);
  assert(p.hasTotal && p.hasDeltaCHF && p.hasDeltaPercent);
  near(p.total, 440);
  near(p.deltaCHF, 40);
  near(p.deltaPercent, 10);

  // BTC and ETH move in opposite directions, weighted by their prior CHF values.
  holdings[0] = {1, 110, 10, true, true};
  holdings[1] = {2, 180, -10, true, true};
  p = evaluatePortfolio(holdings);
  assert(p.hasTotal && p.hasDeltaCHF && p.hasDeltaPercent);
  near(p.total, 470);
  near(p.deltaCHF, -30);
  near(p.deltaPercent, -6);

  holdings[0].hasChange = false;
  p = evaluatePortfolio(holdings);
  assert(p.hasTotal && !p.hasDeltaCHF && !p.hasDeltaPercent);
  holdings[0].hasChange = true;
  for (double invalid : {-100.0, -200.0, std::numeric_limits<double>::infinity()}) {
    holdings[0].change24h = invalid;
    p = evaluatePortfolio(holdings);
    assert(p.hasTotal && !p.hasDeltaCHF && !p.hasDeltaPercent);
  }

  holdings[0].available = false;
  p = evaluatePortfolio(holdings);
  assert(!p.hasTotal && !p.hasDeltaCHF && !p.hasDeltaPercent);
  holdings[0].quantity = 0;
  p = evaluatePortfolio(holdings);
  assert(p.hasTotal && p.hasDeltaCHF && p.hasDeltaPercent);
  near(p.total, 360);
  near(p.deltaCHF, -40);
  near(p.deltaPercent, -10);
  holdings[1] = {0, 0, 0, false, false};
  p = evaluatePortfolio(holdings);
  assert(p.hasTotal && p.hasDeltaCHF && !p.hasDeltaPercent);
  near(p.total, 0);
  near(p.deltaCHF, 0);

  holdings[0].quantity = -1;
  assert(!evaluatePortfolio(holdings).hasTotal);
  holdings[0] = {10, std::numeric_limits<double>::max(), 10, true, true};
  assert(!evaluatePortfolio(holdings).hasTotal);
}

void crossingsTest() {
  PriceAlerts alerts;
  PriceAlert event;
  alerts.configure(BTC, Upper, {10000, true});
  alerts.configure(BTC, Lower, {8000, true});
  alerts.configure(ETH, Upper, {20000, true});
  alerts.observe(BTC, 105, 100, true);  // Starts above the upper limit.
  alerts.observe(ETH, 195, 100, true);
  assert(!alerts.take(event));
  alerts.observe(BTC, 90, 101, true);   // Wrong direction for the upper limit.
  alerts.observe(BTC, 100, 101, true);  // Same source timestamp.
  alerts.observe(BTC, 110, 102, false); // Cached response.
  alerts.observe(BTC, -1, 103, true);   // Invalid quote.
  assert(!alerts.take(event));
  alerts.observe(BTC, 100, 104, true);  // Landing on the limit counts.
  alerts.observe(ETH, 210, 105, true);
  assert(alerts.take(event) && event.asset == BTC && event.direction == Upper);
  assert(event.cents == 10000 && event.price == 100 && event.source == 104);
  assert(alerts.take(event) && event.asset == ETH && event.direction == Upper);
  alerts.observe(BTC, 101, 106, true);
  alerts.observe(BTC, 110, 107, true);
  assert(!alerts.take(event));

  alerts.observe(BTC, 80, 108, true);
  assert(alerts.take(event) && event.direction == Lower);
  alerts.observe(BTC, 70, 109, true);
  assert(!alerts.take(event));
  alerts.observe(BTC, 85, 110, true);
  alerts.observe(BTC, 79, 111, true);
  assert(alerts.take(event) && event.direction == Lower);

  alerts.configure(BTC, Upper, {9000, true});
  alerts.observe(BTC, 95, 112, true);   // New upper rule initializes here.
  assert(!alerts.take(event));
  alerts.observe(BTC, 78, 113, true);
  assert(alerts.take(event) && event.direction == Lower);
  alerts.observe(BTC, 95, 114, true);
  assert(alerts.take(event) && event.direction == Upper && event.cents == 9000);
  alerts.observe(BTC, 85, 115, true);
  alerts.observe(BTC, 100, 116, true);
  alerts.configure(BTC, Upper, {9000, false});
  assert(!alerts.take(event));         // Pending event belonged to the old rule.
  alerts.observe(BTC, 85, 117, true);
  alerts.observe(BTC, 100, 118, true);
  assert(!alerts.take(event));
}

void preferencesTest() {
  loadCryptoPreferences();
  assert(!cryptoPrivacy().hidden() && cryptoPrivacy().reveals(true));
  assert(!cryptoPrivacy().reveals(false) && !cryptoThreshold(BTC, Upper).enabled);

  assert(setCryptoPrivacy(CryptoPrivacy(true)));
  assert(Preferences::nvs.at("crypto-dash/privacy") == 1);
  assert(setCryptoThreshold(BTC, Upper, {9876543, true}));
  assert(setCryptoThreshold(BTC, Lower, {3456789, false}));
  assert(setCryptoThreshold(ETH, Upper, {PriceThreshold::MaxCents, true}));
  assert(!setCryptoThreshold(ETH, Lower, {0, true}));
  assert(Preferences::nvs.at("crypto-dash/btc-upper") == (0x80000000u | 9876543));
  assert(Preferences::nvs.at("crypto-dash/btc-lower") == 3456789);
  assert(!cryptoThreshold(ETH, Lower).enabled);

  Preferences::writeFails = true;
  assert(!setCryptoThreshold(BTC, Upper, {6000000, true}));
  assert(cryptoThreshold(BTC, Upper).cents == 9876543);
  assert(!setCryptoPrivacy(CryptoPrivacy(false)) && cryptoPrivacy().reveals(true));
  assert(Preferences::nvs.at("crypto-dash/privacy") == 1);
  Preferences::writeFails = false;

  Preferences::nvs["crypto-dash/btc-upper"] = 0x80000000u | 8765432;
  Preferences::nvs["crypto-dash/eth-lower"] = UINT32_MAX;
  loadCryptoPreferences();
  assert(cryptoPrivacy().hidden() && !cryptoPrivacy().reveals(true));
  assert(cryptoThreshold(BTC, Upper).enabled && cryptoThreshold(BTC, Upper).cents == 8765432);
  assert(!cryptoThreshold(BTC, Lower).enabled && cryptoThreshold(BTC, Lower).cents == 3456789);
  assert(cryptoThreshold(ETH, Upper).cents == PriceThreshold::MaxCents);
  assert(cryptoThreshold(ETH, Lower).cents == 0);
  assert(setCryptoPrivacy(CryptoPrivacy(false)) && cryptoPrivacy().reveals(true));
  assert(Preferences::nvs.at("crypto-dash/privacy") == 0);
}

void existingConfigurationTest() {
  JsonDocument document;
  char error[80];
  assert(!deserializeJson(document, R"({"latitude":46,"longitude":7,"wifi_ssid":"example",
    "displayBitcoin":0,"displayEthereum":12,"quantites":{"bitcoin":0.25,"ethereum":0}})"));
  assert(appliquerConfiguration(document.as<JsonObjectConst>(), error, sizeof(error)));
  assurerCryptosDashboard();
  assert(nombreCryptos == 2 && cryptos[0].dureeMs > 0 && cryptos[1].dureeMs == 12000);
  const HoldingQuote holdings[] = {{config.quantiteBitcoin, 40000, 0, true, true},
                                   {config.quantiteEthereum, 0, 0, false, false}};
  const auto p = evaluatePortfolio(holdings);
  assert(p.hasTotal && p.hasDeltaCHF && p.hasDeltaPercent && p.total == 10000);
}

}  // namespace

int main() {
  performanceTest();
  crossingsTest();
  preferencesTest();
  existingConfigurationTest();
  puts("OK: NiceMCU portfolio, zero holdings, fresh crossings, reconfiguration, preferences and legacy config");
}
