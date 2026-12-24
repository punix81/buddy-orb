# Buddy Orb — compagnon d’affichage ESP32

Buddy Orb est un afficheur **autonome** pour deux cibles :

- **LOLIN S2 Mini (ESP32-S2)** avec écran rond GC9A01 de 240 × 240 pixels : cible historique, cycle GIF → crypto → météo → horloge.
- **NiceMCU-32S-DEV_2.8IPS (ESP32-D0WD-V3)** avec écran ST7789 240 × 320 en paysage 320 × 240, tactile capacitif CST816D et lecteur microSD intégré : cible de la console crypto de bureau. Elle propose **OpenCode Buddy**, **Clock & Weather**, un **tableau de bord crypto** (total CHF + cartes tactiles BTC/ETH) et une **page de diagnostic matériel** (écran, quatre coins tactiles, microSD et `/config.json`). Par défaut, elle démarre sur le tableau de bord ; le bouton `DASH` ouvre le tableau de bord et `DIAG` revient au diagnostic.

Le firmware lit les GIF d’une microSD et peut afficher les cours crypto, la météo et l’heure locale sur la cible LOLIN. Aucun bridge, plugin OpenCode ou ordinateur n’est nécessaire après le téléversement. Le tableau de bord NiceMCU ne se connecte au Wi-Fi qu’avec une configuration valide et n’affiche jamais les identifiants Wi-Fi.

**Cible LOLIN — cycle :** GIF (5 lectures par défaut) → cartes crypto dans l’ordre de la configuration → météo → cadran horaire → GIF suivant. Seules les fenêtres activées s’affichent. Le bouton tactile passe au GIF suivant, sans terminer le reste du cycle. Sans configuration Wi-Fi valide, les GIF restent utilisables.

## Démarrage rapide

1. **LOLIN S2 Mini :** câblez l’écran, le lecteur et le bouton selon le [tableau des connexions](#connexions), carte débranchée. **NiceMCU :** utilisez la carte intégrée, sans câblage externe.
2. Préparez une microSD en FAT32. Pour la LOLIN, copiez au moins un GIF **240 × 240 px** à sa racine. Pour la NiceMCU, copiez [`config.example.json`](config.example.json) ou la variante minimale [`config.exemple.json`](config.exemple.json) sous le nom `config.json` à la racine ; renseignez `quantites.bitcoin` et `quantites.ethereum` pour le tableau de bord.
3. Téléversez l’environnement correspondant avec [PlatformIO](#compilation-et-téléversement-avec-platformio), méthode de référence. La LOLIN peut aussi être ouverte dans [Arduino IDE](#installation-avec-arduino-ide).
4. Ouvrez le moniteur série à **115200 bauds**. Sur la LOLIN, vérifiez que la carte SD est détectée et qu’un GIF est chargé. Sur la NiceMCU, touchez `DIAG` et vérifiez les quatre coins tactiles et le montage de la microSD (voir [Diagnostic matériel NiceMCU](#diagnostic-matériel-nicemcu)), puis touchez `DASH` pour ouvrir le tableau de bord.

## Matériel nécessaire

### Cible historique LOLIN S2 Mini

- 1 LOLIN S2 Mini (ESP32-S2), carte cible historique du dépôt
- 1 écran rond TFT GC9A01 240 × 240 pixels
- 1 module lecteur de carte microSD SPI
- 1 module bouton tactile capacitif TTP223
- 1 carte microSD formatée en FAT32
- Fils Dupont
- Alimentation USB ou alimentation 5 V adaptée à la carte ESP32-S2

### Cible NiceMCU-32S-DEV_2.8IPS

- 1 carte NiceMCU-32S-DEV_2.8IPS (ESP32-D0WD-V3, ST7789 240 × 320, CST816D, lecteur microSD intégré)
- 1 carte microSD formatée en FAT32
- 1 câble USB adapté à la carte

Aucun écran, tactile ou lecteur externe n’est nécessaire sur cette cible : ils sont intégrés à la carte.

## Connexions

### Cible LOLIN S2 Mini (historique)

Le code utilise un bus SPI matériel partagé entre l’écran et la carte SD.

| Signal | Broche ESP32-S2 | Périphérique |
|---|---:|---|
| MOSI | GPIO 11 | TFT + microSD |
| SCLK | GPIO 12 | TFT + microSD |
| MISO | GPIO 13 | microSD |
| TFT DC | GPIO 9 | écran GC9A01 |
| TFT RST | GPIO 8 | écran GC9A01 |
| TFT CS | GPIO 10 | écran GC9A01 |
| SD CS | GPIO 34 | module microSD |
| Bouton tactile OUT | GPIO 6 | module TTP223 |

Notes importantes :

- Reliez les masses de la carte, de l’écran, du lecteur microSD et du TTP223.
- Sur l’écran SPI, `SDA/DIN` est souvent le nom de `MOSI` et `SCL/CLK` celui de `SCLK` ; ce ne sont pas ici des connexions I²C. `MISO` est nécessaire au lecteur microSD, pas à un écran dépourvu de sortie de données.
- Chaque périphérique doit avoir son propre `CS`.
- Le module TTP223 est alimenté en `3,3 V` : `VCC` → `3,3 V`, `GND` → `GND`, `OUT` → `GPIO 6`.
- Les GPIO de l’ESP32-S2 sont en logique **3,3 V**. Vérifiez l’alimentation requise par chacun de vos modules ; ne reliez pas de signal 5 V à un GPIO.
- Si votre module microSD ne fonctionne pas sur GPIO 34, choisissez une autre broche libre et modifiez `SD_CS` dans `firmware/BuddyOrb/settings.h`.

### Cible NiceMCU-32S-DEV_2.8IPS

Brochage repris du dépôt officiel (`platformio.ini` et `include/nicemcu/board_config.h`) et du schéma officiel **V2.0** (`docs/NiceMCU-32S-2.8IPS_原理图V2.0.pdf`) :

| Signal | GPIO | Périphérique |
|---|---:|---|
| Écran MOSI | 13 | ST7789 |
| Écran SCLK | 14 | ST7789 |
| Écran CS | 15 | ST7789 |
| Écran DC | 12 | ST7789 |
| Reset partagé | 2 | ST7789 + CST816D |
| Rétroéclairage | 25 | ST7789, actif haut |
| Tactile SDA | 33 | CST816D |
| Tactile SCL | 32 | CST816D |
| Tactile IRQ | 36 | CST816D |
| SD CLK | 18 | microSD |
| SD MISO | 19 | microSD |
| SD MOSI | 23 | microSD |
| SD CS, connecteur TF intégré | 5 | microSD, schéma V2.0 |
| SD CS, connecteur SPI externe | 27 | connecteur 1,25 mm, manuel V2.0 |

Notes importantes :

- L’écran et la microSD ont **deux bus SPI distincts** : VSPI (MOSI 13, SCLK 14) pour l’écran, HSPI (MOSI 23, MISO 19, SCLK 18) pour la carte SD. Ne les réunissez pas.
- Le reset GPIO 2 est commun à l’écran et au tactile. Le firmware le pulse une fois avant d’initialiser les deux périphériques.
- Le rétroéclairage GPIO 25 est actif haut ; il est piloté en tout-ou-rien par `displaySetBacklight()`.
- Le tactile CST816D est à l’adresse I²C `0x15`. Il renvoie des coordonnées natives en portrait 240 × 320 ; le firmware les transforme pour le paysage 320 × 240.
- **CS microSD :** le schéma V2.0 câble le connecteur TF intégré sur **IO 5** (CD/DAT3) ; il montre aussi **IO 27** en CS du connecteur SPI externe 1,25 mm, tandis que le manuel V2.0 liste IO 27/18/19/23 pour le bloc SPI. Le firmware essaie IO 5 puis IO 27 et affiche la broche qui a monté la carte. La détection d’insertion (CD, broche 9) n’est pas câblée : seul `SD.begin()` fait foi.
- Les GPIO de l’ESP32 sont en logique **3,3 V**. Ne reliez pas de signal 5 V à un GPIO.

## Bibliothèques Arduino

Pour Arduino IDE, installez les mêmes versions que celles de [`platformio.ini`](platformio.ini) :

| Bibliothèque | Version de référence |
|---|---:|
| Adafruit GFX Library | 2.0.1 |
| Adafruit GC9A01A | 1.2.0 |
| Adafruit BusIO | 1.17.4 |
| AnimatedGIF (Larry Bank) | 2.2.3 |
| ArduinoJson (Benoît Blanchon) | 7.4.3 |

`SPI`, `SD`, `WiFi`, `WiFiClientSecure` et `HTTPClient` sont fournis par le cœur Arduino ESP32.

Pour la cible NiceMCU, les dépendances sont séparées dans `platformio.ini` :

| Bibliothèque | Version de référence | Usage |
|---|---:|---|
| Adafruit GFX Library | 2.0.1 | primitives graphiques |
| Adafruit ST7735 and ST7789 Library | 1.12.0 | pilote ST7789 |
| Adafruit BusIO | 1.17.4 | bus SPI de la bibliothèque Adafruit |
| ArduinoJson | 7.4.3 | lecture de `/config.json` |

Le pilote CST816D est local (`firmware/NiceMCU/touch.cpp`) et utilise `Wire` ; aucune bibliothèque tactile externe n’est nécessaire. La cible NiceMCU compile `crypto.cpp` et `network.cpp` pour CoinGecko/Wi-Fi, mais ni GC9A01A ni AnimatedGIF.

## Préparation de la carte microSD

1. Formater la carte microSD en `FAT32`.
2. Copier un ou plusieurs fichiers GIF à la racine de la carte.
3. Garder l’extension `.gif` (majuscules acceptées) et utiliser des noms courts :

```text
/eye.gif
/eye_angry.gif
/eye_sleepy.gif
```

Au démarrage, le sketch retient jusqu’à **32 GIF** éligibles à la racine, puis trie cette sélection par nom. Il commence au premier fichier lisible. Après le dernier, il revient au premier.

Recommandations pour chaque GIF :

- taille idéale : `240 × 240 px` ;
- format : GIF animé ;
- éviter les fichiers trop lourds pour garder une lecture fluide ;
- les GIF plus petits sont centrés ; les GIF plus grands sont **recadrés, pas redimensionnés** ;
- le [GIF d’exemple](assets/gifs/eye.gif) fait **512 × 365 px** : redimensionnez-le avant de le copier si vous voulez voir l’animation entière ;
- le nom ne doit pas dépasser **62 octets**, extension comprise. Les dossiers et les noms commençant par `.` ou `_` sont ignorés.

## Installation avec Arduino IDE

1. Dans Arduino IDE, installez le cœur **esp32 by Espressif Systems**. La cible LOLIN de référence utilise Arduino ESP32 **2.0.14** ; le dépôt ne garantit pas les autres versions.
2. Ouvrez [`firmware/BuddyOrb/BuddyOrb.ino`](firmware/BuddyOrb/BuddyOrb.ino), en gardant tous les fichiers du dossier ensemble. Installez les [bibliothèques](#bibliothèques-arduino) ci-dessus.
3. Choisissez **LOLIN S2 Mini**, vérifiez **USB CDC On Boot → Enabled** pour la console USB, puis sélectionnez le port de la carte et téléversez.
4. Ouvrez le moniteur série à **115200 bauds**. Sous Windows, rechoisissez le port `COM` si son numéro change après le redémarrage.

La cible **NiceMCU** se compile avec PlatformIO uniquement : elle utilise un second cœur Arduino ESP32 (2.0.17 via `espressif32@7.0.1`) et un point d’entrée distinct. Le sketch `firmware/BuddyOrb/BuddyOrb.ino` reste celui de la LOLIN.

## Configuration principale

Les broches et les valeurs par défaut sont regroupées dans `firmware/BuddyOrb/settings.h`. Les paramètres utilisateur restent lus depuis `/config.json` sur la carte SD.

```cpp
#define SPI_MOSI 11
#define SPI_SCLK 12
#define SPI_MISO 13

#define TFT_DC   9
#define TFT_RST  8
#define TFT_CS  10

#define SD_CS 34

#define TOUCH_PIN 6
#define TOUCH_ACTIVE_LEVEL TOUCH_ACTIVE_HIGH

const uint32_t TFT_FREQUENCY = 40000000;
const uint32_t SD_FREQUENCY  = 10000000;

const uint16_t GIF_RESTART_DELAY_MS = 10;
const uint8_t GIF_LOOPS_PER_FILE = 5;
const uint16_t TOUCH_DEBOUNCE_MS = 60;
const uint32_t METEO_DUREE_MS = 30000;
const uint32_t HEURE_DUREE_MS = 10000;
const uint32_t CRYPTO_DUREE_MS = 30000;
const uint32_t CRYPTO_REFRESH_MS = 60000;
```

Si vous utilisez d’autres broches, modifiez ces valeurs avant le téléversement.

`GIF_RESTART_DELAY_MS` contrôle la petite pause entre la dernière image du GIF et son redémarrage. La valeur `10` garde une boucle quasiment continue.

`GIF_LOOPS_PER_FILE` est la valeur par défaut du nombre de lectures complètes d’un GIF avant le passage automatique au suivant. Elle est remplacée par le paramètre `animetedGif` de `/config.json` (`5` par défaut).

`METEO_DUREE_MS` est la valeur par défaut de la durée d’affichage de la météo entre deux GIF (`30000 ms`, soit 30 secondes). Elle est remplacée par le paramètre `displayMeteo` de `/config.json`.

`CRYPTO_DUREE_MS` est la valeur par défaut de la durée d’affichage d’une fenêtre crypto (`30000 ms`, soit 30 secondes). Elle est remplacée, pour chaque cryptomonnaie, par le paramètre `display` de `/config.json`.

`CRYPTO_REFRESH_MS` fixe le délai minimal entre deux requêtes groupées CoinGecko (`60000 ms`, soit une minute). La première fenêtre active déclenche une requête pour toutes les cryptos ; les fenêtres suivantes partagent le résultat, même avec `display: 10`. Les appels reprennent lorsque ce délai est écoulé et qu’une fenêtre crypto est affichée.

## Défilement des GIF

Chaque GIF est joué entièrement le nombre de fois défini par `animetedGif` dans `/config.json` (`5` par défaut) avant que le sketch ne passe automatiquement au suivant. Après le dernier fichier, la liste reprend au premier.

Un appui tactile interrompt le cycle et remet le compteur à zéro au passage au GIF suivant. Une requête réseau en cours peut retarder le changement.

## Cryptomonnaies : fenêtres configurables

Les cours sont récupérés auprès de **CoinGecko** (gratuit, sans clé) et affichés **entre les GIF et la météo** : après les lectures d’un GIF, une fenêtre s’affiche pour chaque cryptomonnaie du tableau `cryptos` de `/config.json`, dans l’ordre du tableau, puis la météo et le cadran horaire si activés, avant le GIF suivant. Jusqu’à **10 cryptomonnaies** peuvent être configurées.

- prix en **CHF** (grand format) et en **USD** (secondaire), avec 2 décimales à partir de 1 et 4 à 8 décimales pour les petits cours ;
- variation sur **24 h** (vert si positive, rouge si négative) ;
- interface cyberpunk : anneaux cyan/magenta, emblème de la crypto et chiffres à contours nets ;
- âge du **cours chez CoinGecko** (`COURS … S/MIN`), calculé avec `last_updated_at`, et actualisation groupée au plus une fois par minute pendant les fenêtres crypto ;
- statut `CACHE` après une erreur réseau/API, `RETARD` au-delà de 2 minutes, et `COURS INDISPONIBLE` si aucun cours valide de moins de 15 minutes n’est disponible ;
- variation `24H --` si CoinGecko ne fournit pas de variation, sans inventer un taux nul.

Chaque entrée possède un identifiant CoinGecko (`id`) obligatoire ; `nom`, `symbole`, `couleur` et `display` sont optionnels. Pour les cryptos courantes (Bitcoin, Ethereum, Solana, Cardano, Dogecoin, XRP, Litecoin, Polkadot, Chainlink, BNB, Tether, TRON), le nom, le symbole et la couleur sont fournis automatiquement. Les durées d’affichage se règlent avec `display` (secondes, `30` par défaut, `0` désactive la fenêtre correspondante).

La requête utilise **HTTPS** avec validation des racines Let’s Encrypt (ISRG Root X1/X2) et une synchronisation NTP de l’heure, nécessaire à la vérification du certificat. Aucune donnée personnelle n’est envoyée. La requête `/simple/price` regroupe les identifiants des fenêtres actives, avec `include_last_updated_at=true` et `precision=full`. Les prix non numériques, nuls, négatifs ou datés de plus de 15 minutes sont rejetés. Après une erreur, les cours précédents restent affichables jusqu’à cette limite, avec leur âge réel. Le délai de nouvel essai est de 30 secondes, puis 10 minutes après 3 échecs consécutifs. Une réponse HTTP 429 impose un délai partagé selon `Retry-After` (minimum 1 minute ; 10 minutes si absent).

Il s’agit d’une interrogation périodique de l’API, dont les réponses sont elles-mêmes mises en cache par CoinGecko, pas d’un flux boursier instantané. [Documentation CoinGecko : fraîcheur des cours](https://support.coingecko.com/articles/7785031254-how-can-i-determine-if-the-pricing-data-for-the-coin-is-outdated-or-stale). La configuration existante, y compris `ripple` pour XRP et `cardano` pour ADA, reste compatible.

## Météo et WiFi

La météo est récupérée auprès d’**Open-Meteo** (sans clé) et affichée après les fenêtres crypto, avant le cadran horaire. La durée d’affichage et le nombre de lectures par GIF sont configurables dans `/config.json` (`30 s` et `5` lectures par défaut). Un appui tactile écourte l’affichage et passe au GIF suivant.

### Fichier `/config.json`

Le WiFi, la localisation et le rythme de défilement sont lus au démarrage depuis un fichier `config.json` placé **à la racine de la carte microSD** :

```json
{
  "wifi_ssid": "MonReseauWiFi",
  "wifi_password": "MonMotDePasse",
  "latitude": 46.9480,
  "longitude": 7.4474,
  "lieu": "Berne",
  "animetedGif": 5,
  "displayMeteo": 30,
  "displayHeure": 10,
  "quantites": {
    "bitcoin": 0.25,
    "ethereum": 2.0
  },
  "cryptos": [
    { "id": "bitcoin", "display": 30 },
    { "id": "ethereum", "display": 30 },
    {
      "id": "solana",
      "nom": "SOLANA",
      "symbole": "S",
      "couleur": "#14F195",
      "display": 20
    }
  ]
}
```

- `wifi_ssid` / `wifi_password` : réseau WiFi **2,4 GHz** (l’ESP32-S2 ne gère pas le 5 GHz).
- `latitude` / `longitude` : coordonnées du lieu (entre -90 et 90 / -180 et 180).
- `lieu` : texte affiché en haut de l’écran (23 octets maximum ; gardez un libellé court).
- `animetedGif` : nombre de lectures complètes d’un GIF avant de passer au suivant (`1` à `255`, défaut `5`). L’alias `animatedGif` est aussi accepté.
- `displayMeteo` : durée d’affichage de la météo en secondes (`0` à `3600`, défaut `30`). `0` désactive l’affichage de la météo.
- `displayHeure` : durée du cadran horaire après la météo, en secondes (`0` à `3600`, défaut `10`). `0` désactive ce cadran. Cette option est indépendante de `displayMeteo`.
- `quantites` (cible NiceMCU, optionnel) : objet `{ "bitcoin": nombre, "ethereum": nombre }` donnant les quantités détenues, en unités de chaque crypto. Les valeurs doivent être finies et positives ou nulles ; une valeur absente ou invalide laisse la quantité inconnue et le tableau de bord affiche **« Portefeuille a configurer »**. Les autres clés sont ignorées. Le tableau de bord ajoute automatiquement BTC et ETH à la requête CoinGecko s’ils ne figurent pas dans `cryptos`.
- `cryptos` : tableau des cryptomonnaies à afficher, dans l’ordre du tableau, **10 entrées maximum**. Chaque entrée accepte les clés suivantes :
  - `id` (**obligatoire**) : identifiant CoinGecko en minuscules, chiffres et tirets (`bitcoin`, `ethereum`, `avalanche-2`, `usd-coin`, etc.) ;
  - `nom` (optionnel) : nom affiché en haut de l’écran (19 caractères maximum) ;
  - `symbole` (optionnel) : 1 à 3 caractères affichés dans l’emblème à anneaux néon ;
  - `couleur` (optionnel) : couleur au format `#RRGGBB` (ou `0xRRGGBB`) ;
  - `display` (optionnel) : durée d’affichage en secondes (`0` à `3600`, défaut `30`). `0` désactive la fenêtre de cette crypto.
  - Sans `nom`, `symbole` ni `couleur`, des valeurs par défaut sont déduites de l’identifiant (table de cryptos courantes ou initiale du nom).
  - Forme courte acceptée : `"cryptos": ["bitcoin", "ethereum", "solana"]` (durée `30` s par défaut pour chaque crypto). Les deux formes peuvent être mélangées dans le tableau.
- Si `cryptos` est absent, les clés historiques `displayBitcoin` et `displayEthereum` restent acceptées et produisent les deux fenêtres Bitcoin puis Ethereum. Un tableau `cryptos` vide désactive toutes les fenêtres crypto.

Copiez le [modèle `config.example.json`](config.example.json) sous le nom `config.json` à la racine de la microSD. Le modèle contient des exemples, pas les valeurs par défaut du firmware. Pour une configuration minimale du tableau de bord (BTC/ETH + quantités), utilisez [`config.exemple.json`](config.exemple.json), qui se copie également sous le nom `config.json`. N’ajoutez jamais votre fichier `config.json`, votre mot de passe ou les coordonnées précises de votre domicile au dépôt.

Si `config.json` est absent ou invalide au démarrage, les GIF continuent sans fenêtres d’information. Les coordonnées doivent être deux nombres valides dans les plages indiquées ; des coordonnées hors limites font rejeter le fichier. Les durées numériques hors limites, elles, sont ramenées dans leur plage. Pour un affichage sans réseau, laissez `wifi_ssid` vide ou n’installez pas de `config.json`.

### Affichage

- températures en degrés Celsius ;
- condition météo (ciel dégagé, pluie, neige, orage, etc.) avec une icône vectorielle au trait néon ;
- ressenti ;
- nom du lieu et âge du relevé.

Les fenêtres crypto et météo partagent un habillage de viseur circulaire : fond bleu nuit, anneaux segmentés cyan/magenta et repères périphériques. Les noms et les valeurs longues utilisent automatiquement une police plus petite. Le rendu utilise les primitives Adafruit GFX et les polices fournies avec cette bibliothèque, sans image à charger sur la SD ni framebuffer supplémentaire sur l’ESP32.

![Aperçu des fenêtres crypto et météo cyberpunk, avec données fictives](docs/ui-preview/apercu.png)

L’aperçu est produit à partir des fonctions de dessin du sketch, en 240 × 240 pixels. Les données illustrées sont fictives. Pour le régénérer sur ordinateur avec `g++`, Python, Pillow et une copie de la bibliothèque Adafruit GFX :

```bash
python3 tools/ui-preview/preview.py /chemin/vers/Adafruit-GFX-Library
```

Après `pio run`, le script trouve automatiquement ArduinoJson dans `.pio/libdeps/`. L’option `--arduinojson /chemin/vers/ArduinoJson` permet d’utiliser une copie locale. Le script produit aussi les variantes météo et des cas de textes longs dans `docs/ui-preview/`.

La météo est mise en cache 10 minutes : si plusieurs GIF s’enchaînent rapidement, l’API n’est pas appelée à chaque transition. Le dernier relevé reste utilisable jusqu’à 1 heure.

Notes :

- l’ESP32-S2 se connecte en WiFi station au démarrage, en arrière-plan : le premier GIF démarre sans attendre le réseau ;
- le firmware transmet les **coordonnées configurées** à Open-Meteo en **HTTPS avec validation TLS après synchronisation NTP**, pour la météo et le fuseau du cadran, même si la fenêtre météo est désactivée mais que le cadran utilise le réseau. Des coordonnées approximatives de votre ville suffisent en général ;
- le mot de passe Wi-Fi reste en clair dans `config.json` sur la microSD. Ne partagez pas ce fichier ni la carte s’ils contiennent vos identifiants.

## Cadran horaire local

Après la météo, un cadran cyberpunk affiche les aiguilles des heures, minutes et secondes, l’heure numérique au format 24 h, la date en français et le décalage UTC. Le lieu provient de `lieu` dans `/config.json`.

![Cadran horaire cyberpunk, exemple fictif](docs/ui-preview/horloge.png)

Aucun nouveau paramètre de localisation n’est nécessaire : `latitude` et `longitude` servent à résoudre le fuseau via `timezone=auto` d’[Open-Meteo](https://open-meteo.com/en/docs). Avec les coordonnées de l’exemple, le fuseau renvoyé est `Europe/Zurich`. L’horloge système est synchronisée en UTC par NTP ; les règles du fuseau sont appliquées à la conversion d’affichage, sans modifier les timestamps utilisés pour CoinGecko.

La durée se règle avec `"displayHeure": 10`. Les configurations existantes sans cette clé activent automatiquement le cadran pendant 10 secondes. `0` le désactive. Un appui tactile écourte son affichage. Le cadran fonctionne aussi avec `displayMeteo: 0` ou une liste `cryptos` vide.

Les règles POSIX intégrées dans `firmware/BuddyOrb/timezone_rules.h` proviennent de la base IANA **2026f**, dans le domaine public. Elles permettent notamment de passer automatiquement entre CET et CEST, même hors connexion après la première résolution du fuseau. Le fuseau est revalidé toutes les 10 minutes lorsqu’une fenêtre météo ou horaire est présentée. Certaines exceptions politiques/calendaires ne s’expriment pas en POSIX : si la règle locale ne correspond pas au décalage courant de l’API, ce décalage est utilisé temporairement, avec une validité maximale d’une heure. Une absence d’heure NTP ou de fuseau fiable affiche un état d’attente, sans supposer un décalage à partir de la seule longitude.

Pour régénérer la table à partir d’un système Linux disposant de `tzdata` :

```bash
python3 tools/timezones/generate.py /usr/share/zoneinfo
```

Le cadran continue de compter les secondes entre les synchronisations ; aucune requête réseau n’est envoyée à chaque seconde. Seules les aiguilles et les chiffres sont redessinés pendant son affichage.

## Bouton tactile TTP223 (cible LOLIN)

Le module TTP223 délivre un niveau `HIGH` tant que le pad est touché. Chaque appui confirmé passe au GIF suivant de la liste alphabétique ; après le dernier fichier, la sélection revient au premier.

- `TOUCH_PIN` : broche du signal `OUT` du module (`6` par défaut).
- `TOUCH_ACTIVE_LEVEL` : `TOUCH_ACTIVE_HIGH` par défaut. Utiliser `TOUCH_ACTIVE_LOW` si le module est configuré en sortie active basse.
- `TOUCH_DEBOUNCE_MS` : anti-rebond, `60 ms` par défaut.
- Le bouton est surveillé pendant les délais entre les images et l’affichage des cartes. Une connexion ou une requête réseau en cours peut cependant retarder la réaction.

Câblage du module :

```text
TTP223 VCC -> 3,3 V
TTP223 GND -> GND
TTP223 OUT -> GPIO 6
```

Les GIF illisibles sont ignorés : le sketch essaie automatiquement le fichier suivant.

## Architecture du dépôt

```text
BuddyOrb/
├── firmware/BuddyOrb/         # cible LOLIN S2 Mini
│   ├── BuddyOrb.ino          # démarrage matériel et boucle Arduino
│   ├── settings.h           # broches, limites et valeurs par défaut
│   ├── models.h             # structures de données sans dépendance matérielle
│   ├── state.h / state.cpp  # état partagé des fenêtres
│   ├── app.h                # interfaces entre les modules
│   ├── logic.h / logic.cpp  # cours, fuseaux, temporisations et anti-rebond
│   ├── config_logic.cpp     # validation atomique du JSON et compatibilité
│   ├── configuration.cpp    # lecture de config.json depuis la SD
│   ├── render.cpp           # dessin des écrans GC9A01
│   ├── gif_player.cpp       # fichiers SD, décodage et défilement
│   ├── input.cpp            # bouton tactile
│   ├── network.cpp          # WiFi et synchronisation NTP
│   ├── weather.cpp          # cache et requêtes météo/fuseau partagés
│   ├── crypto.cpp           # requêtes groupées CoinGecko et transitions
│   ├── clock.cpp            # affichage périodique de l’horloge
│   ├── certificates.h       # racines TLS CoinGecko
│   └── timezone_rules.h     # table IANA vers POSIX générée
├── firmware/NiceMCU/          # cible NiceMCU-32S-DEV_2.8IPS
│   ├── main.cpp              # entrée et bascule diagnostic / tableau de bord
│   ├── board_config.h        # brochage, rotation, transformation tactile
│   ├── display.h/.cpp        # ST7789 paysage et rétroéclairage
│   ├── touch.h/.cpp          # pilote CST816D et mapping portrait → paysage
│   ├── storage.h/.cpp        # montage microSD et lecture de /config.json
│   ├── diagnostic.h/.cpp     # page de diagnostic 320 × 240
│   └── dashboard.h/.cpp      # total CHF, cartes BTC/ETH, tâche réseau
├── firmware/lolin_entry.cpp   # entrée PlatformIO de la LOLIN (inclut le .ino)
├── assets/gifs/             # animations à copier à la racine de la SD
├── docs/ui-preview/         # aperçus avec données fictives
├── tests/native/            # tests compilés contre les vrais modules
├── tools/                   # rendu sur ordinateur et génération des fuseaux
├── platformio.ini           # environnements lolin_s2_mini et nicemcu-32s-dev
└── config.example.json      # modèle à copier sur la SD
```

La cible NiceMCU réutilise la logique pure de `firmware/BuddyOrb` (`logic.cpp`, `config_logic.cpp`, `state.cpp`) et les requêtes CoinGecko (`crypto.cpp`, `network.cpp`). Les modules matériels de la LOLIN (GC9A01, TTP223, AnimatedGIF, `render.cpp`, `input.cpp`, `gif_player.cpp`) ne sont pas compilés dans son environnement, et inversement. Le fichier `firmware/lolin_entry.cpp` permet à PlatformIO de compiler le sketch `.ino` historique sans le dupliquer dans l’IDE Arduino.

Les fonctions de validation, de calcul et d’anti-rebond n’accèdent pas au matériel. Les tests les compilent directement, ainsi que les modules de transition de l’horloge et du lecteur GIF avec des périphériques simulés. Le générateur d’aperçus utilise le même `render.cpp` que l’ESP32.

Le fichier `/config.json` sur la carte SD et les GIF existants restent compatibles. Les alias `animetedGif`/`animatedGif` et les anciennes clés `displayBitcoin`/`displayEthereum` sont conservés. Les coordonnées doivent être des nombres finis ; une configuration invalide ne remplace pas partiellement l’état courant. Les identifiants crypto invalides et les doublons sont ignorés. Les noms de GIF sont limités à 62 octets pour réserver la place du `/` initial dans le chemin.

L’anti-rebond exige maintenant un signal stable pendant 60 ms. Un appui pendant une fenêtre d’information interrompt toute la séquence restante et passe au GIF suivant. Un premier GIF illisible est ignoré au démarrage et une erreur de décodage fait passer au fichier suivant. Après une absence d’animation lisible, un appui tactile relance le scan de la SD. La météo et le fuseau partagent un délai de nouvel essai de 30 secondes, porté à 10 minutes après trois échecs réels, sans cacher un relevé encore valable.

## Compilation et téléversement avec PlatformIO

```bash
# Compiler les deux cibles
pio run -e lolin_s2_mini
pio run -e nicemcu-32s-dev

# Ports disponibles
pio device list

# Téléverser la LOLIN S2 Mini (exemple)
pio run -e lolin_s2_mini -t upload --upload-port /dev/ttyACM0

# Téléverser la NiceMCU (exemple, port USB série de la carte)
pio run -e nicemcu-32s-dev -t upload --upload-port /dev/ttyUSB0

# Moniteur série à 115200 bauds
pio device monitor -e lolin_s2_mini --port /dev/ttyACM0
pio device monitor -e nicemcu-32s-dev --port /dev/ttyUSB0
```

Les deux environnements sont volontairement séparés :

| Environnement | Carte | PlatformIO | Arduino ESP32 | Rôle |
|---|---|---|---:|---|
| `lolin_s2_mini` | LOLIN S2 Mini (ESP32-S2) | `espressif32@6.5.0` | 2.0.14 | cible historique, cycle GIF/crypto/météo/horloge |
| `nicemcu-32s-dev` | NiceMCU-32S-DEV_2.8IPS (ESP32) | `espressif32@7.0.1` | 2.0.17 | diagnostic + tableau de bord crypto paysage 320 × 240 |

La version PlatformIO/Arduino de la NiceMCU reprend le profil du dépôt officiel (`platform = espressif32 @ 7.0.1`, `board = esp32dev`, `monitor_rts = 0`, `monitor_dtr = 0`). La LOLIN conserve son profil `espressif32@6.5.0` et Arduino 2.0.14. `build_src_filter` garantit que chaque environnement ne compile que ses sources et ses pilotes : la NiceMCU compile ses pilotes ST7789/CST816D/microSD, `logic.cpp`, `config_logic.cpp`, `state.cpp`, `crypto.cpp` et `network.cpp`, mais ni GC9A01A ni AnimatedGIF ; la LOLIN ne compile ni ST7789 ni CST816D.

Tailles mesurées lors de la compilation de référence (sans téléversement) :

| Environnement | RAM | Flash |
|---|---:|---:|
| `lolin_s2_mini` | 87 244 octets / 327 680 (26,6 %) | 991 146 octets / 1 310 720 (75,6 %) |
| `nicemcu-32s-dev` | 69 996 octets / 327 680 (21,4 %) | 1 143 373 octets / 1 310 720 (87,2 %) |

`platformio.ini` fixe les versions du support ESP32 et des bibliothèques utilisées. La première compilation télécharge ces dépendances. Les fichiers de compilation restent dans `.pio/`, ignoré par Git. Remplacez `/dev/ttyACM0` ou `/dev/ttyUSB0` par le port détecté (par exemple `COM9` sous Windows). Aucun mot de passe Wi-Fi n’est compilé dans le firmware et aucun téléversement n’est lancé automatiquement par le build.

## Diagnostic matériel NiceMCU

Touchez `DIAG` pour ouvrir le diagnostic paysage 320 × 240 et `DASH` pour revenir au tableau de bord. La tâche réseau reste active.

### Contenu de l’écran

- en-tête `BUDDY ORB / DIAGNOSTIC NICEMCU 320x240` ;
- quatre cibles tactiles numérotées `1` à `4`, près des quatre coins ;
- barres RVB, rampe de 32 niveaux de gris et trois tailles de police (`FreeSans 9pt`, `12pt`, `18pt`) pour vérifier la lisibilité et les couleurs ;
- état de la microSD (broche CS et fréquence retenues, taille de la carte) ;
- état de `/config.json` : absent, illisible, refusé ou lisible, avec le nombre d’octets ;
- présence du Wi-Fi **sans SSID ni mot de passe** : `WIFI configure (SSID masque)` ou `WIFI non configure` ;
- nombre de cryptomonnaies lues dans la configuration ;
- coordonnées tactiles brutes et transformées : `TOUCH brut > ecran` ;
- boutons `RAZ` (remise à zéro des quatre coins) et `DASH` (ouverture du tableau de bord).

L’état SD et `/config.json` affiché est celui relevé au démarrage. Pour relire un fichier modifié sur la carte, redémarrez la carte.

### Test sur la carte

Les traces texte de ce test sont disponibles avec `BUDDY_MEMORY_DIAG=1`. En production, utilisez la page `DIAG` pour ces contrôles.

1. Insérez une microSD FAT32 contenant un `config.json` valide à la racine (facultatif : le diagnostic fonctionne aussi sans carte).
2. Téléversez l’environnement `nicemcu-32s-dev` avec la commande ci-dessus, puis ouvrez le moniteur série à **115200 bauds**.
3. Vérifiez sur l’écran : les barres RVB, la rampe de gris, les trois tailles de texte et les quatre numéros de coin. L’image doit être droite, en 320 × 240, sans décalage.
4. Touchez successivement les quatre cibles `1`, `2`, `3`, `4`. Chaque cible passe au vert et le moniteur affiche `TOUCH COIN n OK` avec les coordonnées brutes et transformées. Après les quatre : `TACTILE 4/4 OK`.
5. Vérifiez la ligne `SD` : `SD OK CS5 ...` ou `SD OK CS27 ...`. Le firmware essaie CS 5 puis CS 27, à 10 MHz puis 4 MHz.
6. Vérifiez la ligne `CFG` : `CFG OK n octets` si `/config.json` est lisible et valide. Le moniteur indique aussi `WiFi configure (SSID masque)` ou `WiFi non configure` ; aucun identifiant Wi-Fi n’est affiché.
7. Retirez la carte et redémarrez : la page doit afficher `SD ECHEC` et `CFG non verifie`, sans blocage.
8. Si un coin ne réagit pas au bon endroit, relevez la ligne `TOUCH brut > ecran` et ajustez les constantes `kTouchSwapXY`, `kTouchInvertX`, `kTouchInvertY` dans [`firmware/NiceMCU/board_config.h`](firmware/NiceMCU/board_config.h), puis recompilez. Si l’image est à l’envers, passez `kDisplayRotation` de `1` à `3` et utilisez `kTouchSwapXY=true`, `kTouchInvertX=false`, `kTouchInvertY=true` ; si les couleurs sont inversées, passez `kDisplayInvert` à `false`.

La transformation tactile par défaut suit la rotation 90 de LVGL utilisée par l’exemple officiel : `x_ecran = 319 - y_brut`, `y_ecran = x_brut`. Elle est vérifiée par le test des quatre coins ; un build réussi ne valide que la compilation, pas le câblage.

**Critère d’acceptation du portage :** l’écran, les quatre coins tactiles et le montage de la microSD (avec `/config.json` lisible) ont été vérifiés sur la carte. Tant que ces vérifications n’ont pas été faites physiquement, le portage reste « compilé mais non validé matériellement ».

## OpenCode Buddy sur NiceMCU

Depuis le portefeuille, touchez `APPS` puis `OpenCode Buddy`. Le visage suit les douze états du bridge, y compris les demandes d’autorisation et de réponse. Traitez ces demandes dans OpenCode. Le mode calme du bridge suspend les clignements. La liaison reste active dans le portefeuille et le sélecteur. Après six secondes de silence, le visage repasse hors ligne et la carte reprend la négociation.

Fermez le moniteur série avant de lancer le bridge. Dans le dossier `bridge` du dépôt [OpenCode Buddy](https://github.com/punix81/OpenCode-Buddy/tree/c4322ebb3bd832c35093f2058cd4fd88fe7b6bcb/bridge), avec les dépendances installées, indiquez explicitement le port du CH340. Pour essayer les expressions avec des événements simulés, lancez la commande suivante.

```bash
npm run mock -- --scenario all-states --port /dev/ttyUSB0
```

Le pied affiche `USB / SIMULATION`. Arrêtez le scénario avec Ctrl+C. Pour recevoir les événements réels, utilisez le [plugin OpenCode](https://github.com/punix81/OpenCode-Buddy/tree/c4322ebb3bd832c35093f2058cd4fd88fe7b6bcb/plugin) et lancez le bridge depuis le même dossier.

```bash
npm run live -- --port /dev/ttyUSB0
```

La production réserve le port à NDJSON v1 à 115200 bauds. Chaque trame comporte au maximum 2048 octets, saut de ligne compris. Le firmware annonce sa présence toutes les trois secondes en attente de connexion. Le profil [diagnostic mémoire](docs/phase-1-2.md) réserve ce port aux traces et suspend le bridge. L’ouverture du port peut redémarrer la carte.

Le dossier [buddy](firmware/NiceMCU/buddy) reprend le parseur, le modèle d’état et le moteur d’animation de la révision `c4322eb` sous [licence MIT](firmware/NiceMCU/buddy/LICENSE). Le rendu NiceMCU utilise un tampon partagé de 4 200 octets et 16 couleurs indexées par personnage.

### Smart Buddy : modes, métriques et notifications

Le compagnon contextuel ajoute trois modes, mémorisés dans la NVS (`opencode/appMode`) :

- **AUTO** (défaut) : affiche l’application choisie. Une nouvelle activité OpenCode (état actif ou changement de session/focus actif) bascule sur Buddy ; l’application précédente est restaurée 10 s après le retour à `idle` sans session active. Une nouvelle activité annule le retour. Une sélection manuelle d’application annule la bascule automatique pour l’activité en cours.
- **MANUAL** : l’utilisateur garde son application ; les événements importants apparaissent dans un bandeau discret avec un bouton tactile `FERMER`.
- **BUDDY ONLY** : Buddy reste affiché au repos et pendant les activités ; une sélection manuelle reste respectée jusqu’à l’activité suivante.

Le mode se change avec l’en-tête `BUDDY // …` de l’écran Buddy ou le bouton `MODE …` du sélecteur `Applications`. Les notifications couvrent l’autorisation requise, la réponse attendue, l’erreur et la fin de tâche ; leur fermeture est purement locale et n’approuve ni ne répond à rien dans OpenCode. Toute notification s’efface automatiquement dès que son événement disparaît (autorisation ou réponse résolue, erreur ou fin de tâche expirée), ce qui libère la vue sous-jacente sans appui. L’écran Buddy affiche le visage animé, l’état, la durée de la tâche (`elapsedSeconds`), les tokens consommés, les sessions actives, les outils utilisés et l’état de la liaison USB. Les valeurs non reçues restent `--`.

### Multi-Buddy · Phase 3.5

![BYTE, NOVA, SPARK et MINT sur NiceMCU, sessions fictives](docs/multi-buddy/demo.gif)

**BYTE** porte un casque cyan, **NOVA** des lunettes lavande, **SPARK** des oreilles corail et **MINT** une antenne menthe. Les alias S01 à S04 gardent ces identités. Les autres conservent leur attribution pendant la connexion.

La fenêtre du bridge affiche jusqu’à quatre sessions connectées. Le bandeau de 36 px conserve APPS, le mode et DIAG. Il indique aussi les sessions supplémentaires avec `+N`.

- Seul, le compagnon garde les métriques globales, les notifications et les modes AUTO, MANUAL et BUDDY ONLY.
- À deux, chaque colonne affiche le nom, l’alias, le modèle et les tokens en entrée et en sortie.
- À trois ou quatre, chaque cellule de 160 × 102 px privilégie le visage, l’alias et l’état. Le troisième compagnon est centré si la rangée reste libre.

Touchez un compagnon pour retrouver son modèle et ses tokens. La ligne GLOBAL indique les sessions actives, les sessions suivies et le nombre de clients. Le bouton central ramène à la grille. La sélection disparaît si la session se détache ou quitte la fenêtre. Elle ne change jamais le focus du bridge et ne valide aucune autorisation.

#### Fermer le Buddy en quittant OpenCode

Avec le plugin Buddy installé et le bridge lancé, exécutez `opencode --standalone` depuis le dossier de travail dans chaque terminal. Le lanceur [tools/opencode-buddy](tools/opencode-buddy) fournit la même commande et transmet les arguments à OpenCode. Cette option donne à chaque terminal son propre serveur. Avec le service partagé par défaut, quitter l’interface peut laisser le plugin connecté.

Utilisez `/exit` ou quittez avec `Ctrl+C` en suivant la confirmation du terminal. Une simple interruption de tâche conserve le Buddy. Quand le plugin se déconnecte, le bridge détache ses sessions. Une notification s’efface dès que son événement disparaît ou à sa fermeture tactile. Les sessions des autres clients restent affichées, y compris celles au repos. Le plugin peut restaurer les conversations récentes du même dossier au prochain lancement.

Après la dernière fermeture, AUTO revient à l’application précédente si le basculement vers Buddy était automatique. Si vous avez choisi Buddy manuellement ou en mode BUDDY ONLY, [l’écran d’attente](docs/multi-buddy/preview-waiting.png) remplace le dernier visage. Les conversations restent dans l’historique OpenCode.

[Galerie, choix graphiques et simulateur local](docs/multi-buddy/README.md)

## Clock & Weather sur NiceMCU

![Horloge néon et panorama urbain sur NiceMCU, données fictives](docs/ui-preview/clock-weather.png)

Le panorama reste fixe. Seuls les chiffres qui changent et les zones météo modifiées sont redessinés. Après compilation de la cible NiceMCU, lancez `python3 tools/ui-preview/weather.py` avec Pillow et g++ pour reproduire cet aperçu et la [planche des conditions météo](docs/ui-preview/weather-conditions.png).

Touchez `APPS` puis `Clock & Weather` pour afficher le lieu, l’heure locale sur 24 h, la date, le décalage UTC, la température, le ressenti, les conditions et l’âge du relevé. Une alerte crypto interrompt la vue jusqu’à sa fermeture.

La NiceMCU utilise `lieu`, `latitude`, `longitude` et le Wi-Fi de `/config.json`. Les durées `displayMeteo` et `displayHeure` concernent le cycle GIF de la LOLIN. Sur NiceMCU, seules les périodes où l’application est ouverte déclenchent des requêtes HTTPS vers Open-Meteo avec les coordonnées configurées. Une requête déjà lancée peut se terminer après la sortie. Le service réseau réutilise une réponse complète pendant 10 minutes.

L’écran affiche `--:--:--` jusqu’à la synchronisation NTP et la réception d’un fuseau fiable. Hors connexion, l’horloge continue avec les règles locales connues. Un décalage fixe de secours et un relevé météo expirent chacun après une heure.

## Tableau de bord crypto NiceMCU

Le tableau de bord est accessible depuis le diagnostic par le bouton `DASH`. Le bouton `DIAG` du tableau de bord ramène au diagnostic. La cible PlatformIO active `BUDDY_BOOT_DASHBOARD=1`.

Le bouton `APPS` ouvre le sélecteur. Choisissez `Crypto Dashboard`, `OpenCode Buddy` ou `Clock & Weather`. Le bouton `Retour` restaure la vue active. Les mises à jour réseau continuent pendant la navigation. Une alerte reçue dans le sélecteur s’affiche immédiatement et sa fermeture restaure le menu. Pendant la saisie d’un seuil ou le diagnostic, les alertes attendent la sortie de la vue.

### Contenu

- **Portefeuille** : total BTC + ETH en CHF et performance estimée sur 24 h en CHF et en pourcentage, à quantités constantes. Un actif détenu en quantité nulle ne requiert aucun cours. Les valeurs indisponibles sont affichées avec `--`. Pour un portefeuille vide, le total et la variation en CHF valent zéro et le pourcentage est indisponible.
- **Carte tactile BTC** et **carte tactile ETH** : cours CHF et variation 24 h signée, ambre pour BTC et bleu lavande pour ETH. Un appui ouvre une fiche avec les prix CHF/USD et la quantité ; `Retour` revient au tableau de bord.
- **Confidentialité** : l’œil masque ou réaffiche le total, les quantités et les performances du portefeuille. Les valeurs de marché restent visibles. Le réglage est conservé en NVS.
- Pied de page : âge de la dernière mise à jour, mention `En cache` si nécessaire et état réseau **sans SSID ni mot de passe**. Les mises à jour ne réinitialisent pas tout l’écran.
- Si une quantité manque, le pied de page peut afficher **« Portefeuille a configurer »**. Un cours manquant pour un actif détenu rend le total indisponible. Une variation 24 h manquante peut laisser le total visible.
- Les erreurs SD ou de configuration sont prioritaires : carte indisponible, fichier absent/illisible, JSON invalide ou configuration refusée, avec une consigne de correction. La lecture de la SD est contrôlée toutes les 5 secondes dans la tâche réseau ; une requête HTTPS en cours peut retarder ce contrôle. Après correction de la SD ou du fichier, redémarrez pour recharger la configuration.
- Le Wi-Fi affiche une connexion en cours pendant les 15 premières secondes, puis une indisponibilité si la connexion échoue. L’alerte s’efface au rétablissement du lien. Les cours encore disponibles restent affichés en cache.

### Alertes de prix

Dans une fiche BTC ou ETH, touchez `Alertes`, puis `Seuil haut` ou `Seuil bas`. Saisissez une valeur en CHF avec le pavé. La touche `<` efface le dernier caractère. `Enregistrer` active le seuil sélectionné et conserve sa valeur en NVS. `Desactiver` coupe ce seuil en gardant son montant. `Annuler` quitte la fiche de réglage et abandonne les saisies en cours.

Chaque seuil actif prend comme référence le premier nouveau cours valide après le démarrage ou une modification du seuil. La notification apparaît quand un cours plus récent atteint ou franchit le seuil dans le sens choisi. Un cours en cache et les cours successifs du même côté ne déclenchent aucune notification.

### Bougies en CHF

Chaque bougie représente 30 minutes. La mèche relie le plus bas au plus haut, et le corps relie l’ouverture à la clôture. Les cartes montrent jusqu’à 12 heures et les fiches jusqu’à 24 heures. Sur les fiches, B et H donnent les extrêmes de la période et « Fin » indique le temps écoulé depuis la dernière clôture. Le balayage lumineux est décoratif.

Après la mise à jour des prix, la carte interroge séparément les [historiques CoinGecko](https://docs.coingecko.com/reference/coins-id-ohlc) de BTC et ETH environ deux fois par heure. Une série complète comporte 48 clôtures consécutives. La dernière doit dater de 60 minutes au plus à réception. Après erreur ou perte Wi-Fi, chaque graphique conserve sa série avec CACHE et son âge en minutes. Après 60 minutes, CACHE apparaît aussi sans erreur. Au-delà de 120 minutes depuis la dernière clôture, quatre périodes manquent et la carte affiche « Historique indisponible ». Les cours expirent indépendamment après 15 minutes. Le pied indique l'âge du plus ancien cours disponible.

### Chargement et rafraîchissement

- Les quantités sont lues dans `quantites.bitcoin` et `quantites.ethereum` de `/config.json` au démarrage.
- Le tableau de bord complète automatiquement la liste `cryptos` avec BTC et ETH pour la requête CoinGecko.
- Après un rafraîchissement réussi, le prochain appel est espacé de **5 minutes**. En cas d’échec, la logique existante de `crypto.cpp` s’applique : nouvel essai après 30 secondes, puis pause de 10 minutes après trois échecs. Les cours de plus de 15 minutes ne sont plus considérés comme disponibles.
- La requête réseau et le TLS s’exécutent dans une **tâche FreeRTOS séparée** (cœur 0), avec un snapshot transmis par file à l’interface (cœur 1). Un délai réseau ne bloque donc pas le tactile ; l’écran continue d’afficher le dernier snapshot connu.

### Vérifications sur carte

1. Ouvrir `DASH`, attendre le premier cours et vérifier que le total, la variation 24 h et les deux cartes affichent des valeurs cohérentes.
2. Toucher la carte BTC puis `RETOUR`, puis la carte ETH ; la vue détaillée doit s’ouvrir sans retard.
3. Vérifier l’actualisation des prix et du total après un rafraîchissement réussi. L’âge du cours continue à progresser entre deux mises à jour.
4. Couper le Wi-Fi ou retirer la carte. Vérifier le tactile, `DIAG` et l’affichage de `--` quand le total devient indisponible.
5. Vérifier qu’aucun SSID ni mot de passe n’apparaît à l’écran ou dans le moniteur.

## Dépannage

### Message : `Carte SD inaccessible`

- Vérifier le câblage `MOSI`, `MISO`, `SCLK` et `SD_CS`.
- Vérifier que la carte est formatée en FAT32.
- Tester une autre carte microSD.
- Réduire `SD_FREQUENCY` à `4000000` si le module SD est instable.

### Message : `Aucun GIF sur la SD`

- Vérifier qu’au moins un fichier `.gif` est à la racine de la carte microSD.
- Vérifier l’extension réelle du fichier (éviter `eye.gif.gif`, fréquent sous Windows si les extensions sont masquées).
- Le fichier doit se trouver à la racine, pas dans un sous-dossier.

### Le bouton tactile ne change pas de GIF

- Vérifier `VCC`, `GND` et `OUT` du module TTP223 (`OUT` sur `GPIO 6`).
- Vérifier dans le moniteur série que la ligne `Bouton tactile pret sur GPIO6` s’affiche.
- Si le module est configuré en sortie active basse, passer `TOUCH_ACTIVE_LEVEL` à `TOUCH_ACTIVE_LOW`.
- Vérifier qu’au moins deux fichiers `.gif` sont présents sur la carte SD.

### Un GIF n’apparaît pas dans la liste

- L’extension doit être `.gif` (minuscules ou majuscules acceptées).
- Les dossiers et fichiers cachés (`._...`) sont ignorés.
- La liste est limitée à `32` GIF et triée par ordre alphabétique.

### Le GIF ne passe pas au suivant automatiquement

- Vérifier `animetedGif` dans `/config.json` (`5` par défaut).
- Le passage n’a lieu qu’à la fin d’une lecture complète du GIF ; un GIF long peut mettre du temps.
- Un appui sur le bouton tactile force immédiatement le passage au suivant.

### La météo ne s’affiche pas

- Vérifier que `/config.json` est à la racine de la carte microSD, avec `wifi_ssid`, `latitude` et `longitude`.
- Vérifier que le réseau WiFi est en **2,4 GHz** et que le signal porte à l’emplacement du montage.
- Consulter le moniteur série : ligne `Buddy Orb : ...` si la configuration est chargée, `WiFi indisponible` en cas de problème de connexion, puis `Meteo : ...` à réception des données.
- Vérifier que `displayMeteo` est supérieur à `0` dans `/config.json` (`0` désactive l’affichage).
- La météo n’apparaît qu’entre deux GIF, après `animetedGif` lectures d’un GIF.
- Un appui sur le bouton tactile passe au GIF suivant sans attendre la météo.
- Vérifier que `config.json` est un JSON valide (virgules, guillemets, pas de commentaires).
- Si le log indique `EmptyInput`, le fichier est vide : recopiez son contenu depuis [`config.example.json`](config.example.json).

### Les fenêtres crypto ne s’affichent pas

- Vérifier que le tableau `cryptos` de `/config.json` contient au moins une entrée avec un `id` valide et un `display` supérieur à `0` (`0` désactive la fenêtre concernée).
- Les fenêtres apparaissent entre les GIF et la météo, après `animetedGif` lectures d’un GIF, dans l’ordre du tableau `cryptos`.
- Consulter le moniteur série : `CoinGecko bitcoin : ...` ou `CoinGecko : echec HTTP (429)`. Le résumé au démarrage indique le nombre de cryptos configurées.
- Une erreur `429` indique une limite temporaire de l’API CoinGecko : attendre quelques minutes (le sketch respecte `Retry-After`, ou patiente 10 minutes si ce délai est absent).
- Vérifier que le réseau WiFi est en **2,4 GHz** et que l’accès Internet fonctionne.
- L’heure doit être synchronisée par NTP pour valider le certificat HTTPS.

### Écran noir

- Vérifier `TFT_CS`, `TFT_DC`, `TFT_RST`, `MOSI` et `SCLK`.
- Vérifier que l’écran est bien un modèle GC9A01.
- Tester une fréquence plus basse pour l’écran, par exemple `27000000`.

### Animation lente ou saccadée

- Utiliser un GIF plus léger.
- Réduire le nombre d’images ou la taille du fichier.
- Utiliser une carte microSD plus rapide.
- Garder le GIF à `240 × 240 px` maximum.

### Cible NiceMCU : écran, tactile ou SD

- **Écran noir :** vérifier que le rétroéclairage GPIO 25 est bien piloté (le firmware le passe à l’état haut). Si l’image est à l’envers, changer `kDisplayRotation` (`1` ↔ `3`) dans `firmware/NiceMCU/board_config.h`. Si les couleurs sont inversées, passer `kDisplayInvert` à `false`.
- **Tactile décalé ou inversé :** le firmware affiche les coordonnées brutes et transformées. Ajuster `kTouchSwapXY`, `kTouchInvertX` et `kTouchInvertY`. Le reset partagé GPIO 2 doit être pulsé avant l’initialisation ; c’est fait par `displayBegin()`.
- **SD non montée :** le firmware essaie CS 5 (connecteur TF intégré, schéma V2.0) puis CS 27 (connecteur SPI externe, manuel V2.0), à 10 MHz puis 4 MHz. Vérifier le format FAT32, réinsérer la carte, tester une autre carte. La détection d’insertion n’est pas câblée.
- **`/config.json` refusé :** le fichier doit être un objet JSON valide avec `latitude` et `longitude` numériques. Le diagnostic affiche la raison abrégée et le moniteur donne le détail ; aucun contenu du fichier n’est affiché.
- **Total `--`**. Vérifier l’état de l’œil et la disponibilité des cours. Si le pied indique **« Portefeuille a configurer »**, renseigner `quantites.bitcoin` et `quantites.ethereum` dans `/config.json`, puis redémarrer.
- **Le tableau de bord ne se met pas à jour :** le rafraîchissement réussi est espacé de 5 minutes. Après un échec, la logique existante réessaie après 30 s puis 10 minutes. Le tactile reste utilisable pendant l’attente ; `DIAG` reste accessible.
- **Wi-Fi :** la page de diagnostic seule ne démarre pas le réseau. Le tableau de bord démarre le Wi-Fi uniquement si `wifi_ssid` est renseigné. Ni l’écran ni le moniteur n’affichent le SSID ou le mot de passe.

## Notes techniques

- Sur la LOLIN, l’écran GC9A01 est initialisé à `40 MHz` et la carte SD à `10 MHz`.
- Sur la NiceMCU, le ST7789 est réglé à `24 MHz` pour les transferts et la carte SD à `10 MHz` (repli à `4 MHz`).
- Jusqu’à 32 GIF éligibles sont retenus au démarrage, puis triés par nom.
- Le bouton TTP223 est lu en digital avec un anti-rebond de `60 ms`.
- Le délai entre deux images est géré par le sketch pour rester réactif au bouton tactile.
- Après `animetedGif` lectures, le firmware affiche les fenêtres activées dans cet ordre : cryptos, météo, cadran.
- La configuration WiFi, la position, le nombre de lectures par GIF, la liste des cryptos et les durées d’affichage sont lues dans `/config.json` sur la carte SD au démarrage.
- La météo est mise en cache 10 minutes. Elle utilise la même requête Open-Meteo que la résolution du fuseau (coordonnées configurées transmises en HTTPS).
- Les cours des cryptomonnaies proviennent de CoinGecko en HTTPS (racines ISRG Root X1/X2, heure synchronisée par NTP), via une requête groupée au plus par minute pendant les fenêtres crypto. L’âge affiché vient du timestamp CoinGecko ; les valeurs de plus de 15 minutes ne sont plus affichées.
- Le rendu utilise `drawRGBBitmap()` ligne par ligne pour limiter la mémoire utilisée.
- La cible NiceMCU utilise deux bus SPI distincts : VSPI pour le ST7789 (MOSI 13, SCLK 14) et HSPI pour la microSD (MOSI 23, MISO 19, SCLK 18). Le reset GPIO 2 est commun à l’écran et au tactile.
- Le pilote `Adafruit_ST7789` initialise le panneau à sa fréquence par défaut (32 MHz) puis les transferts sont réglés à **24 MHz**, la valeur du profil officiel. Le rétroéclairage GPIO 25 est actif haut.
- La page de diagnostic NiceMCU réutilise `appliquerConfiguration()` de la cible LOLIN : un `/config.json` valide y produit le même état (`config`, `cryptos`, `nombreCryptos`) sans connexion réseau.
- Le tableau de bord NiceMCU calcule le total sur les deux cartes BTC + ETH. Les quantités viennent de `quantites` ; le réseau tourne dans une tâche FreeRTOS séparée et l’interface ne lit que des snapshots par file, sans bloquer le tactile.
- Après un rafraîchissement réussi, le tableau de bord impose 5 minutes entre deux appels CoinGecko ; les échecs conservent la temporisation existante de `crypto.cpp` (30 s puis 10 min après trois échecs).

## Vérification des cours et de l’heure sur ordinateur

Les tests de régression exécutent le formatage, la validation des réponses JSON, le calcul de l’âge, le délai partagé et le recul après erreur en compilant les modules réels du firmware :

```bash
python3 tests/run.py
# Ou avec une copie locale de la bibliothèque :
python3 tests/run.py --arduinojson /chemin/vers/ArduinoJson
```

Les tests de configuration couvrent les types invalides, la compatibilité des clés historiques, les doublons et les durées bornées. Ceux du lecteur GIF et du bouton couvrent les erreurs de décodage, la dernière image et les rebonds. Les tests du cadran couvrent aussi les changements d’heure en Suisse, les décalages fractionnaires, les fuseaux de l’hémisphère sud, le fonctionnement sans écran météo et l’expiration du décalage de secours.

Les treize suites utilisent `g++`, Python et ArduinoJson **7.4.3**. La suite crypto NiceMCU couvre aussi la performance du portefeuille, les franchissements et les préférences sur une NVS simulée. La suite `nicemcu_smart_buddy` couvre les modes AUTO/MANUAL/BUDDY ONLY, le retour automatique, les changements manuels, les sessions concurrentes, les notifications, les déconnexions USB, la persistance NVS et le débordement de `millis()`. La suite `nicemcu_multi_buddy` couvre les dispositions 0 à 4 sessions, les sessions détachées, le remplacement d’une session, le focus, les alertes indépendantes, la sélection agrandie, les handshakes et la compatibilité des modes. Une fois la bibliothèque disponible, elles s’exécutent localement. Pour la validation complète, compiler les deux environnements et essayer le firmware sur le montage réel. Voir les [notes de validation](docs/refactoring.md).

## Licence

Les modules issus d’OpenCode Buddy conservent leur licence MIT. Le reste du dépôt ne comporte pas de licence générale. Vérifiez les autorisations avant toute redistribution ; les GIF et autres ressources peuvent avoir des droits distincts.
