#include "logic.h"
#include "state.h"
#include "timezone_rules.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* libelleMeteo(int code) {
  if (code == 0) return "Ciel degage";
  if (code == 1) return "Plutot degage";
  if (code == 2) return "Partiellement nuageux";
  if (code == 3) return "Couvert";
  if (code == 45 || code == 48) return "Brouillard";
  if (code >= 51 && code <= 55) return "Bruine";
  if (code == 56 || code == 57) return "Bruine verglacante";
  if (code >= 61 && code <= 65) return "Pluie";
  if (code == 66 || code == 67) return "Pluie verglacante";
  if (code >= 71 && code <= 75) return "Neige";
  if (code == 77) return "Grains de neige";
  if (code >= 80 && code <= 82) return "Averses";
  if (code == 85 || code == 86) return "Averses de neige";
  if (code == 95) return "Orage";
  if (code == 96 || code == 99) return "Orage avec grele";

  return "Conditions inconnues";
}

int32_t decalageHoraire(const struct tm& locale) {
  char texte[12];
  if (!strftime(texte, sizeof(texte), "%z", &locale) ||
      (texte[0] != '+' && texte[0] != '-')) return INT32_MAX;
  int heures = (texte[1] - '0') * 10 + texte[2] - '0';
  int minutes = (texte[3] - '0') * 10 + texte[4] - '0';
  return (texte[0] == '-' ? -1 : 1) * (heures * 3600 + minutes * 60);
}

bool memoriserFuseauHoraire(JsonObjectConst doc, time_t maintenant, uint32_t receptionMs) {
  const char* nom = doc["timezone"] | "";
  if (!nom[0] || strlen(nom) >= sizeof(fuseau.nom) ||
      !doc["utc_offset_seconds"].is<int32_t>()) return false;
  int32_t decalage = doc["utc_offset_seconds"].as<int32_t>();
  if (decalage < -43200 || decalage > 50400 || decalage % 60 != 0) return false;
  const char* regle = trouverRegleFuseau(nom);
  char choisie[128];
  bool complete = regle != nullptr && maintenant > 1700000000;
  if (complete) {
    snprintf(choisie, sizeof(choisie), "%s", regle);
    // Certaines zones ont des exceptions non exprimables en POSIX (ex. Ramadan).
    // Dans ce cas, le decalage courant fourni par l'API fait autorite.
    if (maintenant > 1700000000) {
      setenv("TZ", choisie, 1);
      tzset();
      struct tm locale;
      complete = localtime_r(&maintenant, &locale) && decalageHoraire(locale) == decalage;
    }
  }
  if (!complete) {
    int32_t absolu = decalage < 0 ? -decalage : decalage;
    // Le signe POSIX est inverse du decalage UTC affiche.
    snprintf(choisie, sizeof(choisie), "LOC%c%ld:%02ld",
             decalage < 0 ? '+' : '-', (long)(absolu / 3600),
             (long)((absolu % 3600) / 60));
  }
  if (setenv("TZ", choisie, 1) != 0) return false;
  tzset();
  snprintf(fuseau.nom, sizeof(fuseau.nom), "%s", nom);
  snprintf(fuseau.posix, sizeof(fuseau.posix), "%s", choisie);
  fuseau.regleComplete = complete;
  fuseau.recuMs = receptionMs;
  fuseau.valide = true;
  return true;
}

bool fuseauDisponible(uint32_t maintenantMs) {
  return fuseau.valide && (fuseau.regleComplete ||
         maintenantMs - fuseau.recuMs <= FUSEAU_OFFSET_MAX_MS);
}

void formaterMontant(double valeur, char* sortie, size_t taille) {
  if (taille == 0) return;
  if (!isfinite(valeur) || valeur < 0.0) {
    snprintf(sortie, taille, "--");
    return;
  }
  if (valeur >= 1e12 || (valeur > 0.0 && valeur < 1e-8)) {
    snprintf(sortie, taille, "%.4g", valeur);
    return;
  }
  uint8_t decimales = valeur >= 1.0 ? 2 : valeur >= 0.01 ? 4 :
                      valeur >= 0.0001 ? 6 : 8;
  char brut[48];
  snprintf(brut, sizeof(brut), "%.*f", decimales, valeur);
  const char* point = strchr(brut, '.');
  size_t entiers = point ? static_cast<size_t>(point - brut) : strlen(brut);
  size_t position = 0;
  for (size_t i = 0; brut[i] && position + 1 < taille; i++) {
    if (i > 0 && i < entiers && ((entiers - i) % 3) == 0) {
      sortie[position++] = ' ';
      if (position + 1 >= taille) break;
    }
    sortie[position++] = brut[i];
  }
  sortie[position] = '\0';
}

uint32_t ageCoursCrypto(const Crypto& crypto, time_t maintenant) {
  if (crypto.sourceTimestamp == 0 || maintenant < 1700000000) return UINT32_MAX;
  return maintenant > crypto.sourceTimestamp ?
         static_cast<uint32_t>(maintenant - crypto.sourceTimestamp) : 0;
}

bool cryptoDisponible(const Crypto& crypto) {
  return crypto.valide &&
         ageCoursCrypto(crypto, time(nullptr)) <= CRYPTO_MAX_AGE_MS / 1000;
}

bool appliquerCoursCrypto(Crypto& crypto, JsonObjectConst cours,
                          time_t maintenant, uint32_t receptionMs) {
  if (!cours["chf"].is<double>() || !cours["usd"].is<double>() ||
      !cours["last_updated_at"].is<uint32_t>()) return false;
  double chf = cours["chf"].as<double>();
  double usd = cours["usd"].as<double>();
  uint32_t timestamp = cours["last_updated_at"].as<uint32_t>();
  if (!isfinite(chf) || !isfinite(usd) || chf <= 0.0 || usd <= 0.0 ||
      maintenant < 1700000000 || timestamp == 0 ||
      static_cast<int64_t>(timestamp) > static_cast<int64_t>(maintenant) + 60 ||
      (maintenant > timestamp && maintenant - timestamp > CRYPTO_MAX_AGE_MS / 1000) ||
      (crypto.valide && timestamp < crypto.sourceTimestamp)) return false;

  crypto.chf = chf;
  crypto.usd = usd;
  crypto.variationValide = cours["chf_24h_change"].is<double>() &&
                          isfinite(cours["chf_24h_change"].as<double>());
  crypto.variation24h = crypto.variationValide ? cours["chf_24h_change"].as<double>() : 0.0;
  crypto.sourceTimestamp = timestamp;
  crypto.recuMs = receptionMs;
  crypto.valide = true;
  return true;
}

void signalerEchecCrypto(uint32_t delaiImposeMs) {
  cryptoErreurReseau = true;
  if (cryptoEchecs < 3) cryptoEchecs++;
  cryptoDelaiTentativeMs = delaiImposeMs ? delaiImposeMs :
    (cryptoEchecs >= 3 ? CRYPTO_RETRY_DELAY_MS : CRYPTO_ERROR_RETRY_MS);
}

bool requeteCryptoAutorisee(uint32_t maintenantMs) {
  return !cryptoTentativeFaite ||
    maintenantMs - cryptoDerniereTentativeMs >= cryptoDelaiTentativeMs;
}

bool requeteMeteoAutorisee(uint32_t maintenantMs) {
  return !meteoTentativeFaite || maintenantMs - meteoDerniereTentativeMs >= meteoDelaiTentativeMs;
}

void terminerRequeteMeteo(bool reussie, uint32_t maintenantMs) {
  meteoTentativeFaite = true;
  meteoDerniereTentativeMs = maintenantMs;
  if (reussie) {
    echecsMeteo = 0;
    meteoDelaiTentativeMs = METEO_CACHE_MAX_MS;
  } else {
    if (echecsMeteo < 3) echecsMeteo++;
    meteoDelaiTentativeMs = echecsMeteo >= 3 ? METEO_RETRY_DELAY_MS : 30000;
  }
}

void BoutonAntiRebond::initialiser(bool appuye, uint32_t maintenantMs) {
  brut_ = stable_ = appuye;
  changementMs_ = maintenantMs;
}

bool BoutonAntiRebond::lire(bool appuye, uint32_t maintenantMs) {
  if (appuye != brut_) {
    brut_ = appuye;
    changementMs_ = maintenantMs;
  }
  if (stable_ == brut_ || maintenantMs - changementMs_ < TOUCH_DEBOUNCE_MS) return false;
  stable_ = brut_;
  return stable_;
}

bool nomGIFValide(const char* nom) {
  if (!nom) return false;
  size_t longueur = strlen(nom);
  // Reserver aussi un caractere pour '/' dans le chemin SD.
  if (longueur < 5 || longueur >= GIF_NAME_MAX - 1 || nom[0] == '.' || nom[0] == '_') return false;
  const char* extension = nom + longueur - 4;
  return extension[0] == '.' && (extension[1] == 'g' || extension[1] == 'G') &&
    (extension[2] == 'i' || extension[2] == 'I') && (extension[3] == 'f' || extension[3] == 'F');
}
