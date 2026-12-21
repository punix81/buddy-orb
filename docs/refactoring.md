# Buddy Orb : refactoring et validation

Le firmware principal est désormais `firmware/BuddyOrb/BuddyOrb.ino`. Ses 62 lignes initialisent le matériel ; les autres responsabilités sont séparées en modules décrits dans le [guide principal](../README.md#architecture-du-dépôt). Le dossier du sketch correspond à son nom pour l’ouverture dans Arduino IDE.

Corrections couvertes par les tests :

- validation atomique de la configuration, coordonnées numériques finies, durées bornées, doublons crypto ignorés et compatibilité des clés historiques ;
- anti-rebond exigeant 60 ms de stabilité, y compris autour du débordement de `millis()` ;
- tentatives météo et fuseau partagées, cache conservé après une erreur et recul compté sur les appels réels ;
- premier GIF illisible ignoré, erreurs de décodage prises en compte, dernière image affichée pendant la durée demandée et absence de fausse transparence ;
- appui pendant une fenêtre d’information passant au GIF suivant sans dérouler les autres fenêtres ;
- décimales, validité et fraîcheur CoinGecko, changements d’heure en Suisse, décalages fractionnaires et fonctionnement de l’horloge sans météo.

Les sept exécutables de `tests/run.py` compilent les fichiers de production. Les tests de services simulent uniquement les périphériques et le transport nécessaires. Ils ne reconstruisent plus les fonctions depuis des extraits du sketch.

Le rendu des huit écrans de référence générés sur ordinateur est identique pixel par pixel avant et après extraction du module graphique. L’aperçu d’ensemble porte maintenant le nom Buddy Orb.

La compilation PlatformIO passe pour les deux environnements épinglés dans `platformio.ini` : `lolin_s2_mini` (espressif32 6.5.0 / Arduino ESP32 2.0.14) et `nicemcu-32s-dev` (espressif32 7.0.1 / Arduino ESP32 2.0.17, profil officiel NiceMCU). Les tailles de référence sont 81 068 octets de RAM et 988 194 octets de flash pour la LOLIN, 52 628 octets de RAM et 1 062 297 octets de flash pour la NiceMCU. La cible NiceMCU compile ses pilotes ST7789/CST816D/microSD, la logique de configuration, `crypto.cpp` et `network.cpp` ; elle ne compile ni GC9A01A, ni AnimatedGIF, ni le rendu/lecteur GIF de la LOLIN.

Le tableau de bord crypto NiceMCU est implémenté : total CHF BTC + ETH, cartes tactiles BTC/ETH, quantités lues dans `quantites` de `/config.json`, rafraîchissement réussi espacé de 5 minutes et requête réseau dans une tâche FreeRTOS séparée. Le diagnostic reste accessible par `DIAG` et ouvre le tableau de bord par `DASH` ; le démarrage reste sur le diagnostic (`BUDDY_BOOT_DASHBOARD=0`) tant que les vérifications matérielles ne sont pas confirmées.

Sur la carte LOLIN, le cycle d’affichage et le fuseau `Europe/Zurich` ont été observés après installation ; l’écart du relevé horaire avec l’ordinateur était inférieur à une seconde. La validation ne comprend pas de mesure physique des rebonds du TTP223 : les séquences de rebonds sont testées sur ordinateur. La version NiceMCU avec les alertes SD/configuration et Wi-Fi a été flashée, avec vérification des données écrites. Le démarrage série confirme le ST7789 en 320 × 240, une lecture tactile valide, le montage de la microSD et l’ouverture du tableau de bord. Le rejet d’un JSON invalide a été observé sur la carte. Les priorités d’alerte et le retour à un état normal sont couverts par la sixième suite native ; le rendu des erreurs et des montants longs a été contrôlé avec les polices Adafruit sur ordinateur. Le retrait physique de la SD, la coupure du Wi-Fi et la lisibilité/scintillement sur l’écran restent à vérifier sur la carte.

La septième suite vérifie les bougies de 30 minutes, les dates, les intervalles manquants et les réponses invalides. Le rendu animé a été contrôlé sur ordinateur avec des données fictives. Cette version reste à tester sur la NiceMCU.
