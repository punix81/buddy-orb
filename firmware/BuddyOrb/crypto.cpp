#include "console_log.h"
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include "http_body.h"
#include "app.h"
#include "retry.h"
#include "certificates.h"
#if defined(BUDDY_TARGET_NICEMCU) && BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif

bool recupererCryptos() {
  uint32_t debut = millis();
  if (!requeteCryptoAutorisee(debut)) return false;

  char ids[MAX_CRYPTOS * CRYPTO_ID_MAX] = "";
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    if (cryptos[i].dureeMs == 0) continue;
    if (ids[0]) strlcat(ids, ",", sizeof(ids));
    strlcat(ids, cryptos[i].id, sizeof(ids));
  }
  if (!ids[0]) return false;
  cryptoTentativeFaite = true;
  cryptoDerniereTentativeMs = debut;

  if (!assurerWiFi(5000) || !assurerHeure(8000)) {
    strlcpy(cryptoEtat, "RESEAU / HEURE", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }

#if defined(BUDDY_TARGET_NICEMCU) && BUDDY_MEMORY_DIAG
  memoryDiag::Request measure("spot");
#endif
  WiFiClientSecure client;
  client.setCACert(CA_ISRG);
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  char url[560];
  snprintf(url, sizeof(url),
    "https://api.coingecko.com/api/v3/simple/price"
    "?ids=%s&vs_currencies=chf,usd&include_24hr_change=true"
    "&include_last_updated_at=true&precision=full", ids);
  if (!http.begin(client, url)) {
    strlcpy(cryptoEtat, "ERREUR HTTPS", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }
  const char* entetes[] = {"Retry-After"};
  http.collectHeaders(entetes, 1);
  int codeHTTP = http.GET();
  if (codeHTTP != HTTP_CODE_OK) {
    BUDDY_LOG(printf("CoinGecko : echec HTTP (%d).\n", codeHTTP));
    snprintf(cryptoEtat, sizeof(cryptoEtat), "HTTP %d", codeHTTP);
    uint32_t delaiMs = 0;
    if (codeHTTP == 429 || http.hasHeader("Retry-After")) {
      delaiMs = retryDelay(http.header("Retry-After").c_str(), time(nullptr));
      cryptoDerniereTentativeMs = millis();
    }
    http.end();
    signalerEchecCrypto(delaiMs);
    return false;
  }
  const char* charge = readJsonBody(http);
  http.end();
  JsonDocument doc;
  DeserializationError erreur = deserializeJson(doc, charge);
  if (erreur || !doc.is<JsonObject>()) {
    BUDDY_LOG(println("CoinGecko : reponse JSON invalide."));
    strlcpy(cryptoEtat, "JSON INVALIDE", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }

  time_t maintenant = time(nullptr);
  uint8_t recus = 0;
  uint8_t attendus = 0;
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    Crypto& crypto = cryptos[i];
    if (crypto.dureeMs == 0) continue;
    attendus++;
    if (!appliquerCoursCrypto(crypto, doc[crypto.id].as<JsonObjectConst>(),
                             maintenant, millis())) {
      BUDDY_LOG(printf("%s : cours absent, invalide ou trop ancien.\n", crypto.id));
      continue;
    }
    recus++;
    BUDDY_LOG(printf("CoinGecko %s : %.8f CHF / %.8f USD ; source=%lu ; age=%lu s.\n",
                  crypto.id, crypto.chf, crypto.usd,
                  (unsigned long)crypto.sourceTimestamp,
                  (unsigned long)ageCoursCrypto(crypto, maintenant)));
  }
  if (recus == 0) {
    strlcpy(cryptoEtat, "COURS INVALIDES", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }
  cryptoEchecs = 0;
  cryptoErreurReseau = recus != attendus;
  strlcpy(cryptoEtat, recus == attendus ? "OK" : "REPONSE PARTIELLE", sizeof(cryptoEtat));
  cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
  return true;
}

#ifndef BUDDY_TARGET_NICEMCU
bool afficherCryptoTransition(Crypto& crypto, uint32_t dureeMs) {
  if (!config.wifiConfiguree || dureeMs == 0) return false;
  recupererCryptos();
  bool disponible = cryptoDisponible(crypto);
  if (disponible) afficherCrypto(crypto);
  else afficherCryptoIndisponible(crypto);

  // Poll local uniquement : recupererCryptos gere le quota global d'appels.
  uint32_t debut = millis();
  uint32_t dernierAffichageMs = debut;
  while (millis() - debut < dureeMs) {
    if (boutonTactilePresse()) return true;
    uint32_t dernierEssai = cryptoDerniereTentativeMs;
    bool nouveauCours = recupererCryptos();
    bool nouvelEssai = dernierEssai != cryptoDerniereTentativeMs;
    bool encoreDisponible = cryptoDisponible(crypto);
    if (nouveauCours || encoreDisponible != disponible || (nouvelEssai && !encoreDisponible)) {
      if (encoreDisponible) afficherCrypto(crypto);
      else afficherCryptoIndisponible(crypto);
      disponible = encoreDisponible;
      dernierAffichageMs = millis();
    } else if (disponible && millis() - dernierAffichageMs >= 1000) {
      afficherStatutCrypto(crypto);
      dernierAffichageMs = millis();
    }
    delay(TOUCH_POLL_MS);
  }
  return false;
}
#endif
