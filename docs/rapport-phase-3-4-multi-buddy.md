# Phase 3.4 — Adaptive Multi-Buddy Dashboard

## Verdict

**PASS WITH RESERVATIONS**

Le firmware compile pour les deux cibles, les 13 suites natives passent (y compris sous ASan/UBSan sur les modules hôtes) et les comportements Multi-Buddy demandés sont couverts par des tests de régression. Aucun changement n’a été apporté au bridge OpenCode-Buddy, au plugin, au protocole NDJSON v1 ni aux partitions. Aucun flash, aucun commit et aucun push n’ont été effectués.

Les réserves sont la validation physique sur la NiceMCU (cadence réelle, lisibilité, tactile, scintillement, heap/watchdog) et la limite intrinsèque de la fenêtre `sessions` du protocole (quatre lignes maximum autour du focus).

## Cadre et état Git

- Dépôt : `Buddy-eye`, branche locale créée : `feat/nicemcu-multi-buddy`, basée sur le travail Phase 3.3 (`b5d4d9a`, mergé dans `main` local `01f99e8`).
- Travail Phase 3.3 conservé ; modifications locales non commitées sur la branche Phase 3.4.
- Aucun téléversement, aucun commit, aucun push.
- `AGENTS.md` du dépôt de référence consulté ; protocole vérifié dans `protocol/protocol-v1.md` et bridge local `0.3.0` (`bridge/package.json`).
- Aucune modification des sources de `OpenCode-Buddy` ni du plugin.

## Architecture implémentée

| Fichier | Rôle |
|---|---|
| `firmware/NiceMCU/multi_buddy.h/.cpp` | Gestionnaire pur et borné `buddy::MultiBuddyManager` : fenêtre de 4 sessions, identités par alias, contextes `AnimationEngine` indépendants, disposition des cellules, sélection locale, alertes par session, statistiques distinctes, réinitialisation sur handshake/déconnexion. |
| `firmware/NiceMCU/opencode.cpp/.h` | Rendu adaptatif : plein écran existant (0/1 session), grille Multi-Buddy (2/3/4), vue individuelle agrandie, en-têtes tactiles, tampon `Visor` unique réutilisé et blit mis à l’échelle, notifications par session. |
| `firmware/NiceMCU/navigation.cpp` | Intègre le retour `< RETOUR GRILLE`, l’ouverture tactile des cellules via `buddyUpdate`, supprime le bandeau global dans la vue multi au profit des alertes par session. |
| `firmware/NiceMCU/smart_buddy.cpp/.h` | Inchangé fonctionnellement ; compatibilité AUTO/MANUAL/BUDDY ONLY vérifiée avec plusieurs sessions. |
| `firmware/NiceMCU/buddy/ProtocolParser.h/.cpp`, `BridgeLink.h` | Ajout d’un compteur interne `handshakeEpoch` incrémenté à chaque trame `ready` acceptée ; aucun changement de trame ni de protocole. |
| `firmware/NiceMCU/buddy/StateManager.cpp`, `AnimationEngine.cpp` | Corrections Phase 3.3 conservées (réinitialisation complète). |
| `tests/native/nicemcu_multi_buddy_test.cpp` | Nouvelle 13ᵉ suite de régression Multi-Buddy. |
| `tests/native/nicemcu_navigation_test.cpp` | Stubs et vérifications d’intégration : fermeture d’une vue agrandie, suppression du bandeau global en multi. |
| `tests/run.py` | Ajout de la suite `nicemcu_multi_buddy` (13 suites). |
| `README.md`, `docs/README.md`, ce rapport | Documentation de la fonctionnalité, des tailles et de la validation. |

### Dispositions et géométrie

Une barre de navigation commune de 36 px (`APPS`, mode, `DIAG`) reste visible ; les cellules sont adaptées en conséquence :

| Sessions visibles connectées | Disposition | Cellules |
|---|---|---|
| 0 ou 1 | Interface Buddy plein écran existante | 320 × 240 |
| 2 | Deux colonnes | `{0,36,160,204}`, `{160,36,160,204}` |
| 3 | Triangle équilibré | `{0,36,160,102}`, `{160,36,160,102}`, `{80,138,160,102}` |
| 4 | Grille 2×2 | `{0,36,160,102}`, `{160,36,160,102}`, `{0,138,160,102}`, `{160,138,160,102}` |
| > 4 | Maximum 4 lignes de la fenêtre bridge | Même grille + indicateur `+N` dans l’en-tête (`total - count`) |

Les cellules 3 et 4 sont de tailles identiques (160 × 102) ; les cellules 2 utilisent un visage agrandi 154 × 84 (proportions exactes 7/8), les cellules 3/4 un visage 110 × 60 (proportions exactes 5/8), le plein écran conserve 176 × 96.

### Gestion des quatre Buddy indépendants

- **Identité** : contexte indexé par l’alias stable (`S01`…`S64`) pendant une connexion ; ordre d’affichage trié par alias, indépendant du focus. Les changements de focus ne permutent pas les Buddy et ne réinitialisent pas leurs animations.
- **Reconstruction** : tous les contextes et la sélection sont réinitialisés après déconnexion ou nouveau handshake (`handshakeEpoch`), puis reconstruits depuis la nouvelle fenêtre ; `instanceSerial` reste monotone pour tracer les réallocations.
- **Animations** : un `AnimationEngine` par session ; état, état précédent, âge de transition, clignotement, regard, activité et réussite temporaire indépendants. Les clignements sont décalés par alias (`kMultiBlinkStaggerMs = 1050 ms` par rang modulo 4) ; les animations continuent en arrière-plan quand la vue est agrandie ou lors d’un changement de disposition.
- **États** : chaque Buddy utilise exclusivement `SessionRow.status` de sa propre ligne ; l’état global/focus n’est jamais recopié sur les autres.
- **Sessions** : les lignes `disconnected` sont exclues de la grille active ; une session `idle` connectée reste visible. Une nouvelle session remplace un contexte caché le moins récemment vu, sans évincer les sessions visibles.
- **Compteurs** : `trackedTotal` (`total`), `activeSessions` (`active`), `clients`, nombre de lignes fenêtre, nombre de Buddies visibles et `additionalSessions` (`total > count ? total - count : 0`) sont distincts. La vue agrandie affiche une ligne explicitement préfixée `GLOBAL` avec `ACT`, `SUIVIES` et `CLIENTS`.
- **Sélection locale** : appui sur une cellule → vue individuelle plein écran (visage animé, alias, modèle, état, tokens input/output disponibles, ligne `GLOBAL` explicite) ; `< RETOUR GRILLE` restaure la grille. La sélection ne touche pas le focus bridge et est abandonnée automatiquement si la session disparaît, devient détachée ou si le nombre de sessions tombe sous 2.
- **Alertes indépendantes** : bordure orange (permission/réponse requise), bordure rouge (erreur), bordure/étoiles vertes temporaires 4 s (réussite), dédupliquées par session et événement (`eventSerial`), avec respect du mode silencieux (`quiet` transmis aux animations). Dans la vue multi, le bandeau global Phase 3.3 est supprimé au profit de ces indicateurs par cellule ; aucune autorisation n’est accordée par le tactile.
- **Mémoire/rendu** : un seul tampon `Visor` de 4 224 octets réutilisé séquentiellement pour les quatre visages ; pas de framebuffer RGB565 plein écran, pas d’allocation dynamique dans la boucle de rendu, blits partiels des visages et mises à jour ciblées des textes/badges ; les trames USB, ACK, heartbeat, resync et les tâches crypto/météo restent inchangés.

## Tests et résultats

Commandes exécutées le 21 décembre 2026 :

| Vérification | Résultat |
|---|---|
| `python3 tests/run.py` | **13/13 suites OK** |
| Réexécution ASan/UBSan des 13 suites sur hôte | **13/13 OK**, aucune erreur |
| `pio run -e nicemcu-32s-dev` | **SUCCESS**, aucune alerte projet |
| `pio run -e lolin_s2_mini` | **SUCCESS** (unique alerte framework `esp32-hal-uart.c:153` inchangée) |
| `git diff --check` | propre |

La suite `nicemcu_multi_buddy_test.cpp` couvre : dispositions 0→1→2→3→4 et 4→3→2→1, sessions idle/actives simultanées, quatre états différents, changement de focus sans permutation, conservation des identités et des animations, sessions détachées, remplacement d’une session, indicateur > 4 sessions, déconnexion/reconnexion et réinitialisation d’alias sur nouveau handshake, agrandissement tactile (géométrie + sélection), fermeture de session agrandie, alertes simultanées/déduplication/expiration de réussite, mode silencieux, compatibilité AUTO/MANUAL/BUDDY ONLY, débordement `millis()`, et trame `sessions` réelle via `ProtocolParser`. Le test de navigation ajoute la fermeture d’une vue agrandie et la suppression du bandeau global en multi.

## RAM et Flash avant / après

| Cible | Mesure | Avant Phase 3.4 | Après | Écart |
|---|---|---:|---:|---:|
| `nicemcu-32s-dev` | RAM statique | 69 220 / 327 680 (21,1 %) | **69 996 / 327 680 (21,4 %)** | **+776 o** |
| `nicemcu-32s-dev` | Flash PlatformIO | 1 135 801 / 1 310 720 (86,7 %) | **1 143 373 / 1 310 720 (87,2 %)** | **+7 572 o** |
| `nicemcu-32s-dev` | `firmware.bin` | 1 142 384 o | **1 149 952 o** | **+7 568 o** |
| `nicemcu-32s-dev` | Marge restante dans `app0` | 168 336 o (12,8 %) | **160 768 o (12,3 %)** | −7 568 o |
| `lolin_s2_mini` | RAM / Flash | 87 244 o / 991 146 o | 87 244 o / 991 146 o | 0 |

La cible LOLIN n’embarque pas les nouveaux modules et reste strictement inchangée.

## Limites techniques

- **Fenêtre bridge limitée à 4 lignes** : le protocole `sessions` transmet au maximum quatre lignes centrées autour du focus. Avec plus de quatre sessions suivies (`total > count`), les sessions hors fenêtre ne peuvent pas être affichées ni identifiées ; l’en-tête affiche seulement `+N`. En cas de déplacement de la fenêtre, les alias visibles conservent leur contexte, les alias sortis sont oubliés dès qu’un slot doit être réalloué.
- **Sessions détachées** : exclues de la grille active ; une ligne détachée occupant une place de la fenêtre réduit le nombre de Buddies visibles sans être comptée comme session supplémentaire transmise.
- **Hauteur des cellules** : 102 px au lieu des 120 px de référence pour 3/4 sessions, afin de conserver la barre de navigation commune de 36 px (APPS/mode/DIAG) et la compatibilité tactile existante.
- **Compteur `additionalSessions`** : calculé par `total - count` ; `total` suit les sessions suivies par le bridge (une session détachée non encore purgée peut temporairement en faire partie), ce qui reste une approximation prudente documentée.
- **Notifications** : en vue multi, seul l’indicateur par session est affiché (pas de bandeau global modal) afin de ne pas interrompre les autres animations ; une notification concernant une session non sélectionnée pendant une vue agrandie n’est visible qu’au retour à la grille. Le mode silencieux fige les animations mais conserve les indicateurs visuels de bordure.
- **Sélection agrandie** : purement locale à l’écran ; aucun message `interaction` n’est émis vers le bridge et le focus bridge reste inchangé.
- **Performances** : les cadences cibles (1 Buddy actuel, 2 Buddies ≥ 20 FPS/visage, 3 ≥ 15 FPS, 4 ≥ 12 FPS) ne sont pas mesurées sur matériel ; aucune valeur n’est inventée. L’architecture limite le travail par visage (blit redimensionné et rendu partiel), mais la cadence réelle dépend du SPI 24 MHz, de la charge bridge et de l’ordonnanceur.
- **Marge flash** : 160 768 octets restants dans `app0` (12,3 %) ; toute évolution doit rester mesurée.

## Mesures matérielles restant à effectuer

1. Mesurer les FPS réels par visage pour 1, 2, 3 et 4 sessions (compteur de frames ou analyseur logique/oscilloscope), vérifier les cibles et l’absence de famine tactile/USB.
2. Mesurer heap libre/minimum, plus grand bloc et piles après plusieurs cycles avec 4 sessions et bascules de disposition.
3. Vérifier la lisibilité réelle des visages réduits 154 × 84 et 110 × 60, des libellés d’état compacts et des textes de la vue agrandie (police 12 pt pour l’état).
4. Vérifier l’absence de scintillement lors des changements de tokens/alertes et pendant les animations simultanées.
5. Vérifier les bordures orange/rouge/vertes, les étoiles temporaires de réussite et le mode silencieux sur dalle réelle.
6. Tester le tactile des quatre cellules, le retour `< RETOUR GRILLE`, `APPS`, mode, `DIAG` et l’absence de faux appuis dans la barre commune.
7. Vérifier la stabilité prolongée (plusieurs heures) sans watchdog/reset, avec déconnexion/reconnexion CH340 et handshake bridge.

## Procédure de téléversement manuel

> Aucun flash n’a été exécuté pendant cette phase. Le service `opencode-buddy.service` utilise le port série : l’arrêter avant le téléversement et le relancer après.

```bash
pio device list
systemctl --user stop opencode-buddy.service
pio run -e nicemcu-32s-dev -t upload --upload-port /dev/ttyUSB0
systemctl --user start opencode-buddy.service
journalctl --user -u opencode-buddy.service -n 30 --no-pager
```

Ne pas lancer `pio device monitor` pendant que le bridge utilise le port. Pour un build de mesure uniquement, compiler sans flasher automatiquement ; aucun script de flash n’est ajouté.

## Checklist de validation physique

1. **0 session / hors ligne** : conserver l’interface Smart Buddy actuelle, les modes AUTO/MANUAL/BUDDY ONLY et les états hors ligne.
2. **1 session** : vérifier que l’interface plein écran actuelle (visage, état, `DUREE/TOKENS/SESS/OUTILS`, statut USB, mode) est inchangée.
3. **1 → 2 sessions** : deux colonnes 160 px, visages agrandis, alias/modèle/état et tokens input/output visibles.
4. **2 → 3 sessions** : trois Buddy identiques en triangle, S03 centré en bas.
5. **3 → 4 sessions** : grille 2×2, S01/S02/S03/S04 dans l’ordre, indicateur de focus discret sur la session focus.
6. **4 → 3 → 2 → 1 → 0** : retour fluide, aucune session fantôme, aucune permutation, contextes d’animation conservés.
7. **Sessions idle + actives** : une session idle connectée reste visible ; les états individuels ne sont pas écrasés par le focus.
8. **Quatre états simultanés** : lancer quatre états différents et vérifier la lecture de chaque visage/état et les clignements décalés.
9. **Changement de focus** : le focus déplace uniquement l’indicateur discret, sans réordonner ni réinitialiser les Buddy.
10. **Sessions détachées** : retirer/détacher une session → disparition de la grille active ; vue agrandie de cette session fermée automatiquement.
11. **Remplacement de session** : nouvelle session remplaçant une ancienne dans la fenêtre → pas de fuite visuelle, animations des sessions conservées continues.
12. **Plus de 4 sessions** : vérifier l’indicateur `+N` lorsque `total > count` et la limite documentée des quatre lignes de fenêtre.
13. **Tactile** : appui sur chaque cellule → vue agrandie correspondante ; `< RETOUR GRILLE` → grille ; `APPS`/`DIAG`/mode toujours opérationnels.
14. **Vue individuelle** : alias, modèle, état, tokens input/output et ligne `GLOBAL ACT / SUIVIES / CLIENTS` exacts ; disparition de la session agrandie → retour automatique à la grille adaptée.
15. **Alertes simultanées** : permission et erreur sur des sessions différentes → bordures orange/rouge sur les bonnes cellules, les autres Buddy continuent leurs animations ; réussite temporaire puis retour normal après 4 s ; aucune autorisation accordée depuis l’écran.
16. **Déduplication** : snapshots répétés sans nouvelle alerte ; nouvel événement après résolution → nouvelle alerte sur la bonne session.
17. **Mode silencieux** : clignements/animations figés, indicateurs visuels conservés.
18. **AUTO/MANUAL/BUDDY ONLY** : vérifier les mêmes comportements de bascule/retour/notifications avec 2 à 4 sessions.
19. **USB** : déconnexion/reconnexion CH340 → contextes et alias reconstruits après handshake, ACK/heartbeat maintenus, aucune boucle de reset.
20. **Crypto/météo** : les cours et la météo continuent pendant la grille, les changements de disposition et les vues agrandies.
21. **Endurance/mémoire** : plusieurs heures avec 4 sessions, surveiller heap/pile/watchdog et relever les cadences réelles.
22. **Non-régression LOLIN** : vérifier que la cible historique est inchangée.
