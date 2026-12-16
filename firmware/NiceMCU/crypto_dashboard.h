#pragma once

#include <stdint.h>

enum class CryptoAsset : uint8_t { Bitcoin, Ethereum };
enum class AlertDirection : uint8_t { Upper, Lower };

struct HoldingQuote {
  double quantity;
  double price;
  double change24h;
  bool available;
  bool hasChange;
};

struct PortfolioPerformance {
  double total = 0;
  double deltaCHF = 0;
  double deltaPercent = 0;
  bool hasTotal = false;
  bool hasDeltaCHF = false;
  bool hasDeltaPercent = false;
};

PortfolioPerformance evaluatePortfolio(const HoldingQuote (&holdings)[2]);

class CryptoPrivacy {
 public:
  explicit CryptoPrivacy(bool hidden = false) : hidden_(hidden) {}
  bool hidden() const { return hidden_; }
  bool reveals(bool available) const { return !hidden_ && available; }

 private:
  bool hidden_;
};

struct PriceThreshold {
  // CHF cents, up to 9 999 999.99 CHF.
  static constexpr uint32_t MaxCents = 999999999;
  uint32_t cents = 0;
  bool enabled = false;

  uint32_t packed() const;
  static PriceThreshold unpack(uint32_t value);
};

struct PriceAlert {
  CryptoAsset asset = CryptoAsset::Bitcoin;
  AlertDirection direction = AlertDirection::Upper;
  double price = 0;
  uint32_t cents = 0;
  uint32_t source = 0;
};

class PriceAlerts {
 public:
  void configure(CryptoAsset asset, AlertDirection direction, PriceThreshold threshold);
  void observe(CryptoAsset asset, double price, uint32_t source, bool live);
  bool take(PriceAlert& alert);

 private:
  struct Rule {
    PriceThreshold threshold;
    bool ready = false;
    PriceAlert pending;
  };

  struct AssetState {
    uint32_t source = 0;
    double lastPrice = 0;
    Rule rules[2];
  };

  AssetState assets_[2];
};
