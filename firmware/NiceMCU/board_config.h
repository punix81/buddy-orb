#pragma once
#include <stdint.h>

// Cible NiceMCU-32S-DEV_2.8IPS (ESP32-D0WD-V3).
//
// References verifiees :
// - depot officiel : platformio.ini, include/nicemcu/board_config.h
//   https://github.com/NiceMCU-01/NiceMCU-32S-DEV_2.8IPS
// - schema officiel V2.0 : docs/NiceMCU-32S-2.8IPS_原理图V2.0.pdf
//   blocs TF CARD et SPI.
//
// Le ST7789 est natif en 240 x 320. L'application est montee en paysage
// 320 x 240 avec setRotation(1). Le tactile CST816D reste en coordonnees
// natives 240 x 320 et doit donc etre transforme.
namespace board {

// ---------------------------------------------------------------------------
// Ecran ST7789 (SPI3 / VSPI matrixe sur les broches officielles)
// ---------------------------------------------------------------------------
constexpr uint16_t kPanelWidth = 240;   // portrait natif
constexpr uint16_t kPanelHeight = 320;  // portrait natif
constexpr uint16_t kScreenWidth = 320;  // paysage
constexpr uint16_t kScreenHeight = 240; // paysage

constexpr int kDisplayMosi = 13;
constexpr int kDisplayClock = 14;
constexpr int kDisplayCs = 15;
constexpr int kDisplayDc = 12;
constexpr int kSharedReset = 2;  // reset commun ecran + tactile (officiel)
constexpr int kBacklight = 25;   // actif haut (officiel)
constexpr uint32_t kDisplayHz = 24000000; // 24 MHz (officiel)
constexpr uint8_t kDisplayRotation = 1;   // paysage 320 x 240
constexpr bool kDisplayInvert = true;     // le pilotage officiel inverse les couleurs

// ---------------------------------------------------------------------------
// Tactile capacitif CST816D (I2C)
// ---------------------------------------------------------------------------
constexpr int kTouchSda = 33;
constexpr int kTouchScl = 32;
constexpr int kTouchIrq = 36;
constexpr uint8_t kTouchAddress = 0x15;
constexpr uint32_t kTouchHz = 400000;

// Transformation tactile pour ST7789 setRotation(1).
// Reference : rotation 90 de LVGL utilisee par l'exemple officiel
//   x_ecran = 319 - y_brut
//   y_ecran = x_brut
// Correspondance des deux paysages :
//   rotation 1 : swap=true, invX=true,  invY=false
//   rotation 3 : swap=true, invX=false, invY=true
// Si un coin s'affiche du mauvais cote sur la carte, inverser le drapeau
// correspondant. Si X et Y sont echanges, desactiver kTouchSwapXY.
constexpr bool kTouchSwapXY = true;
constexpr bool kTouchInvertX = true;
constexpr bool kTouchInvertY = false;

// ---------------------------------------------------------------------------
// Carte microSD (SPI2 / HSPI, bus distinct de l'ecran)
// ---------------------------------------------------------------------------
// Schema V2.0, bloc TF CARD : CS = IO05 (CD/DAT3), MOSI = IO23 (CMD),
// CLK = IO18, MISO = IO19 (DAT0).
// Le manuel V2.0 cite IO27 pour le connecteur SPI externe 1,25 mm
// (bloc SPI du schema). Le firmware essaie donc IO05 puis IO27 : la page
// de diagnostic indique la broche qui a effectivement monte la carte.
// La détection de carte (CD, broche 9) n'est pas reliée au schéma : pas de
// détection d'insertion, seul SD.begin() fait foi.
constexpr int kSdClock = 18;
constexpr int kSdMiso = 19;
constexpr int kSdMosi = 23;
constexpr int kSdCsIntegrated = 5;   // connecteur TF integre, schema V2.0
constexpr int kSdCsExternal = 27;    // connecteur SPI externe, manuel V2.0
constexpr uint32_t kSdHz = 10000000; // 10 MHz
constexpr uint32_t kSdHzFallback = 4000000; // 4 MHz si instable

constexpr uint16_t kTouchPollMs = 10;

// 0 = demarrage sur le diagnostic (bring-up), 1 = demarrage sur le tableau
// de bord crypto. Le diagnostic reste accessible par le bouton DIAG.
#ifndef BUDDY_BOOT_DASHBOARD
#define BUDDY_BOOT_DASHBOARD 0
#endif

}  // namespace board
