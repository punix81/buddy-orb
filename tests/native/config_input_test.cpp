#include "logic.h"
#include "state.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

int main() {
  JsonDocument doc;
  char erreur[80];
  auto load = [&](const char* json) {
    assert(!deserializeJson(doc, json));
    return appliquerConfiguration(doc.as<JsonObjectConst>(), erreur, sizeof(erreur));
  };
  assert(load(R"({"wifi_ssid":"example","latitude":46.79558260550576,"longitude":7.152527107020956,"lieu":"Maison","animetedGif":2,"displayMeteo":10,"quantites":{"bitcoin":0.25,"ethereum":2.0},"cryptos":[{"id":"bitcoin","display":10},{"id":"ethereum","display":10},{"id":"solana","couleur":"#14F195","display":10},{"id":"ripple","symbole":"xrp","display":10},{"id":"cardano","symbole":"ADA","display":10}]})"));
  assert(config.wifiConfiguree && config.bouclesParGif == 2 && config.dureeHeureMs == 10000);
  assert(config.dureeMeteoMs == 10000 && nombreCryptos == 5);
  assert(std::abs(config.quantiteBitcoin - 0.25) < 1e-12);
  assert(std::abs(config.quantiteEthereum - 2.0) < 1e-12);
  assert(std::abs(config.latitude - 46.79558260550576) < 1e-12);
  assert(std::string(cryptos[3].symbole) == "xrp" && std::string(cryptos[4].symbole) == "ADA");
  for (uint8_t i = 0; i < nombreCryptos; ++i) assert(cryptos[i].dureeMs == 10000);
  const char* invalid[] = {
    "[]", "{}", R"({"latitude":46,"longitude":7,"wifi_ssid":true})", R"({"latitude":"46.8","longitude":7})",
    R"({"latitude":true,"longitude":7})", R"({"latitude":0,"longitude":null})",
    R"({"latitude":91,"longitude":7})", R"({"latitude":0,"longitude":181})",
    R"({"latitude":0,"longitude":7,"cryptos":{}})",
    R"({"latitude":0,"longitude":7,"quantites":[]})"
  };
  for (const char* bad : invalid) {
    assert(!load(bad));
    assert(nombreCryptos == 5 && config.bouclesParGif == 2 && config.dureeHeureMs == 10000);
    assert(std::string(config.lieu) == "Maison");
  }
  assert(load(R"({"latitude":0,"longitude":0,"quantites":{"bitcoin":-1,"ethereum":"x"}})"));
  assert(config.quantiteBitcoin == -1.0 && config.quantiteEthereum == -1.0);
  assert(load(R"({"latitude":0,"longitude":0,"animatedGif":3,"displayBitcoin":0,"displayEthereum":12})"));
  assert(nombreCryptos == 2 && cryptos[0].dureeMs == 0 && cryptos[1].dureeMs == 12000);
  assert(config.bouclesParGif == 3 && !config.wifiConfiguree);
  assert(load(R"({"latitude":0,"longitude":0,"cryptos":[],"displayMeteo":0,"displayHeure":0})"));
  assert(nombreCryptos == 0 && config.dureeHeureMs == 0 && config.dureeMeteoMs == 0);
  assert(load(R"({"latitude":0,"longitude":0,"cryptos":["BITCOIN","bitcoin",{"id":"bad&id"},"new-coin",{"id":"cardano","display":-1}],"animetedGif":1e200,"displayMeteo":1e200,"displayHeure":-12})"));
  assert(nombreCryptos == 3 && config.bouclesParGif == 255 && config.dureeMeteoMs == 3600000 && config.dureeHeureMs == 0);
  assert(std::string(cryptos[1].nom) == "NEW COIN" && cryptos[2].dureeMs == 0);
  assert(dureeAffichageMs(-1) == 0 && dureeAffichageMs(999999) == 3600000);

  assert(load(R"({"latitude":0,"longitude":0,"cryptos":[],"quantites":{"bitcoin":1}})"));
  assert(nombreCryptos == 0);
  assurerCryptosDashboard();
  assert(nombreCryptos == 2);
  assert(std::string(cryptos[0].id) == "bitcoin" && cryptos[0].dureeMs > 0);
  assert(std::string(cryptos[1].id) == "ethereum" && cryptos[1].dureeMs > 0);
  assurerCryptosDashboard();
  assert(nombreCryptos == 2);

  assert(!deserializeJson(doc, R"({"temperature_2m":2.8,"apparent_temperature":0.4,"weather_code":3})"));
  assert(appliquerMeteo(doc.as<JsonObjectConst>(), 1234));
  assert(meteo.valide && meteo.code == 3 && meteo.recuMs == 1234);
  assert(!deserializeJson(doc, R"({"temperature_2m":"wrong"})"));
  assert(!appliquerMeteo(doc.as<JsonObjectConst>(), 9999));
  assert(meteo.recuMs == 1234 && meteo.code == 3);
  assert(!deserializeJson(doc, R"({"temperature_2m":1e300})"));
  assert(!appliquerMeteo(doc.as<JsonObjectConst>(), 9999));
  assert(meteo.recuMs == 1234);
  assert(!deserializeJson(doc, R"({"temperature_2m":0})"));
  assert(appliquerMeteo(doc.as<JsonObjectConst>(), 2000) && meteo.code == -1);

  // One shared retry budget, including while an old cached reading is valid.
  meteoTentativeFaite = false;
  assert(requeteMeteoAutorisee(0));
  terminerRequeteMeteo(false, 0);
  assert(!requeteMeteoAutorisee(10000) && requeteMeteoAutorisee(30000));
  terminerRequeteMeteo(false, 30000);
  terminerRequeteMeteo(false, 60000);
  assert(!requeteMeteoAutorisee(100000) && requeteMeteoAutorisee(660000));
  terminerRequeteMeteo(true, UINT32_MAX - 100);
  assert(echecsMeteo == 0 && !requeteMeteoAutorisee(20000));
  assert(requeteMeteoAutorisee(600000));

  // Raw bouncing must restart the whole debounce interval.
  BoutonAntiRebond b;
  b.initialiser(false, 0);
  assert(!b.lire(true, 1000));
  assert(!b.lire(false, 1010));
  assert(!b.lire(true, 1020));
  assert(!b.lire(true, 1079));
  assert(b.lire(true, 1080));
  assert(!b.lire(true, 2000));
  assert(!b.lire(false, 2010));
  assert(!b.lire(false, 2070));
  assert(!b.lire(true, 2080));
  assert(b.lire(true, 2140));
  b.initialiser(false, UINT32_MAX - 30);
  assert(!b.lire(true, UINT32_MAX - 20));
  assert(b.lire(true, 40));
  assert(nomGIFValide("eye.GiF") && !nomGIFValide("._eye.gif") && !nomGIFValide("eye.png"));
  std::string name(58, 'x'); name += ".gif";
  assert(nomGIFValide(name.c_str()));
  name.insert(0, "x"); assert(!nomGIFValide(name.c_str()));
  puts("OK: actual config, quantities, atomic failures, legacy keys, durations, weather validation, shared backoff, debounce, GIF path bounds");
}
