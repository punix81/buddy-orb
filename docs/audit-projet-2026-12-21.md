# Audit actuel du projet Buddy Orb — 21 décembre 2026

## Périmètre et état

- Dépôt : `Buddy-eye`
- Branche : `feat/cyberdesk-opencode-buddy`
- Révision : `36036c9` — *feat(nicemcu): add cyberpunk Clock & Weather app with Open-Meteo integration*
- État Git : branche à jour d’`origin/feat/cyberdesk-opencode-buddy`, 6 commits d’avance sur `main` (`0/6`), aucun fichier modifié suivi ; seul `docs/rapport-opencode-buddy-nicemcu.md` est non suivi.
- Cibles couvertes : `lolin_s2_mini` (ESP32-S2) et `nicemcu-32s-dev` (ESP32 + ST7789 + CST816D + microSD).
- Méthode : revue statique du code, des tests et de la documentation ; compilation PlatformIO des deux environnements ; exécution des tests natifs ; réexécution des tests sous ASan/UBSan ; sondes natives ponctuelles pour vérifier deux hypothèses. Aucun matériel, aucune API externe réelle et aucun bridge OpenCode réel n’ont été utilisés. Aucun code source n’a été modifié par cet audit ; ce rapport a seulement été ajouté.

## Verdict

**Pas de blocage critique détecté ; intégration à consolider avant fusion.**

Le firmware compile pour les deux cibles et les 11 suites natives passent (y compris sous ASan/UBSan). Les protections principales déjà documentées dans les audits précédents sont bien présentes : validation transactionnelle de `/config.json`, HTTPS avec vérification TLS par racines ISRG, corps HTTP borné, requête réseau séparée sur la NiceMCU, modèle d’état Buddy validé et borné, absence de secrets versionnés.

Trois points empêchent toutefois de considérer l’état comme « prêt à fusionner » : un défaut fonctionnel sur la liste crypto saturée, une dérive documentaire importante (dont une affirmation fausse sur les logs de production), et un budget flash qui n’a plus la marge annoncée par les documents de référence. Deux défauts secondaires et des points d’hygiène/sécurité complètent le rapport.

## Vérifications effectuées

| Commande / contrôle | Résultat |
|---|---|
| `pio run -e nicemcu-32s-dev` | **SUCCESS** (15,66 s) — aucune alerte projet ; RAM 69 116 / 327 680 (21,1 %), Flash 1 130 393 / 1 310 720 (86,2 %) |
| `pio run -e lolin_s2_mini` | **SUCCESS** (14,08 s) — 1 alerte du framework (`esp32-hal-uart.c:153`), aucune alerte projet ; RAM 87 244 / 327 680 (26,6 %), Flash 991 146 / 1 310 720 (75,6 %) |
| `python3 tests/run.py` | **11/11 suites OK** |
| Réexécution des 11 suites avec `-fsanitize=address,undefined` | **11/11 OK**, aucun rapport ASan/UBSan |
| `git diff --check` | propre |
| Recherche de secrets / mots de passe dans les fichiers suivis | aucun secret réel ; seuls les placeholders de `config.example.json` / `config.exemple.json` |
| Sonde native `assurerCryptosDashboard()` avec 10 cryptos autres que BTC/ETH | `cryptos=10 btc=0 eth=0` — **défaut F01 confirmé** |
| Sonde native `StateManager::begin()` après remise à zéro | `activeSessions=7`, `bridgeKnown=1`, `bridge=9.9.9` conservés — **défaut F04 confirmé** |

Tailles mesurées le 21 décembre 2026 :

| Cible | RAM | Flash PlatformIO | `firmware.bin` | Marge dans `app0` (1 310 720) |
|---|---:|---:|---:|---:|
| `lolin_s2_mini` | 87 244 (26,6 %) | 991 146 (75,6 %) | 991 504 | 319 216 (24,4 %) |
| `nicemcu-32s-dev` | 69 116 (21,1 %) | 1 130 393 (86,2 %) | 1 136 976 | **173 744 (13,3 %)** |

## Constats

### F01 — [P1, fonctionnel] BTC/ETH ne sont pas ajoutés au tableau de bord si la liste `cryptos` est saturée

**Preuves :** `firmware/BuddyOrb/logic.cpp:192-208` (`assurerCryptosDashboard`), `firmware/BuddyOrb/config_logic.cpp:63-100` (`ajouter`), `firmware/BuddyOrb/settings.h:58` (`MAX_CRYPTOS = 10`). `README.md:524` annonce que le tableau de bord complète automatiquement la liste avec BTC et ETH.

La configuration accepte jusqu’à 10 cryptos. `assurerCryptosDashboard()` ajoute BTC puis ETH uniquement s’il reste de la place (`nombre >= MAX_CRYPTOS` fait échouer `ajouter`). Avec 9 cryptos sans BTC/ETH, seul l’un des deux est ajouté ; avec 10, aucun des deux ne l’est. La sonde native le confirme : `cryptos=10 btc=0 eth=0`.

**Impact :** le tableau de bord NiceMCU affiche `--`, ne calcule pas le portefeuille et n’interroge pas BTC/ETH. Le défaut n’apparaît que pour une configuration chargée (9 ou 10 entrées), mais il contredit directement le comportement annoncé.

**Correction recommandée :** garantir deux emplacements pour BTC et ETH (réserver/remplacer explicitement des entrées, ou passer `MAX_CRYPTOS` à 12 avec ajustement des buffers et de la documentation), puis ajouter un test de saturation à 9 et 10 entrées.

### F02 — [P1, documentation et exploitation] Dérive documentaire et affirmation fausse sur les logs de production

**Preuves :**

- `README.md:608` affirme que, pour un `/config.json` refusé, « le moniteur donne le détail ». Or `firmware/BuddyOrb/console_log.h:4-5` désactive entièrement `BUDDY_LOG` sur la NiceMCU en production (`BUDDY_TARGET_NICEMCU` sans `BUDDY_MEMORY_DIAG`). Le moniteur série ne contient alors que le flux NDJSON Buddy, pas les traces de diagnostic. Les étapes de `README.md:451,453` supposent aussi des traces `TOUCH COIN` / `CFG` visibles au moniteur, alors qu’elles ne le sont qu’avec `BUDDY_MEMORY_DIAG=1` (mentionné seulement plus haut, `README.md:446`).
- `docs/refactoring.md:20` indique un démarrage sur le diagnostic (`BUDDY_BOOT_DASHBOARD=0`), alors que `platformio.ini:58` force `-DBUDDY_BOOT_DASHBOARD=1` et que `README.md:495` le confirme.
- `docs/refactoring.md:14` parle de « sept exécutables » et `README.md:643` de « dix suites » ; `tests/run.py` en exécute **11**.
- Les tailles de référence sont incohérentes entre elles et avec la compilation actuelle : `README.md:421-422` (LOLIN 81 068 / 988 194 ; NiceMCU 49 588 / 1 051 085), `docs/refactoring.md:18` (LOLIN 81 068 / 988 194 ; NiceMCU 52 628 / 1 062 297), `docs/phase-1-2.md:11-13` (NiceMCU RAM 60 728, Flash 1 074 405, image 1 080 976, marge 229 744). Les mesures du 21 décembre sont dans le tableau ci-dessus.
- Les documents de validation décrivent encore des contrôles à faire (retrait SD, perte Wi-Fi, tactile, scintillement, protocole 2 h, météo/NTP/GIF LOLIN, liaison CH340 réelle) ; `docs/rapport-opencode-buddy-nicemcu.md`, non suivi, indique lui-même que la liaison réelle reste à valider.

**Impact :** un opérateur qui suit le guide de dépannage en production ne verra pas les traces annoncées ; les chiffres de capacité et l’état de validation peuvent induire une décision de fusion trop optimiste.

**Correction recommandée :** remettre la documentation au niveau de `36036c9` (logs conditionnels sur NiceMCU, `BUDDY_BOOT_DASHBOARD=1`, nombre réel de suites, tailles mesurées, état exact des validations matérielles), et ne conserver qu’un seul exemple de configuration (`config.example.json`) comme source de vérité.

### F03 — [P2, capacité] La marge flash a fortement diminué et le document de décision n’est plus à jour

**Preuves :** mesures du tableau ci-dessus ; `docs/phase-1-2.md:3,11-13` retient « GO WITH RESERVATIONS » sur la base de 82,0 % de flash et d’une marge de 229 744 octets ; la compilation actuelle utilise 86,2 % du slot et ne laisse que 173 744 octets dans `firmware.bin` (13,3 %). La RAM statique passe de 60 728 à 69 116 octets (+8 388). Les partitions générées contiennent toujours `app0` et `app1` (1 310 720 chacune).

**Impact :** les ajouts récents (OpenCode Buddy, Clock & Weather, navigation, service réseau) ont consommé une partie significative de la réserve ; toute nouvelle fonctionnalité non triviale ou une future OTA doit être re-chiffrée. Le critère de marge de la phase 1.2 n’a pas été réévalué après ces ajouts.

**Correction recommandée :** refaire le point de capacité avant fusion, décider si un autre partitionnement est nécessaire, puis exécuter le protocole de stabilité de deux heures sur la carte. Ne pas se fier aux chiffres de `docs/phase-1-2.md` sans les régénérer.

### F04 — [P2, protocole/état] `StateManager::begin()` ne réinitialise pas toutes les métriques et versions

**Preuves :** `firmware/NiceMCU/buddy/StateManager.cpp:40-51` remet à zéro `state_`, `sessions_`, `model_`, `agent_`, `diagnostic_`, `usb_`, `bridge_` et `opencode_`, mais laisse `metrics_`, `versions_`, `mock_` et `configMock_` inchangés. `BridgeLink::schedule()` appelle `state_.begin(now)` lors d’un timeout de lien (`BridgeLink.cpp:20-28`), puis ne réinitialise explicitement que `mock_` et `configMock_`. La sonde native confirme que `activeSessions` et `versions.bridge` survivent à `begin()`.

**Impact :** après une déconnexion du bridge, le modèle conserve des métriques et versions de l’ancienne session. L’écran actuel n’affiche que le visage et le statut, donc l’exposition visible est limitée aujourd’hui, mais tout futur écran Sessions/Tokens/MCP ou diagnostic protocolaire utiliserait des données périmées.

**Correction recommandée :** réinitialiser `metrics_ = BuddyMetrics{}`, `versions_ = Versions{}`, `mock_ = false`, `configMock_ = false` dans `StateManager::begin()` (et vérifier de la même manière `AnimationEngine::begin()` s’il est réutilisé), puis ajouter un test de timeout dans `nicemcu_buddy_test.cpp`.

### F05 — [P2, qualité/processus] Pas de CI et couverture native partielle des modules de production

**Preuves :** aucun répertoire `.github` ni configuration de CI n’est présent. `tests/run.py` compile 11 suites, mais plusieurs modules importants ne sont couverts que par la compilation PlatformIO : `dashboard.cpp`, `dashboard_draw.cpp`, `network_service.cpp`, `opencode.cpp`, `weather_art.cpp`, `storage.cpp`, `touch.cpp`, `display.cpp`, `diagnostic.cpp`, `history.cpp` (partie réseau) et `applications.cpp`. Les tests natifs simulent les files, le matériel et le réseau ; ils ne reproduisent ni l’ordonnanceur FreeRTOS, ni les délais TLS/Wi-Fi, ni la SD réelle. La recette matérielle de deux heures et les contrôles hors ligne / retrait SD / perte Wi-Fi restent explicitement à faire dans les documents d’audit.

**Impact :** une régression sur le rendu, l’ordonnancement réseau ou le matériel peut être livrée alors que la CI locale reste verte.

**Correction recommandée :** ajouter au minimum une CI qui exécute `python3 tests/run.py` et `pio run -e lolin_s2_mini` + `pio run -e nicemcu-32s-dev` ; ajouter des tests natifs ciblés pour `assurerCryptosDashboard` saturé, `StateManager::begin`, le planning `network_service` (avec clock simulée) et les bornes de rendu ; consigner les résultats du protocole 2 h sur carte.

### F06 — [P3, sécurité/durcissement] Points à surveiller malgré une bonne base

Points positifs vérifiés :

- aucun secret réel versionné ; `config.json` est ignoré ; SSID/mot de passe sont masqués sur l’écran de diagnostic et absents des messages de configuration ;
- HTTPS avec `setCACert(CA_ISRG)` pour CoinGecko et Open-Meteo, aucune trace de `setInsecure` ;
- validation stricte et atomique de `/config.json` (coordonnées finies/bornées, identifiants crypto limités à `[a-z0-9-]`, longueurs Wi-Fi bornées) ;
- corps JSON limité à 6 144 octets + zéro terminal (`http_body.h`), un seul client réseau actif ;
- parseur NDJSON borné à 2 048 octets/ligne, validation de types/clés/séquences, réponse d’erreur limitée en fréquence, chaînes affichées `model`/`agent`/`diagnostic` nettoyées des caractères de contrôle ;
- alertes crypto protégées par section critique, préférences NVS bornées.

Réserves :

- **Taille de `/config.json` non plafonnée** dans `firmware/NiceMCU/storage.cpp:67-77` et `firmware/BuddyOrb/configuration.cpp:12-13` : un fichier SD volumineux ou corrompu fait porter l’allocation à ArduinoJson sans limite explicite. Plafonner la taille (par exemple 4–8 Kio) avant désérialisation et refuser proprement au-delà.
- **Secrets en clair sur la microSD** : mot de passe Wi-Fi et coordonnées dans `/config.json` ; risque physique accepté à documenter, ou à protéger si le modèle de menace inclut le vol de carte.
- **Chaînes non nettoyées** : `lieu`, `nom`, `symbole` de configuration et les alias/modèles de sessions/MCP du parseur Buddy ne passent pas par le même filtre de caractères de contrôle que `StateManager::copySanitized` ; impact actuel limité car ces champs de sessions/MCP ne sont pas encore affichés, mais à traiter avant d’ajouter ces écrans.
- **Délai total des requêtes HTTP non borné** : les timeouts par opération existent, mais un serveur qui ralentit progressivement peut retenir la tâche réseau (sans bloquer l’interface sur NiceMCU, mais en bloquant potentiellement la boucle principale sur LOLIN).
- **Racines TLS statiques** : prévoir la revue de renouvellement des certificats ISRG dans la maintenance.

### F07 — [P3, hygiène du dépôt et observations mineures]

- `docs/rapport-opencode-buddy-nicemcu.md` est non suivi et ne sera pas livré avec la branche.
- `config.exemple.json` (ancien, 18 lignes) coexiste avec `config.example.json` (celui référencé par le README, 39 lignes avec exemples SOL/RIPPLE/CARDANO) : risque de confusion ; supprimer ou fusionner.
- `assets/gifs/eye.gif` pèse 5 869 752 octets (512 × 365 px, pour un écran 240 × 240) et représente l’essentiel du dépôt suivi ; envisager un asset réduit ou un stockage externe.
- Le README ne comporte pas de licence générale pour le dépôt hôte (seule la licence MIT de `firmware/NiceMCU/buddy/` est fournie) ; clarifier avant redistribution.
- L’arborescence `README.md:340-377` ne mentionne pas les nouveaux modules NiceMCU (`navigation`, `network_service`, `opencode`, `clock_weather`, `weather_art`, `crypto_*`, `candles`, `buddy/`, etc.), et les passages sur le filtrage NiceMCU (`README.md:379,415`) omitent `weather.cpp` ; `docs/README.md` ne référence pas les rapports d’audit/phase.
- Les versions firmware sont dispersées et incohérentes (`BuddyState.h` : `0.1.0`, `ProtocolParser.h` : `0.2.1`, `BridgeLink.cpp` : `1.4.0` pour le `hello`) ; centraliser la constante si le protocole expose une version.
- `sessionsSupported()`, `encodeInteraction()` et `fatalVersion()` sont présents dans le parseur mais non câblés dans l’interface actuelle ; à documenter comme fonctionnalité en attente ou à retirer.
- L’aperçu horloge (`docs/ui-preview/clock-weather.png`) affiche `HH:MM` en grand puis les secondes sans second deux-points, alors que `README.md:491` annonce `--:--:--` ; soit corriger la mise en page, soit corriger la phrase.

## Priorités recommandées avant fusion

1. **Corriger F01 et F04** avec tests de non-régression (liste crypto saturée ; timeout Buddy et remise à zéro du modèle).
2. **Mettre la documentation à jour** en un seul point de vérité : logs de production désactivés sur NiceMCU, drapeau de démarrage, nombre de suites, tailles mesurées, état réel des validations ; fusionner les deux exemples de configuration.
3. **Refaire le budget mémoire/flash** et exécuter la recette matérielle restante : protocole deux heures, perte Wi-Fi, retrait microSD, tactile, scintillement, météo/NTP/GIF LOLIN, liaison CH340 réelle avec le bridge.
4. **Ajouter une CI** builds + tests natifs, committer le rapport de diagnostic ouvert, décider du sort de `eye.gif` et de la licence.
5. **Durcissements faciles** : plafonner la taille de `/config.json`, nettoyer les chaînes affichées, centraliser la version firmware.

## Limites de cet audit

- Aucun téléversement ni test sur carte réelle : les impressions, le tactile, la SD, le Wi-Fi, TLS en conditions réelles et le timage/ordonnancement n’ont pas été observés.
- Aucun appel réel à CoinGecko, Open-Meteo ou au bridge OpenCode-Buddy ; les tests et sondes sont locaux.
- Les tests ASan/UBSan ont été exécutés sur les modules compilables sur ordinateur ; les modules matériels et l’ordonnanceur FreeRTOS ne sont pas couverts par ces sanitizers.
- Le rapport se fonde sur la révision `36036c9` et l’état de travail constaté le 21 décembre 2026.
