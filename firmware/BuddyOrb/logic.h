#pragma once
#include <ArduinoJson.h>
#include <time.h>
#include "models.h"

const char* libelleMeteo(int code);
int32_t decalageHoraire(const struct tm& locale);
bool memoriserFuseauHoraire(JsonObjectConst doc, time_t maintenant, uint32_t receptionMs);
bool fuseauDisponible(uint32_t maintenantMs);
void formaterMontant(double valeur, char* sortie, size_t taille);
uint32_t ageCoursCrypto(const Crypto& crypto, time_t maintenant);
bool cryptoDisponible(const Crypto& crypto);
bool appliquerCoursCrypto(Crypto& crypto, JsonObjectConst cours, time_t maintenant, uint32_t receptionMs);
void signalerEchecCrypto(uint32_t delaiImposeMs);
bool requeteCryptoAutorisee(uint32_t maintenantMs);
uint32_t dureeAffichageMs(long secondes);
bool appliquerConfiguration(JsonObjectConst doc, char* erreur, size_t taille);
void assurerCryptosDashboard();
bool appliquerMeteo(JsonObjectConst courant, uint32_t receptionMs);

bool requeteMeteoAutorisee(uint32_t maintenantMs);
void terminerRequeteMeteo(bool reussie, uint32_t maintenantMs);
bool nomGIFValide(const char* nom);

class BoutonAntiRebond {
 public:
  void initialiser(bool appuye, uint32_t maintenantMs);
  bool lire(bool appuye, uint32_t maintenantMs);
 private:
  bool brut_ = false;
  bool stable_ = false;
  uint32_t changementMs_ = 0;
};
