# Multi-Buddy · Kawaii Neon Robots

![Quatre compagnons avec les états simulés du bridge](demo.gif)

Les captures utilisent des valeurs fictives. Le simulateur exécute le dessin C++ de NiceMCU avec Adafruit GFX et les polices du firmware. Un écran en mémoire reçoit les écritures RGB565 à la place du ST7789. Le GIF échantillonne 150 images à 80 ms d’intervalle.

| Vue | Taille native | Agrandissement |
|---|---|---|
| Une session | [PNG](preview-single.png) | [×4](preview-single-4x.png) |
| Deux sessions | [PNG](preview-dual.png) | [×4](preview-dual-4x.png) |
| Trois sessions | [PNG](preview-triple.png) | [×4](preview-triple-4x.png) |
| Quatre sessions | [PNG](preview-quad.png) | [×4](preview-quad-4x.png) |
| Sans session | [PNG](preview-waiting.png) | [×4](preview-waiting-4x.png) |
| Sélection | [PNG](preview-expanded.png) | [×4](preview-expanded-4x.png) |
| Douze états, trois grilles assemblées | [Planche](preview-emotions.png) | [×4](preview-emotions-4x.png) |

## Trois pistes au format 320 × 240

Les maquettes exploratoires précèdent le rendu C++. Les besoins mémoire ci-dessous sont des estimations pour un canevas partagé de 120 × 70 px.

| Piste | Lisibilité et personnalité | Expression et originalité | Faisabilité et mémoire |
|---|---|---|---|
| [A · Kawaii Neon Robots](concept-A.png) [×4](concept-A-4x.png) | La coque colorée reste identifiable en vision périphérique. | Le grand masque laisse de la place aux joues, aux regards et aux accessoires. | Arcs et aplats simples, 4 bits par pixel, 4 200 octets. |
| [B · Cyberpunk Pixel Pets](concept-B.png) [×4](concept-B-4x.png) | Les silhouettes découpées se lisent vite. Les petits corps réduisent le visage. | Le vocabulaire arcade favorise les poses franches et limite les nuances du regard. | Rectangles très économiques, 2 bits par pixel possibles, 2 100 octets. |
| [C · Soft Futuristic Desktop Companions](concept-C.png) [×4](concept-C-4x.png) | Les coques blanches donnent une unité, mais les identités se confondent davantage. | Les pattes et les volumes arrondis évoquent un jouet de bureau. Les lunettes manquent de place. | Cercles et ombres superposés, 4 bits par pixel, 4 200 octets. |

La piste A conserve les reflets arrondis de C. Le casque de BYTE reprend le rythme de son activité. NOVA lève les yeux derrière ses lunettes, SPARK replie ses oreilles et MINT respire plus lentement. Chaque personnage peut exprimer les douze états, y compris l’interruption. Les regards échangés et le rebond de sélection restent locaux. Le changement de disposition est immédiat, avec un rebond sur la vue d’arrivée.

Les quatre premiers alias ont une identité fixe. Pour S05 à S64, la première apparition réserve une identité disponible. Si deux alias déjà associés au même personnage se retrouvent dans la fenêtre, ils gardent cette identité jusqu’à la prochaine connexion. Le losange signale le focus du bridge. En grille compacte, le modèle reste accessible par appui.

## Reproduire les captures sous Ubuntu

Installer g++, Python 3, Pillow et PlatformIO. Depuis la racine du dépôt, compiler la cible pour obtenir la version du projet d’Adafruit GFX.

```sh
pio run -e nicemcu-32s-dev
python3 tools/ui-preview/companions.py
python3 tools/ui-preview/companions.py --sanitize
```

Le simulateur réutilise les fonctions de composition de `opencode.cpp`, le moteur de mouvement, le gestionnaire de sessions et le texte de `dashboard_draw.cpp`. Les données de démonstration restent dans `tools/ui-preview/companions.cpp`.

## Budget matériel

| Cible | RAM statique avant → après | Flash avant → après | Marge applicative avant → après |
|---|---:|---:|---:|
| NiceMCU | 69 996 → 70 108 | 1 143 373 → 1 147 577 | 167 347 → 163 143 |
| LOLIN S2 Mini | 87 244 → 87 244 | 991 146 → 991 146 | 319 574 → 319 574 |

Valeurs PlatformIO en octets sur une partition de 1 310 720 octets. Le canevas indexé passe de 4 224 à 4 200 octets. Un mélange entier au demi-pixel adoucit les contours. La palette est constante et chaque cellule garde une empreinte de son dernier dessin pour éviter les transferts identiques. Le rendu ne demande ni PSRAM ni allocation par image.

La barre tactile de 36 px laisse 160 × 102 px par cellule. Quatre régions de 144 × 83 px en RGB565 représentent 95 616 octets, soit environ 31,9 ms de transfert théorique à 24 MHz. Le calcul, les transactions SPI, les changements de texte et les autres tâches s’y ajoutent. Les 12 images/s par personnage restent à mesurer sur carte. Le mode silencieux et le sommeil réduisent volontairement la cadence.

Les deux compilations PlatformIO, les 13 suites de `python3 tests/run.py`, leur exécution sous ASan et UBSan, le simulateur instrumenté et `git diff --check` ont réussi. Le simulateur ne mesure ni la pile FreeRTOS ni les délais série ou tactiles du matériel.

## Téléversement manuel

Repérer le port USB avec `pio device list`. Adapter le port dans la commande de la carte concernée.

```sh
pio run -e nicemcu-32s-dev -t upload --upload-port /dev/ttyUSB0
```

La cible historique LOLIN conserve son interface existante.

```sh
pio run -e lolin_s2_mini -t upload --upload-port /dev/ttyACM0
```
