#include "crypto_dashboard.h"

#include <cmath>

PortfolioPerformance evaluatePortfolio(const HoldingQuote (&holdings)[2]) {
  PortfolioPerformance result;
  double total = 0;
  double previous = 0;
  bool hasPrevious = true;
  for (const auto& holding : holdings) {
    if (!std::isfinite(holding.quantity) || holding.quantity < 0) return result;
    if (holding.quantity == 0) continue;
    if (!holding.available || !std::isfinite(holding.price) || holding.price <= 0) return result;
    const double value = holding.quantity * holding.price;
    total += value;
    const double factor = 1 + holding.change24h / 100;
    if (!holding.hasChange || !std::isfinite(factor) || factor <= 0) {
      hasPrevious = false;
      continue;
    }
    const double priorPrice = holding.price / factor;
    if (!std::isfinite(priorPrice) || priorPrice <= 0) {
      hasPrevious = false;
      continue;
    }
    previous += holding.quantity * priorPrice;
  }

  if (!std::isfinite(total)) return result;
  result.total = total;
  result.hasTotal = true;
  if (!hasPrevious || !std::isfinite(previous)) return result;
  result.deltaCHF = total - previous;
  result.hasDeltaCHF = true;
  if (previous > 0) {
    result.deltaPercent = (result.deltaCHF / previous) * 100;
    result.hasDeltaPercent = std::isfinite(result.deltaPercent);
  }
  return result;
}

uint32_t PriceThreshold::packed() const {
  return cents | (enabled ? 0x80000000u : 0);
}

PriceThreshold PriceThreshold::unpack(uint32_t value) {
  const uint32_t cents = value & 0x7fffffffu;
  if (cents == 0 || cents > MaxCents) return {};
  return {cents, bool(value & 0x80000000u)};
}

void PriceAlerts::configure(CryptoAsset asset, AlertDirection direction, PriceThreshold threshold) {
  auto& rule = assets_[static_cast<unsigned>(asset)].rules[static_cast<unsigned>(direction)];
  if (rule.threshold.packed() == threshold.packed()) return;
  rule = {threshold, false, {}};
}

void PriceAlerts::observe(CryptoAsset asset, double price, uint32_t source, bool live) {
  auto& state = assets_[static_cast<unsigned>(asset)];
  if (!live || source <= state.source || !std::isfinite(price) || price <= 0) return;

  for (unsigned i = 0; i < 2; ++i) {
    auto& rule = state.rules[i];
    if (!rule.threshold.enabled) continue;
    const auto direction = static_cast<AlertDirection>(i);
    const double limit = rule.threshold.cents / 100.0;
    const bool crossed = direction == AlertDirection::Upper
      ? state.lastPrice < limit && price >= limit
      : state.lastPrice > limit && price <= limit;
    // Preserve the first unseen crossing of each rule in bounded storage.
    if (rule.ready && crossed && !rule.pending.source)
      rule.pending = {asset, direction, price, rule.threshold.cents, source};
    rule.ready = true;
  }
  state.source = source;
  state.lastPrice = price;
}

bool PriceAlerts::take(PriceAlert& alert) {
  PriceAlert* earliest = nullptr;
  for (auto& asset : assets_) {
    for (auto& rule : asset.rules) {
      auto& pending = rule.pending;
      if (pending.source && (!earliest || pending.source < earliest->source))
        earliest = &pending;
    }
  }
  if (!earliest) return false;
  alert = *earliest;
  earliest->source = 0;
  return true;
}
