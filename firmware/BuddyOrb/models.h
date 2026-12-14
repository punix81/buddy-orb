#pragma once
#include "settings.h"

struct Configuration {
  bool wifiConfiguree = false;
  char ssid[33] = "";
  char motDePasse[65] = "";
  double latitude = 0.0f;
  double longitude = 0.0f;
  char lieu[24] = "Position";
  uint8_t bouclesParGif = GIF_LOOPS_PER_FILE;
  uint32_t dureeMeteoMs = METEO_DUREE_MS;
  uint32_t dureeHeureMs = HEURE_DUREE_MS;
  // Quantites du tableau de bord crypto, en unites de chaque crypto.
  // -1 signifie "non renseignee" : le total est alors incomplet.
  double quantiteBitcoin = -1.0;
  double quantiteEthereum = -1.0;
};

struct Meteo {
  bool valide = false;
  float temperature = 0.0f;
  float ressenti = 0.0f;
  int code = -1;
  uint32_t recuMs = 0;
};

struct FuseauHoraire {
  bool valide = false;
  bool regleComplete = false;
  char nom[64] = "";
  char posix[128] = "UTC0";
  uint32_t recuMs = 0;
};
struct Crypto {
  char id[CRYPTO_ID_MAX] = "";
  char nom[CRYPTO_NOM_MAX] = "";
  char symbole[CRYPTO_SYMBOLE_MAX] = "";
  uint16_t couleur = 0xFD20;
  uint32_t dureeMs = CRYPTO_DUREE_MS;
  bool valide = false;
  double chf = 0.0;
  double usd = 0.0;
  double variation24h = 0.0;
  bool variationValide = false;
  uint32_t sourceTimestamp = 0;
  uint32_t recuMs = 0;
};
