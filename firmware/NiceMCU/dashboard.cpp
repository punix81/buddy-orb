#include "dashboard.h"

#include <Arduino.h>
#include <math.h>
#include <WiFi.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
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

namespace {

// Palette RGB565 : seuls les rendements utilisent le vert et le rouge.
constexpr uint16_t FOND = 0x1083;
constexpr uint16_t CARTE = 0x18E4;
constexpr uint16_t FILET = 0x31A7;
constexpr uint16_t VERT = 0x6E6F;
constexpr uint16_t ROUGE = 0xFB6D;
constexpr uint16_t AMBRE = 0xFDC9;
constexpr uint16_t BLEU_ETH = 0xA53F;
constexpr uint16_t GRIS = 0xADB6;
constexpr uint16_t BLANC = 0xF79D;

constexpr uint32_t REFRESH_MS = 300000; // 5 minutes

struct Rect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;

  bool contient(int16_t px, int16_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// Une seule geometrie pour le dessin ET les cibles tactiles, sans chevauchement.
constexpr Rect DIAG_BTN = {260, 0, 60, 36};
constexpr Rect RETOUR_BTN = {0, 0, 88, 36};
constexpr Rect CARTE_BTC = {12, 120, 144, 88};
constexpr Rect CARTE_ETH = {164, 120, 144, 88};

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
  double btcValeur = 0.0;
  double ethValeur = 0.0;
  double btcVariation = 0.0;
  double ethVariation = 0.0;
  double total = 0.0;
  bool totalComplet = false;
  uint32_t derniereMajMs = 0;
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
uint32_t derniereMajMs = 0;
Vue vue = Vue::Dashboard;
bool dernierePression = false;
uint32_t derniereLectureMs = 0;
uint32_t derniereVersionAffichee = 0;
uint32_t dernierAgeAfficheMs = 0;
uint32_t debutConnexionMs = 0;

Crypto* trouverCrypto(const char* id) {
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

  Crypto* btc = trouverCrypto("bitcoin");
  Crypto* eth = trouverCrypto("ethereum");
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

  s.btcValeur = s.btcDisponible && s.btcQuantite >= 0.0
    ? s.btcChf * s.btcQuantite : 0.0;
  s.ethValeur = s.ethDisponible && s.ethQuantite >= 0.0
    ? s.ethChf * s.ethQuantite : 0.0;
  s.totalComplet = s.btcDisponible && s.ethDisponible &&
    s.btcQuantite >= 0.0 && s.ethQuantite >= 0.0;
  s.total = s.totalComplet ? s.btcValeur + s.ethValeur : 0.0;
  s.derniereMajMs = derniereMajMs;
  strlcpy(s.etat, cryptoEtat, sizeof(s.etat));

  if (fileSnapshots != nullptr) {
    xQueueOverwrite(fileSnapshots, &s);
  }
}

void tacheReseau(void*) {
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

    const uint32_t tentativeAvant = cryptoDerniereTentativeMs;
    const bool ok = recupererCryptos();
    const bool tentative = cryptoDerniereTentativeMs != tentativeAvant;
    if (ok) {
      // Le tableau de bord rafraichit toutes les cinq minutes apres un succes.
      cryptoDelaiTentativeMs = REFRESH_MS;
      derniereMajMs = millis();
    }
    if (ok || tentative) {
      publierSnapshot(stockage);
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// Bande monochrome reutilisee : 1 406 octets statiques, aucun framebuffer
// RGB565 de 153 600 octets ni allocation a chaque rafraichissement.
// Le fond et les glyphes partent dans une seule transaction drawBitmap.
class BandeTexte : public Adafruit_GFX {
 public:
  BandeTexte() : Adafruit_GFX(296, 38) { setTextWrap(false); }
  uint8_t pixels[37 * 38] = {};

  void preparer(int16_t largeur, int16_t hauteur) {
    _width = largeur;
    _height = hauteur;
    memset(pixels, 0, sizeof(pixels));
    setFont(nullptr);
    setTextSize(1);
    setTextColor(1);
  }

  void drawPixel(int16_t x, int16_t y, uint16_t couleur) override {
    if (x < 0 || y < 0 || x >= _width || y >= _height) return;
    const size_t index = y * ((_width + 7) / 8) + x / 8;
    const uint8_t bit = 0x80 >> (x & 7);
    if (couleur) pixels[index] |= bit;
    else pixels[index] &= ~bit;
  }
};

BandeTexte bande;

// Coordonnees = coin haut gauche de la zone, y compris pour les GFXfont.
// Mesurer largeur ET hauteur evite de couper les grands chiffres ou jambages.
void texteAjuste(const char* texte, int16_t x, int16_t y, int16_t largeur,
                 int16_t hauteur, uint16_t couleur, uint16_t fond,
                 const GFXfont* police = nullptr, bool droite = false) {
  bande.preparer(largeur, hauteur);
  const GFXfont* polices[] = {&FreeSansBold18pt7b, &FreeSansBold12pt7b,
                             &FreeSansBold9pt7b, nullptr};
  int16_t x1 = 0, y1 = 0;
  uint16_t l = 0, h = 0;
  // Ne jamais agrandir une petite police demandee.
  bool essayer = false;
  for (const GFXfont* candidate : polices) {
    if (candidate == police) essayer = true;
    if (!essayer) continue;
    bande.setFont(candidate);
    bande.getTextBounds(texte, 0, 0, &x1, &y1, &l, &h);
    if (l <= largeur && h <= hauteur) break;
  }
  char court[64];
  if (l > largeur) {
    // Dernier recours pour une valeur hors norme : aucune fuite sur la carte voisine.
    strlcpy(court, texte, sizeof(court));
    const size_t maximum = largeur / 6;
    if (maximum >= 3 && strlen(court) > maximum) {
      court[maximum - 3] = '.';
      court[maximum - 2] = '.';
      court[maximum - 1] = '.';
      court[maximum] = '\0';
    }
    texte = court;
    bande.getTextBounds(texte, 0, 0, &x1, &y1, &l, &h);
  }
  bande.setCursor((droite ? largeur - l : 0) - x1, (hauteur - h) / 2 - y1);
  bande.print(texte);
  tft.drawBitmap(x, y, bande.pixels, largeur, hauteur, couleur, fond);
}

void dessinerBouton(const Rect& r, const char* texte) {
  tft.fillRect(r.x, r.y, r.w, r.h, FOND);
  texteAjuste(texte, r.x + 8, r.y + 8, r.w - 16, r.h - 16, GRIS, FOND);
}

void dessinerEntete(bool detail, bool bitcoin) {
  tft.drawFastHLine(12, 36, 296, FILET);
  if (detail) {
    dessinerBouton(RETOUR_BTN, "< Retour");
    texteAjuste(bitcoin ? "Bitcoin / BTC" : "Ethereum / ETH", 96, 8, 156, 20,
                bitcoin ? AMBRE : BLEU_ETH, FOND, &FreeSansBold9pt7b);
  } else {
    texteAjuste("Portefeuille", 12, 8, 232, 20, BLANC, FOND, &FreeSansBold9pt7b);
  }
  dessinerBouton(DIAG_BTN, "Diag >");
}

WifiState wifiEtat(const DashboardSnapshot& s) {
  if (!s.wifiConfiguree) return WifiState::NotConfigured;
  if (WiFi.status() == WL_CONNECTED) return WifiState::Connected;
  if (millis() - debutConnexionMs < 15000) return WifiState::Connecting;
  return WifiState::Disconnected;
}

StatusMessage statutInterface(const DashboardSnapshot& s) {
  return dashboardStatus(s.stockage, wifiEtat(s), s.etat);
}

void dessinerSousTotal(const DashboardSnapshot& s, const StatusMessage& statut) {
  const bool configure = s.btcQuantite >= 0.0 && s.ethQuantite >= 0.0;
  const char* texte = statut.action[0] ? statut.action :
    s.totalComplet ? "BTC + ETH" : configure ? "Cours indisponibles" :
    "Quantites BTC / ETH dans /config.json";
  texteAjuste(texte, 12, 101, 296, 10, statut.alert ? BLANC : GRIS, FOND);
}

void dessinerPied(const DashboardSnapshot& s) {
  const StatusMessage statut = statutInterface(s);
  char texte[64];
  const bool cache = (s.btcDisponible || s.ethDisponible) &&
    (statut.alert || wifiEtat(s) != WifiState::Connected || strcmp(s.etat, "OK") != 0);
  if (s.derniereMajMs != 0) {
    const uint32_t age = (millis() - s.derniereMajMs) / 1000;
    if (age < 60) snprintf(texte, sizeof(texte), "Cours : %lu s%s",
      (unsigned long)age, cache ? " / En cache" : "");
    else snprintf(texte, sizeof(texte), "Cours : %lu min%s",
      (unsigned long)(age / 60), cache ? " / En cache" : "");
  } else {
    snprintf(texte, sizeof(texte), "Cours : --%s", cache ? " / En cache" : "");
  }
  texteAjuste(statut.alert && !cache ? statut.action : texte,
              12, 211, 296, 10, GRIS, FOND);
  texteAjuste(statut.title, 12, 222, 296, 18, statut.alert ? BLANC : GRIS,
              FOND, &FreeSansBold9pt7b);
  if (vue == Vue::Dashboard) dessinerSousTotal(s, statut);
}

void dessinerTotal(const DashboardSnapshot& s) {
  const StatusMessage statut = statutInterface(s);
  texteAjuste(statut.storageFault ? "! SD / CONFIGURATION" : "TOTAL / CHF",
              12, 44, 296, 12, statut.storageFault ? BLANC : GRIS, FOND);
  char montant[48];
  const bool configure = s.btcQuantite >= 0.0 && s.ethQuantite >= 0.0;
  if (statut.storageFault) {
    strlcpy(montant, statut.title, sizeof(montant));
  } else if (s.totalComplet) {
    formaterMontant(s.total, montant, sizeof(montant));
  } else {
    strlcpy(montant, configure ? "Total incomplet" : "Portefeuille a configurer",
            sizeof(montant));
  }
  texteAjuste(montant, 12, 62, 296, 34, BLANC, FOND,
              s.totalComplet && !statut.storageFault
                ? &FreeSansBold18pt7b : &FreeSansBold12pt7b);
  dessinerSousTotal(s, statut);
}

void formaterVariation(bool valide, double variation, char* texte, size_t taille) {
  if (valide && isfinite(variation)) {
    // Le signe ASCII - est supporte par les polices embarquees (pas U+2212).
    snprintf(texte, taille, "%+.2f %% / 24 h", variation);
  } else {
    strlcpy(texte, "24 h : --", taille);
  }
}

uint16_t couleurVariation(bool valide, double variation) {
  return !valide || !isfinite(variation) ? GRIS : variation >= 0.0 ? VERT : ROUGE;
}

void dessinerCarte(const Rect& r, const char* symbole, uint16_t accent,
                   bool disponible, double prix, bool variationValide,
                   double variation, bool cadre) {
  if (cadre) {
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, CARTE);
    tft.drawRoundRect(r.x, r.y, r.w, r.h, 6, FILET);
    texteAjuste(symbole, r.x + 10, r.y + 8, 66, 17, accent, CARTE,
                &FreeSansBold9pt7b);
    texteAjuste("CHF", r.x + r.w - 42, r.y + 11, 32, 10, GRIS, CARTE, nullptr, true);
  }
  char texte[48];
  if (disponible) formaterMontant(prix, texte, sizeof(texte));
  else strlcpy(texte, "--", sizeof(texte));
  texteAjuste(texte, r.x + 10, r.y + 32, r.w - 20, 24, BLANC, CARTE,
              &FreeSansBold12pt7b);
  formaterVariation(variationValide && disponible, variation, texte, sizeof(texte));
  texteAjuste(texte, r.x + 10, r.y + 65, r.w - 20, 14,
              couleurVariation(variationValide && disponible, variation), CARTE);
}

void dessinerDashboard(const DashboardSnapshot& s, bool cadre) {
  if (cadre) dessinerEntete(false, false);
  dessinerTotal(s);
  dessinerCarte(CARTE_BTC, "BTC", AMBRE, s.btcDisponible, s.btcChf,
                s.btcVariationValide, s.btcVariation, cadre);
  dessinerCarte(CARTE_ETH, "ETH", BLEU_ETH, s.ethDisponible, s.ethChf,
                s.ethVariationValide, s.ethVariation, cadre);
  dessinerPied(s);
}

void dessinerDetail(const DashboardSnapshot& s, bool bitcoin, bool cadre) {
  if (cadre) {
    dessinerEntete(true, bitcoin);
    tft.fillRoundRect(12, 46, 296, 162, 6, CARTE);
    texteAjuste("COURS / CHF", 22, 56, 276, 12, GRIS, CARTE);
    tft.drawFastHLine(22, 177, 276, FILET);
  }
  const bool disponible = bitcoin ? s.btcDisponible : s.ethDisponible;
  const bool variationValide = bitcoin ? s.btcVariationValide : s.ethVariationValide;
  const double prix = bitcoin ? s.btcChf : s.ethChf;
  const double usd = bitcoin ? s.btcUsd : s.ethUsd;
  const double variation = bitcoin ? s.btcVariation : s.ethVariation;
  const double quantite = bitcoin ? s.btcQuantite : s.ethQuantite;
  char montant[40];
  char texte[64];
  if (disponible) formaterMontant(prix, montant, sizeof(montant));
  else strlcpy(montant, "--", sizeof(montant));
  texteAjuste(montant, 22, 77, 276, 36, BLANC, CARTE, &FreeSansBold18pt7b);
  if (disponible) formaterMontant(usd, montant, sizeof(montant));
  snprintf(texte, sizeof(texte), "%s USD", montant);
  texteAjuste(texte, 22, 122, 276, 20, GRIS, CARTE, &FreeSansBold9pt7b);
  formaterVariation(variationValide && disponible, variation, texte, sizeof(texte));
  texteAjuste(texte, 22, 151, 276, 16,
              couleurVariation(variationValide && disponible, variation), CARTE);
  if (quantite >= 0.0) snprintf(texte, sizeof(texte), "Quantite : %.8g %s",
                              quantite, bitcoin ? "BTC" : "ETH");
  else strlcpy(texte, "Quantite a configurer", sizeof(texte));
  texteAjuste(texte, 22, 186, 276, 12, GRIS, CARTE);
  dessinerPied(s);
}

void dessinerVue(bool cadre = true) {
  // Effacement global uniquement a l'ouverture ou lors d'un changement de vue.
  if (cadre) tft.fillScreen(FOND);
  if (vue == Vue::Dashboard) dessinerDashboard(snapshot, cadre);
  else dessinerDetail(snapshot, vue == Vue::DetailBitcoin, cadre);
  derniereVersionAffichee = snapshot.version;
  dernierAgeAfficheMs = millis();
}

void lireSnapshot() {
  if (fileSnapshots == nullptr) {
    return;
  }
  DashboardSnapshot nouveau;
  if (xQueuePeek(fileSnapshots, &nouveau, 0) == pdTRUE) {
    snapshot = nouveau;
    snapshotValide = true;
  }
}

void afficherResumeSerie() {
  Serial.println();
  Serial.println("--- Tableau de bord crypto NiceMCU ---");
  Serial.printf("Quantites : BTC=%.8g, ETH=%.8g ; rafraichissement=5 min.\n",
                config.quantiteBitcoin, config.quantiteEthereum);
  Serial.println("Le reseau s'execute dans une tache separee : le tactile ne bloque pas.");
  Serial.println("Aucun SSID ni mot de passe WiFi n'est affiche.");
}

}  // namespace

void dashboardStartNetwork() {
  static bool demarre = false;
  if (demarre) {
    return;
  }
  demarre = true;

  debutConnexionMs = millis();
  demarrerWiFi();
  fileSnapshots = xQueueCreate(1, sizeof(DashboardSnapshot));
  if (fileSnapshots == nullptr) {
    Serial.println("Dashboard : impossible de creer la file de snapshots.");
    return;
  }
  if (xTaskCreatePinnedToCore(tacheReseau, "crypto", 16384, nullptr, 1,
                              nullptr, 0) != pdPASS) {
    Serial.println("Dashboard : impossible de creer la tache reseau.");
  }
}

void dashboardBegin() {
  vue = Vue::Dashboard;
  dernierePression = false;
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
  dessinerVue();
  afficherResumeSerie();
}

bool dashboardUpdate() {
  if (millis() - derniereLectureMs < board::kTouchPollMs) {
    return false;
  }
  derniereLectureMs = millis();

  const TouchPoint point = touchRead();
  if (!point.readOk) {
    return false;
  }

  const bool frontAppui = point.pressed && !dernierePression;
  dernierePression = point.pressed;

  if (frontAppui) {
    if (DIAG_BTN.contient(point.x, point.y)) {
      Serial.println("TOUCH DIAG : ouverture du diagnostic.");
      return true;
    }

    if (vue == Vue::Dashboard) {
      if (CARTE_BTC.contient(point.x, point.y)) {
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
    }
  }

  lireSnapshot();
  if (snapshotValide && snapshot.version != derniereVersionAffichee) {
    derniereVersionAffichee = snapshot.version;
    dessinerVue(false);
    dernierAgeAfficheMs = millis();
  } else if (millis() - dernierAgeAfficheMs >= 1000) {
    dernierAgeAfficheMs = millis();
    dessinerPied(snapshot);
  }

  return false;
}
