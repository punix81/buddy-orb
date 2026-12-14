#include "logic.h"
#include "state.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
struct CryptoConnue {
  const char* id;
  const char* nom;
  const char* symbole;
  uint16_t couleur;
};
const CryptoConnue CRYPTOS_CONNUES[] = {
  {"bitcoin", "BITCOIN", "B", 0xFD20},
  {"ethereum", "ETHEREUM", "E", COULEUR_ETHEREUM},
  {"solana", "SOLANA", "S", 0x1792},
  {"cardano", "CARDANO", "A", 0x0195},
  {"dogecoin", "DOGECOIN", "D", 0xC526},
  {"ripple", "RIPPLE", "X", 0x2145},
  {"litecoin", "LITECOIN", "L", 0x32F3},
  {"polkadot", "POLKADOT", "P", 0xE00F},
  {"chainlink", "CHAINLINK", "L", 0x2ADB},
  {"binancecoin", "BNB", "B", 0xF5C5},
  {"tether", "TETHER", "T", 0x250F},
  {"tron", "TRON", "T", 0xF821},
};
const uint16_t COULEURS[] = {0xFD20, COULEUR_ETHEREUM, 0x1792, 0xC526, 0xE00F};

long entierBorne(JsonVariantConst valeur, long defaut, long minimum, long maximum) {
  if (!valeur.is<double>()) return defaut;
  double nombre = valeur.as<double>();
  if (!isfinite(nombre)) return defaut;
  if (nombre <= minimum) return minimum;
  if (nombre >= maximum) return maximum;
  return static_cast<long>(nombre);
}

// Une quantite absente, negative ou non finie vaut -1 : le tableau de bord
// affichera "Total incomplet" au lieu d'inventer une valeur.
double quantiteBornee(JsonVariantConst valeur) {
  if (!valeur.is<double>()) return -1.0;
  const double nombre = valeur.as<double>();
  if (!isfinite(nombre) || nombre < 0.0 || nombre > 1.0e9) return -1.0;
  return nombre;
}

bool couleurRGB565(const char* texte, uint16_t& resultat) {
  if (!texte) return false;
  if (*texte == '#') texte++;
  else if (texte[0] == '0' && (texte[1] == 'x' || texte[1] == 'X')) texte += 2;
  if (strlen(texte) != 6) return false;
  for (size_t i = 0; i < 6; i++) {
    char c = texte[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  }
  unsigned long rgb = strtoul(texte, nullptr, 16);
  resultat = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
  return true;
}

bool ajouter(Crypto* liste, uint8_t& nombre, const char* id, const char* nom,
             const char* symbole, const char* couleur, uint32_t duree) {
  if (!id || !id[0] || strlen(id) >= CRYPTO_ID_MAX || nombre >= MAX_CRYPTOS) return false;
  char normalise[CRYPTO_ID_MAX];
  for (size_t i = 0; i <= strlen(id); i++) {
    char c = id[i];
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c && !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    normalise[i] = c;
  }
  for (uint8_t i = 0; i < nombre; i++) {
    if (strcmp(liste[i].id, normalise) == 0) return false;
  }
  const CryptoConnue* connue = nullptr;
  for (const auto& candidate : CRYPTOS_CONNUES) {
    if (strcmp(candidate.id, normalise) == 0) { connue = &candidate; break; }
  }
  Crypto& crypto = liste[nombre];
  snprintf(crypto.id, sizeof(crypto.id), "%s", normalise);
  if (nom && nom[0]) snprintf(crypto.nom, sizeof(crypto.nom), "%s", nom);
  else if (connue) snprintf(crypto.nom, sizeof(crypto.nom), "%s", connue->nom);
  else {
    for (size_t i = 0; i + 1 < sizeof(crypto.nom) && normalise[i]; i++) {
      char c = normalise[i];
      crypto.nom[i] = c == '-' ? ' ' : c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
      crypto.nom[i + 1] = '\0';
    }
  }
  if (symbole && symbole[0]) snprintf(crypto.symbole, sizeof(crypto.symbole), "%s", symbole);
  else if (connue) snprintf(crypto.symbole, sizeof(crypto.symbole), "%s", connue->symbole);
  else { crypto.symbole[0] = crypto.nom[0]; crypto.symbole[1] = '\0'; }
  if (!couleurRGB565(couleur, crypto.couleur)) {
    crypto.couleur = connue ? connue->couleur : COULEURS[nombre % (sizeof(COULEURS) / sizeof(COULEURS[0]))];
  }
  crypto.dureeMs = duree;
  nombre++;
  return true;
}
} // namespace

uint32_t dureeAffichageMs(long secondes) {
  return static_cast<uint32_t>(secondes < 0 ? 0 : secondes > 3600 ? 3600 : secondes) * 1000;
}

bool appliquerConfiguration(JsonObjectConst doc, char* erreur, size_t taille) {
  auto echec = [&](const char* message) { snprintf(erreur, taille, "%s", message); return false; };
  if (doc.isNull()) return echec("objet JSON attendu");
  if (!doc["latitude"].is<double>() || !doc["longitude"].is<double>()) return echec("coordonnees numeriques requises");
  double latitude = doc["latitude"].as<double>();
  double longitude = doc["longitude"].as<double>();
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180) {
    return echec("coordonnees hors limites");
  }
  for (const char* cle : {"wifi_ssid", "wifi_password", "lieu"}) {
    if (!doc[cle].isNull() && !doc[cle].is<const char*>()) return echec("parametre texte attendu");
  }
  const char* ssid = doc["wifi_ssid"] | "";
  const char* motDePasse = doc["wifi_password"] | "";
  if (strlen(ssid) > 32 || strlen(motDePasse) > 64) return echec("identifiants WiFi trop longs");
  if (!doc["cryptos"].isNull() && !doc["cryptos"].is<JsonArrayConst>()) return echec("cryptos doit etre un tableau");
  if (!doc["quantites"].isNull() && !doc["quantites"].is<JsonObjectConst>()) return echec("quantites doit etre un objet");

  // Preparation transactionnelle : une erreur ne laisse pas une config partielle.
  Configuration candidate;
  candidate.latitude = latitude;
  candidate.longitude = longitude;
  snprintf(candidate.ssid, sizeof(candidate.ssid), "%s", ssid);
  snprintf(candidate.motDePasse, sizeof(candidate.motDePasse), "%s", motDePasse);
  snprintf(candidate.lieu, sizeof(candidate.lieu), "%s", doc["lieu"] | "Position");
  candidate.wifiConfiguree = ssid[0] != '\0';
  JsonVariantConst boucles = doc["animetedGif"].isNull() ? doc["animatedGif"] : doc["animetedGif"];
  candidate.bouclesParGif = entierBorne(boucles, GIF_LOOPS_PER_FILE, 1, 255);
  candidate.dureeMeteoMs = dureeAffichageMs(entierBorne(doc["displayMeteo"], METEO_DUREE_MS / 1000, 0, 3600));
  candidate.dureeHeureMs = dureeAffichageMs(entierBorne(doc["displayHeure"], HEURE_DUREE_MS / 1000, 0, 3600));
  if (doc["quantites"].is<JsonObjectConst>()) {
    JsonObjectConst quantites = doc["quantites"];
    candidate.quantiteBitcoin = quantiteBornee(quantites["bitcoin"]);
    candidate.quantiteEthereum = quantiteBornee(quantites["ethereum"]);
  }
  Crypto liste[MAX_CRYPTOS];
  uint8_t nombre = 0;
  if (doc["cryptos"].is<JsonArrayConst>()) {
    for (JsonVariantConst entree : doc["cryptos"].as<JsonArrayConst>()) {
      if (nombre >= MAX_CRYPTOS) break;
      if (entree.is<const char*>()) {
        ajouter(liste, nombre, entree.as<const char*>(), nullptr, nullptr, nullptr, CRYPTO_DUREE_MS);
      } else if (entree.is<JsonObjectConst>()) {
        ajouter(liste, nombre, entree["id"] | "", entree["nom"] | "", entree["symbole"] | "",
                entree["couleur"] | "", dureeAffichageMs(entierBorne(entree["display"], CRYPTO_DUREE_MS / 1000, 0, 3600)));
      }
    }
  } else {
    ajouter(liste, nombre, "bitcoin", nullptr, nullptr, nullptr,
            dureeAffichageMs(entierBorne(doc["displayBitcoin"], CRYPTO_DUREE_MS / 1000, 0, 3600)));
    ajouter(liste, nombre, "ethereum", nullptr, nullptr, nullptr,
            dureeAffichageMs(entierBorne(doc["displayEthereum"], CRYPTO_DUREE_MS / 1000, 0, 3600)));
  }
  config = candidate;
  for (uint8_t i = 0; i < MAX_CRYPTOS; i++) cryptos[i] = liste[i];
  nombreCryptos = nombre;
  meteo = Meteo{};
  fuseau = FuseauHoraire{};
  cryptoTentativeFaite = cryptoErreurReseau = false;
  cryptoEchecs = echecsMeteo = 0;
  meteoTentativeFaite = false;
  cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
  snprintf(erreur, taille, "%s", candidate.wifiConfiguree ? "ok" : "wifi_ssid vide");
  return true;
}

bool appliquerMeteo(JsonObjectConst courant, uint32_t receptionMs) {
  if (!courant["temperature_2m"].is<double>()) return false;
  double temperature = courant["temperature_2m"].as<double>();
  if (!isfinite(temperature)) return false;
  double ressenti = courant["apparent_temperature"].is<double>() ? courant["apparent_temperature"].as<double>() : temperature;
  if (!isfinite(ressenti)) return false;
  Meteo suivante;
  suivante.temperature = temperature;
  suivante.ressenti = ressenti;
  suivante.code = courant["weather_code"].is<int>() ? courant["weather_code"].as<int>() : -1;
  suivante.recuMs = receptionMs;
  suivante.valide = true;
  if (!isfinite(suivante.temperature) || !isfinite(suivante.ressenti)) return false;
  meteo = suivante;
  return true;
}

// La cible NiceMCU a besoin des deux cartes BTC/ETH meme si la liste
// "cryptos" de /config.json ne les contient pas ou les desactive.
void assurerCryptosDashboard() {
  const char* ids[] = {"bitcoin", "ethereum"};
  for (const char* id : ids) {
    Crypto* existant = nullptr;
    for (uint8_t i = 0; i < nombreCryptos; i++) {
      if (strcmp(cryptos[i].id, id) == 0) {
        existant = &cryptos[i];
        break;
      }
    }
    if (existant != nullptr) {
      if (existant->dureeMs == 0) existant->dureeMs = CRYPTO_DUREE_MS;
    } else {
      ajouter(cryptos, nombreCryptos, id, nullptr, nullptr, nullptr, CRYPTO_DUREE_MS);
    }
  }
}
