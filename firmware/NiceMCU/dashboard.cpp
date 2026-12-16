#include "dashboard.h"

#include <Arduino.h>
#include <math.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "app.h"
#include "board_config.h"
#include "display.h"
#include "logic.h"
#include "state.h"
#include "touch.h"
#include "status.h"
#include "candles.h"
#include "crypto_preferences.h"
#include "crypto_controls.h"
#include "dashboard_draw.h"
#include "service.h"

namespace {

constexpr uint32_t REFRESH_MS = 300000; // 5 minutes

// Une seule geometrie pour le dessin ET les cibles tactiles, sans chevauchement.
constexpr Rect DIAG_BTN = {256, 0, 64, 36};
constexpr Rect RETOUR_BTN = {0, 0, 67, 36};
constexpr Rect PRIVACY_BTN = {199, 0, 54, 35};
constexpr Rect ALERTS_BTN = {170, 0, 83, 35};
constexpr Rect CARTE_BTC = {12, 97, 144, 112};
constexpr Rect CARTE_ETH = {164, 97, 144, 112};

struct DashboardSnapshot {
  uint32_t version = 0;
  StorageIssue stockage = StorageIssue::None;
  bool wifiConfiguree = false;
  bool btcDisponible = false;
  bool ethDisponible = false;
  bool btcVariationValide = false;
  bool ethVariationValide = false;
  double btcUsd = 0.0;
  double ethUsd = 0.0;
  double btcChf = 0.0;
  double ethChf = 0.0;
  double btcQuantite = -1.0;
  double ethQuantite = -1.0;
  double btcVariation = 0.0;
  double ethVariation = 0.0;
  uint32_t source[2]{};
  char etat[24] = "";
};

enum class Vue {
  Dashboard,
  DetailBitcoin,
  DetailEthereum
};

QueueHandle_t fileSnapshots = nullptr;
DashboardSnapshot snapshot;
bool snapshotValide = false;
uint32_t versionPubliee = 0;
Vue vue = Vue::Dashboard;
enum class Modal { None, Editor, Alert };
Modal modal = Modal::None;
PriceAlert currentAlert;
CryptoAlertHandler alertHandler = nullptr;
bool privacyWriteFailed = false;
bool dernierePression = false;
uint32_t derniereLectureMs = 0;
uint32_t derniereVersionAffichee = 0;
uint32_t dernierAgeAfficheMs = 0;
uint32_t debutConnexionMs = 0;

const Crypto* trouverCrypto(const char* id) {
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    if (strcmp(cryptos[i].id, id) == 0) {
      return &cryptos[i];
    }
  }
  return nullptr;
}

void publierSnapshot(StorageIssue stockage) {
  DashboardSnapshot s;
  s.version = ++versionPubliee;
  s.stockage = stockage;
  s.wifiConfiguree = config.wifiConfiguree;

  const Crypto* btc = trouverCrypto("bitcoin");
  const Crypto* eth = trouverCrypto("ethereum");
  s.btcDisponible = btc != nullptr && cryptoDisponible(*btc);
  s.ethDisponible = eth != nullptr && cryptoDisponible(*eth);

  s.btcUsd = btc != nullptr ? btc->usd : 0.0;
  s.ethUsd = eth != nullptr ? eth->usd : 0.0;
  s.btcChf = btc != nullptr ? btc->chf : 0.0;
  s.ethChf = eth != nullptr ? eth->chf : 0.0;
  s.btcVariationValide = btc != nullptr && btc->variationValide;
  s.ethVariationValide = eth != nullptr && eth->variationValide;
  s.btcVariation = btc != nullptr ? btc->variation24h : 0.0;
  s.ethVariation = eth != nullptr ? eth->variation24h : 0.0;
  s.btcQuantite = config.quantiteBitcoin;
  s.ethQuantite = config.quantiteEthereum;

  s.source[0] = btc ? btc->sourceTimestamp : 0;
  s.source[1] = eth ? eth->sourceTimestamp : 0;
  strlcpy(s.etat, cryptoEtat, sizeof(s.etat));

  if (fileSnapshots != nullptr) {
    xQueueOverwrite(fileSnapshots, &s);
  }
}

QueueHandle_t queues[2]{};

NetworkService service;
void tacheReseau(void*) {
  demarrerWiFi();
  const Crypto* assets[] = {trouverCrypto("bitcoin"), trouverCrypto("ethereum")};
  static History saved[2];
  bool spotReceived = false;
  uint32_t pausedAt = 0, pause = 0;
  uint32_t lastChart = 0, interval = 0;
  int asset = 0;
  StorageIssue stockage = storageInitialIssue(storageStatus());
  uint32_t dernierControleMs = millis();
  publierSnapshot(stockage);
  for (;;) {
    // Les E/S SD restent hors de la boucle tactile. Une requete HTTPS en cours
    // peut retarder ce controle ; aucune ecriture ni remontage automatique.
    if (millis() - dernierControleMs >= 5000) {
      dernierControleMs = millis();
      const StorageIssue nouveau = storageProbe();
      if (nouveau != stockage) {
        stockage = nouveau;
        publierSnapshot(stockage);
      }
    }
    if (!config.wifiConfiguree) {
      strlcpy(cryptoEtat, "WIFI NON CONFIGURE", sizeof(cryptoEtat));
      publierSnapshot(stockage);
      vTaskDelay(pdMS_TO_TICKS(5000));
      continue;
    }

    if (millis() - pausedAt < pause) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    pause = 0;
    const uint32_t tentativeAvant = cryptoDerniereTentativeMs;
    const uint32_t sources[] = {assets[0] ? assets[0]->sourceTimestamp : 0,
                                assets[1] ? assets[1]->sourceTimestamp : 0};
    const bool ok = recupererCryptos();
    const bool tentative = cryptoDerniereTentativeMs != tentativeAvant;
    if (ok) {
      // Le tableau de bord rafraichit toutes les cinq minutes apres un succes.
      cryptoDelaiTentativeMs = REFRESH_MS;
      spotReceived = true;
      // An omitted asset in a partial response keeps its old source timestamp.
      for (unsigned i = 0; i < 2; ++i) {
        const Crypto* asset = assets[i];
        if (asset && asset->sourceTimestamp > sources[i] && cryptoDisponible(*asset))
          observeCryptoPrice(static_cast<CryptoAsset>(i), asset->chf, asset->sourceTimestamp);
      }
    }
    if (ok || tentative) {
      publierSnapshot(stockage);
    }
    // Stagger the two histories. Spot quotes and their backoff take priority.
    if (!tentative && spotReceived && !cryptoErreurReseau &&
        millis()-lastChart >= interval && WiFi.status() == WL_CONNECTED &&
        heureSynchronisee() && millis()-cryptoDerniereTentativeMs < REFRESH_MS-30000) {
      History& h = saved[asset];
      int code = fetchHistory(asset == 0, h, pause);
      pausedAt = millis();
      h.record(code);
      h.expire(time(nullptr));
      xQueueOverwrite(queues[asset], &h);
      asset ^= 1;
      lastChart = pausedAt;
      interval = asset ? 5000UL : 1795000UL;
      Serial.printf("Reseau: pile libre min %u, heap min %u, bloc max %u octets.\n",
                    unsigned(uxTaskGetStackHighWaterMark(nullptr)),
                    unsigned(ESP.getMinFreeHeap()), unsigned(ESP.getMaxAllocHeap()));
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

WifiState wifiEtat(const DashboardSnapshot& s) {
  if (!s.wifiConfiguree) return WifiState::NotConfigured;
  if (WiFi.status() == WL_CONNECTED) return WifiState::Connected;
  if (millis() - debutConnexionMs < 15000) return WifiState::Connecting;
  return WifiState::Disconnected;
}

StatusMessage statutInterface(const DashboardSnapshot& s) {
  if (service.failed && s.stockage == StorageIssue::None)
    return {"Echec tache reseau", "Memoire insuffisante - reessai 30 s", true, false};
  return dashboardStatus(s.stockage, wifiEtat(s), s.etat);
}

constexpr Rect PLOT = {12, 119, 296, 76};
History charts[2]{};
uint32_t animationMs = 0;
bool showChase = false;
uint8_t phase = 0, revealed = 0;

Rect plotRect(int i) {
  if (vue != Vue::Dashboard) return PLOT;
  const Rect& r = i ? CARTE_ETH : CARTE_BTC;
  return {int16_t(r.x + 9), int16_t(r.y + 72), 126, 33};
}

void button(const Rect& r, const char* label) {
  tft.fillRect(r.x, r.y, r.w, r.h, FOND);
  tft.drawRect(r.x + 3, 5, r.w - 6, 26, FILET);
  texteAjuste(label, r.x + 10, 9, r.w - 20, 18, CYAN, FOND);
}

void header() {
  if (vue == Vue::Dashboard) {
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 4; ++k)
        tft.drawLine(12+j*7+k, 24, 18+j*7+k, 11, j == 2 ? PINK : CYAN);
    texteAjuste("Portefeuille", 42, 6, 150, 23, BLANC, FOND, TextSize::Small);
    drawPrivacyButton(PRIVACY_BTN, cryptoPrivacy());
  } else {
    button(RETOUR_BTN, "< Retour");
    const bool btc = vue == Vue::DetailBitcoin;
    texteAjuste(btc ? "Bitcoin" : "Ethereum", 76, 6, 90, 23,
                btc ? AMBRE : BLEU_ETH, FOND, TextSize::Small);
    button(ALERTS_BTN, "Alertes");
  }
  button(DIAG_BTN, "DIAG >");
  tft.drawFastHLine(12, 35, 296, FILET);
}

int visibleCount(int i) {
  return vue == Vue::Dashboard && charts[i].count > 24 ? 24 : charts[i].count;
}

void drawBars(int i, int first, int limit) {
  const Rect r = plotRect(i);
  const History& h = charts[i];
  const int n = visibleCount(i);
  if (!n || first >= n) return;
  const Candle* bars = h.bars + h.count - n;
  float lo = bars[0].low, hi = bars[0].high;
  for (int j = 1; j < n; ++j) {
    lo = fminf(lo, bars[j].low);
    hi = fmaxf(hi, bars[j].high);
  }
  auto y = [&](float v) {
    return r.y + (hi == lo ? r.h / 2 : int(roundf((hi-v)/(hi-lo)*(r.h-1))));
  };
  const int step = vue == Vue::Dashboard ? 5 : 6;
  for (int j = first; j < n && j < limit; ++j) {
    const Candle& c = bars[j];
    int x = r.x + r.w - (n-j)*step + 1;
    uint16_t ink = c.close > c.open ? VERT : c.close < c.open ? ROUGE : BLANC;
    tft.drawFastVLine(x, y(c.high), y(c.low)-y(c.high)+1, ink);
    tft.fillRect(x-1, y(fmaxf(c.open,c.close)), step-2, abs(y(c.open)-y(c.close))+1, ink);
  }
}

void chartFrame(int i) {
  const Rect r = plotRect(i);
  tft.fillRect(r.x, r.y, r.w, r.h, CARTE);
  for (int x = 0; x < r.w; x += vue == Vue::Dashboard ? 30 : 36)
    tft.drawFastVLine(r.x+r.w-1-x, r.y, r.h, FILET);
  for (int y = 0; y < r.h; y += (r.h+2)/3)
    tft.drawFastHLine(r.x, r.y+y, r.w, FILET);
  if (!charts[i].count) {
    const char* label = "Historique indisponible";
    if (r.w < 138) {
      texteAjuste("Historique",r.x,r.y+r.h/2-9,r.w,8,GRIS,CARTE);
      texteAjuste("indisponible",r.x,r.y+r.h/2+1,r.w,8,GRIS,CARTE);
    } else texteAjuste(label,r.x,r.y+r.h/2-6,r.w,12,GRIS,CARTE);
  } else {
    drawBars(i, 0, revealed);
  }
}

void animate() {
  if (millis()-animationMs < 55) return;
  animationMs = millis();
  // A light travelling along the header never overwrites a price or candle.
  int x = 12 + phase * 4;
  tft.drawFastHLine(x, 35, 16, FILET);
  phase = (phase+1) % 71;
  x = 12 + phase * 4;
  tft.drawFastHLine(x, 35, 12, CYAN);
  tft.drawFastHLine(x+12, 35, 4, PINK);
  if (showChase) {
    // Decorative chase, separate from the price scale.
    for (int j=0; j<12; ++j) {
      int d = (j+12-(phase/2)%12)%12;
      uint16_t ink = d == 0 ? PINK : d >= 9 ? CYAN : FILET;
      for (int k=0; k<5; ++k)
        tft.drawLine(198+j*9+k,233,203+j*9+k,226,ink);
    }
  }
  if (revealed >= 48) return;
  for (int i = 0; i < 2; ++i)
    if (vue == Vue::Dashboard || (vue == Vue::DetailEthereum) == bool(i))
      drawBars(i, revealed, revealed+4);
  revealed += 4;
}

void price(double value, bool ok, int x, int y, int w, bool large) {
  char buf[40] = "--";
  if (ok) formaterMontant(value, buf, sizeof(buf));
  texteAjuste(buf, x, y, w, large ? 34 : 23, BLANC, large ? FOND : CARTE,
              large ? TextSize::Large : TextSize::Medium);
}

void change(int i, int x, int y, int w, uint16_t bg) {
  const auto& s = snapshot;
  bool ok = i ? s.ethDisponible && s.ethVariationValide : s.btcDisponible && s.btcVariationValide;
  double v = i ? s.ethVariation : s.btcVariation;
  char buf[40] = "24 h  --";
  if (ok) snprintf(buf, sizeof(buf), "%+.2f%%  24 h", v);
  texteAjuste(buf, x, y, w, 14, !ok ? GRIS : v >= 0 ? VERT : ROUGE, bg);
}

void card(int i, bool frame) {
  const Rect& r = i ? CARTE_ETH : CARTE_BTC;
  uint16_t accent = i ? BLEU_ETH : AMBRE;
  int x = r.x+9;
  if (frame) {
    tft.fillRect(r.x,r.y,r.w,r.h,CARTE);
    tft.drawRect(r.x,r.y,r.w,r.h,FILET);
    tft.fillRect(r.x,r.y,44,2,accent);
    tft.fillRect(r.x,r.y,2,14,accent);
    tft.drawFastHLine(r.x+r.w-18,r.y+r.h-1,18,accent);
    tft.drawFastVLine(r.x+r.w-1,r.y+r.h-10,10,accent);
    for (int j=0; j<3; ++j)
      tft.drawLine(r.x+48+4*j,r.y+3,r.x+51+4*j,r.y,accent);
    texteAjuste(i ? "ETH" : "BTC", x,r.y+6,54,18,accent,CARTE,TextSize::Small);
    texteAjuste("CHF  >>",x+65,r.y+8,61,13,accent,CARTE,TextSize::Default, TextAlign::Right);
    chartFrame(i);
  }
  price(i ? snapshot.ethChf : snapshot.btcChf, i ? snapshot.ethDisponible : snapshot.btcDisponible,
        x,r.y+26,126,false);
  change(i,x,r.y+51,126,CARTE);
}

void details(int i, bool frame) {
  const auto& s = snapshot;
  bool ok = i ? s.ethDisponible : s.btcDisponible;
  price(i ? s.ethChf : s.btcChf, ok, 12,40,244,true);
  texteAjuste("CHF",260,48,48,20,CYAN,FOND,TextSize::Small, TextAlign::Right);
  char amount[40] = "--", buf[64];
  if (ok) formaterMontant(i ? s.ethUsd : s.btcUsd, amount, sizeof(amount));
  snprintf(buf,sizeof(buf),"%s USD",amount);
  texteAjuste(buf,12,76,186,20,BLANC,FOND,TextSize::Small);
  change(i,204,79,104,FOND);
  double qty = i ? s.ethQuantite : s.btcQuantite;
  if (cryptoPrivacy().reveals(qty >= 0)) snprintf(buf,sizeof(buf),"QTE %.8g %s",qty,i ? "ETH" : "BTC");
  else strlcpy(buf,"QTE --",sizeof(buf));
  texteAjuste(buf,12,100,155,14,GRIS,FOND);
  texteAjuste("CHF  //  30 MIN",170,100,138,14,CYAN,FOND,TextSize::Default, TextAlign::Right);
  if (frame) chartFrame(i);
}

void dessinerPied(const DashboardSnapshot& s) {
  const StatusMessage status = statutInterface(s);
  char buf[64];
  if (vue != Vue::Dashboard) {
    int i = vue == Vue::DetailEthereum;
    const auto& h = charts[i];
    if (h.count) {
      float hi = h.bars[0].high, lo = h.bars[0].low;
      for (int j=1; j<h.count; ++j) {
        hi = fmaxf(hi,h.bars[j].high);
        lo = fminf(lo,h.bars[j].low);
      }
      snprintf(buf,sizeof(buf),"B %.2f   H %.2f",lo,hi);
      texteAjuste(buf,12,197,195,12,GRIS,FOND);
      time_t now = time(nullptr);
      snprintf(buf,sizeof(buf),"Fin -%ld min",long(now > h.end ? (now-h.end)/60 : 0));
      texteAjuste(buf,207,197,101,12,CYAN,FOND,TextSize::Default, TextAlign::Right);
    } else texteAjuste("",12,197,296,12,GRIS,FOND);
  }
  uint32_t now = time(nullptr);
  uint32_t oldest = 0;
  if (s.btcDisponible) oldest = s.source[0];
  if (s.ethDisponible && (!oldest || s.source[1] < oldest)) oldest = s.source[1];
  bool offline = wifiEtat(s) != WifiState::Connected;
  bool cache = oldest && (offline || strcmp(s.etat,"OK"));
  uint32_t age = now > oldest ? now-oldest : 0;
  if (oldest)
    snprintf(buf,sizeof(buf),"Cours %lu%s%s",(unsigned long)(age<60 ? age : age/60),
             age<60 ? "s" : "m",cache ? " CACHE" : "");
  else strlcpy(buf,status.action[0] ? status.action : "Cours --",sizeof(buf));
  for (int i=0; i<2; ++i) {
    if (vue != Vue::Dashboard && (vue == Vue::DetailEthereum) != bool(i)) continue;
    const auto& h = charts[i];
    if (h.count && (offline || h.failed || h.age(now)>3600)) {
      size_t n = strlen(buf);
      snprintf(buf+n,sizeof(buf)-n," %s CACHE %lum",i ? "ETH" : "BTC",
               (unsigned long)(h.age(now)/60));
    }
  }
  texteAjuste(buf,
              12,211,296,10,GRIS,FOND);
  const bool privacyError = vue == Vue::Dashboard && privacyWriteFailed;
  const char* title = privacyError ? "Confidentialite : echec NVS" : status.title;
  if (!title[0] && vue == Vue::Dashboard &&
      cryptoPrivacy().reveals(s.btcQuantite < 0 || s.ethQuantite < 0))
    title = "Portefeuille a configurer";
  if (title[0] || !showChase)
    texteAjuste(title,12,222,296,18,(privacyError || status.alert) ? PINK : CYAN,FOND,TextSize::Small);
  showChase = !title[0];
  if (showChase) {
    texteAjuste("BUDDY",12,224,34,12,PINK,FOND);
    texteAjuste("// ORB",46,224,50,12,CYAN,FOND);
    tft.drawFastHLine(100,230,90,FILET);
  }
}

void performanceValue(double value, bool available, const char* unit, const Rect& area) {
  char buf[32];
  if (available) {
    const char* format = fabs(value) >= 1e8 ? "%+.4g%s" : "%+.2f%s";
    snprintf(buf, sizeof(buf), format, value == 0 ? 0.0 : value, unit);
  } else {
    snprintf(buf, sizeof(buf), "--%s", unit);
  }
  texteAjuste(buf, area.x, area.y, area.w, area.h,
              !available || value == 0 ? GRIS : value > 0 ? VERT : ROUGE, FOND, TextSize::Small);
}

void drawPortfolio() {
  const auto& s = snapshot;
  const HoldingQuote holdings[] = {
    {s.btcQuantite, s.btcChf, s.btcVariation, s.btcDisponible, s.btcVariationValide},
    {s.ethQuantite, s.ethChf, s.ethVariation, s.ethDisponible, s.ethVariationValide}
  };
  const auto performance = evaluatePortfolio(holdings);
  const auto privacy = cryptoPrivacy();
  const bool storageOk = !statutInterface(s).storageFault;
  char total[40] = "--";
  if (privacy.reveals(storageOk && performance.hasTotal)) {
    if (performance.total == 0) strlcpy(total, "0.00", sizeof(total));
    else formaterMontant(performance.total, total, sizeof(total));
  }
  texteAjuste(total, 12, 38, 244, 34, BLANC, FOND, TextSize::Large);
  texteAjuste("CHF", 256, 38, 52, 34, CYAN, FOND, TextSize::Small, TextAlign::Right);
  texteAjuste("24 h", 12, 73, 37, 21, CYAN, FOND);
  performanceValue(performance.deltaCHF, privacy.reveals(storageOk && performance.hasDeltaCHF),
                   " CHF", {51, 73, 141, 21});
  performanceValue(performance.deltaPercent, privacy.reveals(storageOk && performance.hasDeltaPercent),
                   "%", {195, 73, 113, 21});
}

void dessinerVue(bool cadre = true) {
  if (cadre) {
    tft.fillScreen(FOND);
    header();
    revealed = 0;
  }
  const auto& s = snapshot;
  if (vue == Vue::Dashboard) {
    drawPortfolio();
    card(0,cadre);
    card(1,cadre);
  } else details(vue == Vue::DetailEthereum,cadre);
  dessinerPied(s);
  derniereVersionAffichee = snapshot.version;
  dernierAgeAfficheMs = millis();
}

void readCharts() {
  for (int i=0; i<2; ++i) {
    History next;
    bool received = queues[i] && xQueueReceive(queues[i],&next,0);
    bool redraw = received && (!next.failed || next.end != charts[i].end);
    if (received) {
      redraw |= next.count != charts[i].count;
      charts[i] = next;
    }
    if (!charts[i].expire(time(nullptr)) && !redraw) continue;
    if (vue != Vue::Dashboard && (vue == Vue::DetailEthereum) != bool(i)) continue;
    revealed = 0;
    chartFrame(i);
    dessinerPied(snapshot);
  }
}

void lireSnapshot() {
  if (fileSnapshots == nullptr) {
    return;
  }
  DashboardSnapshot nouveau;
  if (xQueuePeek(fileSnapshots, &nouveau, 0) == pdTRUE) {
    if (snapshotValide && nouveau.version == snapshot.version) return;
    snapshot = nouveau;
    snapshotValide = true;
  }
}

bool expirePrices() {
  const int64_t now = time(nullptr);
  bool expired = false;
  for (int i=0; i<2; ++i) {
    bool& available = i ? snapshot.ethDisponible : snapshot.btcDisponible;
    const int64_t age = now - snapshot.source[i];
    if (available && (age > CRYPTO_MAX_AGE_MS / 1000 || age < -60)) {
      available = false;
      expired = true;
    }
  }
  return expired;
}

void afficherResumeSerie() {
  Serial.println();
  Serial.println("--- Tableau de bord crypto NiceMCU ---");
  Serial.println("Le reseau s'execute dans une tache separee : le tactile ne bloque pas.");
  Serial.println("Aucun SSID ni mot de passe WiFi n'est affiche.");
}

}  // namespace

void dashboardStartNetwork() {
  service.start(millis(), fileSnapshots, queues,
    [](bool chart) { return xQueueCreate(1, chart ? sizeof(History) : sizeof(DashboardSnapshot)); },
    [] {
      debutConnexionMs = millis();
      // Share CPU 0 with IDLE0 even while the HTTPS client polls for data.
      return xTaskCreatePinnedToCore(tacheReseau, "crypto", 16384, nullptr, tskIDLE_PRIORITY,
                                     nullptr, 0) == pdPASS;
    },
    [](QueueHandle_t q) { vQueueDelete(q); });
}

void dashboardBegin() {
  vue = Vue::Dashboard;
  modal = Modal::None;
  dernierePression = touchRead().pressed;
  derniereLectureMs = 0;
  derniereVersionAffichee = 0;
  dernierAgeAfficheMs = 0;

  lireSnapshot();
  if (!snapshotValide) {
    snapshot = DashboardSnapshot{};
    snapshot.stockage = storageInitialIssue(storageStatus());
    strlcpy(snapshot.etat, "ATTENTE RESEAU", sizeof(snapshot.etat));
    snapshot.wifiConfiguree = config.wifiConfiguree;
    snapshot.btcQuantite = config.quantiteBitcoin;
    snapshot.ethQuantite = config.quantiteEthereum;
  }
  expirePrices();
  for (auto& h : charts) h.expire(time(nullptr));
  dessinerVue();
  afficherResumeSerie();
}

void dashboardSetAlertHandler(CryptoAlertHandler handler) {
  alertHandler = handler;
}

bool dashboardUpdate() {
  if (millis() - derniereLectureMs < board::kTouchPollMs) {
    return false;
  }
  derniereLectureMs = millis();

  if (service.failed) dashboardStartNetwork();
  const TouchPoint point = touchRead();
  const bool frontAppui = point.readOk && point.pressed && !dernierePression;
  if (point.readOk) dernierePression = point.pressed;

  lireSnapshot();
  const bool expired = expirePrices();
  if (modal != Modal::None) {
    if (!frontAppui) return false;
    const bool close = modal == Modal::Editor
      ? touchThresholdEditor(point.x, point.y) : touchPriceAlert(point.x, point.y);
    if (close) {
      modal = Modal::None;
      for (auto& h : charts) h.expire(time(nullptr));
      dessinerVue();
    }
    return false;
  }

  readCharts();
  animate();
  if (frontAppui) {
    if (DIAG_BTN.contient(point.x, point.y)) {
      Serial.println("TOUCH DIAG : ouverture du diagnostic.");
      return true;
    }

    if (vue == Vue::Dashboard) {
      if (PRIVACY_BTN.contient(point.x, point.y)) {
        const CryptoPrivacy privacy(!cryptoPrivacy().hidden());
        privacyWriteFailed = !setCryptoPrivacy(privacy);
        drawPrivacyButton(PRIVACY_BTN, privacy);
        drawPortfolio();
        dessinerPied(snapshot);
      } else if (CARTE_BTC.contient(point.x, point.y)) {
        vue = Vue::DetailBitcoin;
        dessinerVue();
        Serial.println("TOUCH CARTE BTC.");
      } else if (CARTE_ETH.contient(point.x, point.y)) {
        vue = Vue::DetailEthereum;
        dessinerVue();
        Serial.println("TOUCH CARTE ETH.");
      }
    } else if (RETOUR_BTN.contient(point.x, point.y)) {
      vue = Vue::Dashboard;
      dessinerVue();
      Serial.println("TOUCH RETOUR.");
    } else if (ALERTS_BTN.contient(point.x, point.y)) {
      modal = Modal::Editor;
      openThresholdEditor(vue == Vue::DetailBitcoin ? CryptoAsset::Bitcoin : CryptoAsset::Ethereum);
      return false;
    }
  }

  if (takeCryptoAlert(currentAlert)) {
    modal = Modal::Alert;
    drawPriceAlert(currentAlert);
    if (alertHandler) alertHandler(currentAlert);
    return false;
  }
  if (expired || (snapshotValide && snapshot.version != derniereVersionAffichee)) {
    derniereVersionAffichee = snapshot.version;
    dessinerVue(false);
    dernierAgeAfficheMs = millis();
  } else if (millis() - dernierAgeAfficheMs >= 1000) {
    dernierAgeAfficheMs = millis();
    dessinerPied(snapshot);
  }

  return false;
}
