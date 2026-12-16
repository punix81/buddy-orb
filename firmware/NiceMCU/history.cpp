#include <Arduino.h>
#include "http_body.h"
#include <WiFiClientSecure.h>
#include "certificates.h"
#include "candles.h"
#include "retry.h"
#if BUDDY_MEMORY_DIAG
#include "memory_diag.h"
#endif

// One request at a time, after the spot quotes. Keep chart errors separate.
int fetchHistory(bool btc, History& result, uint32_t& retry) {
#if BUDDY_MEMORY_DIAG
  memoryDiag::Request measure(btc ? "btc-ohlc" : "eth-ohlc");
#endif
  WiFiClientSecure client;
  client.setCACert(CA_ISRG);
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(5000);
  char url[100];
  snprintf(url, sizeof(url), "https://api.coingecko.com/api/v3/coins/%s/ohlc?vs_currency=chf&days=1",
           btc ? "bitcoin" : "ethereum");
  if (!http.begin(client, url)) return -1;
  const char* headers[] = {"Retry-After"};
  http.collectHeaders(headers, 1);
  int code = http.GET();
  if (code == 429 || (code >= 400 && http.hasHeader("Retry-After")))
    retry = retryDelay(http.header("Retry-After").c_str(), time(nullptr));
  if (code == 200) {
    const char* charge = readJsonBody(http);
    http.end();
    return parseHistory(charge, result, time(nullptr)) ? 200 : -1;
  }
  http.end();
  return code;
}
