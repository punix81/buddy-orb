# Phase 3.3 — Intelligent OpenCode Buddy Integration

## Verdict

**PASS WITH RESERVATIONS**

Le firmware compile pour les deux cibles, les 12 suites natives passent (y compris sous ASan/UBSan sur les modules hôtes) et l’intégration Smart Buddy répond aux comportements demandés en simulation. Aucune modification n’a été apportée au bridge OpenCode-Buddy ni au plugin. Aucun flash, aucun commit et aucun push n’ont été effectués.

Les réserves portent sur la validation physique (écran, tactile, scintillement, charge réelle, watchdog, endurance) et sur la marge flash restante (86,7 % de `app0`). Le service `opencode-buddy.service` n’a pas été arrêté lors de cette phase, aucun téléversement n’ayant eu lieu.

## Cadre et état Git

- Dépôt : `Buddy-eye`, branche locale créée : `feat/nicemcu-smart-buddy`
- Base : `36036c9` (`feat/nicemcu-cyberdesk-opencode-buddy`)
- Modifications locales préexistantes préservées : `docs/rapport-opencode-buddy-nicemcu.md` et `docs/audit-projet-2026-12-21.md` restent non suivies.
- Aucun commit, aucun push, aucun flash automatique.
- `AGENTS.md` consulté dans le dépôt de référence `OpenCode-Buddy` (lecture seule) ; le protocole NDJSON v1 et les états réels du bridge `0.3.0` ont été vérifiés dans `protocol/protocol-v1.md` et le firmware de référence.

## Fonctionnalités préexistantes identifiées

- Gestionnaire d’applications NiceMCU : `navigation.cpp` / `applications.cpp`, écrans `Crypto Dashboard`, `OpenCode Buddy`, `Clock & Weather`, `Applications` et `Diagnostic`.
- Dashboard crypto : portefeuille BTC/ETH, bougies, alertes de prix NVS, confidentialité, tâche réseau FreeRTOS séparée.
- Intégration Buddy existante : NDJSON v1 via `BridgeLink`/`ProtocolParser` (ACK, heartbeat, resynchronisation, timeout 6 s), `StateManager`, `AnimationEngine`, visage paysage 176 × 96 à quatre couleurs indexées.
- États réellement définis par le protocole : `offline`, `idle`, `thinking`, `generating`, `working`, `permission_required`, `user_input_required`, `success`, `error`, `compacting`, `retrying`, `interrupted` (tous déjà représentés par `BuddyState`).
- Météo/horloge : Open-Meteo HTTPS, fuseau, NTP, tâche réseau, navigation tactile.
- `AI Monitor` : absent du dépôt, donc hors périmètre comme demandé.

## Fonctionnalités ajoutées

### Modes d’affichage et gestion automatique

- Mode **AUTO** :
  - conserve l’application choisie par l’utilisateur ;
  - bascule sur Buddy lorsqu’une nouvelle activité commence (état actif ou changement de focus vers une session active) ;
  - mémorise l’application à restaurer ;
  - restaure cette application 10 000 ms après un repos stable (`idle` et aucune session active) ;
  - annule le retour si une nouvelle activité démarre ;
  - ignore les répétitions de snapshots et les transitions internes d’une même activité (`thinking` → `working`, etc.).
- Mode **MANUAL** : aucune bascule automatique ; les trames USB restent traitées en arrière-plan ; les notifications prioritaires s’affichent en bandeau discret.
- Mode **BUDDY ONLY** : Buddy reste affiché au repos et pendant les activités, avec les animations de repos existantes ; une sélection manuelle d’application est respectée jusqu’à l’activité suivante.
- Sélection manuelle toujours prioritaire : pendant une tâche, elle annule la bascule automatique en cours et empêche une recharge de la même activité ; elle redevient automatique à la tâche suivante.
- Persistance du mode en NVS ESP32 : espace `opencode`, clé `appMode` (`0` AUTO, `1` MANUAL, `2` BUDDY ONLY), avec repli sur AUTO si valeur invalide. Le mode est rechargé au démarrage par `navigationBegin()`.

### Interface

- En-tête Buddy : bouton tactile `BUDDY // AUTO|MANUEL|BUDDY ONLY` (bascule de mode et sauvegarde NVS).
- Sélecteur `Applications` : bouton tactile `MODE …` dans l’en-tête ; les lignes d’applications et le retour restent inchangés.
- Écran Buddy réorganisé pour 320 × 240 :
  - visage animé principal conservé (176 × 96) ;
  - état courant sous le visage ;
  - bandeau de métriques à quatre colonnes lisibles : `DUREE`, `TOKENS`, `SESS`, `OUTILS` ;
  - état de liaison USB en pied de page (`EN ATTENTE DU BRIDGE`, `SIMULATION`, `OPENCODE HORS LIGNE`, version OpenCode ou `BRIDGE CONNECTE`).
- Les métriques ne proviennent que des snapshots réels du bridge : `elapsedSeconds`/`elapsedKnown`, `tokens.total`/`totalKnown`, `activeSessions`/`sessionsKnown`, compteurs outils connus (`success + failed + running`). Une donnée absente reste `--`.

### Expressions et animations

- Réutilisation des 12 poses BuddyFace existantes, adaptées au paysage et complétées par des formes de bouche/indicateurs distinctes par état : points de réflexion, barres de travail/compactage, onde de génération, points de nouvel essai, point d’exclamation d’autorisation, point d’interrogation de réponse attendue, sourire/erreur, pause d’interruption, ligne hors ligne.
- Transition de pose avec easing cubique à partir de l’âge monotone, clignements naturels, dérive sinusoïdale, animation continue pendant les tâches longues (dérivée de `millis()`, sans redémarrage sur snapshot répété).
- Respect du mode calme (`quietMode`) : phase d’animation figée, clignements suspendus, alerte toujours visible par la forme et le texte.
- Rendu partiel : le visage et chaque cellule de métrique ne sont redessinés que lorsque leur contenu change ; pas de framebuffer RGB565 plein écran.

### Notifications prioritaires

- Déclenchement pour : autorisation requise (`permission_required` ou `pendingPermissions > 0`), réponse attendue (`user_input_required` ou `pendingQuestions > 0`), erreur (`error`), fin de tâche (`success`).
- Dédoublonnage par type et alias de session focus : un snapshot répété ou le même événement après fermeture locale ne réaffiche pas la notification ; un nouvel événement après sortie puis retour dans l’état, ou un changement de session focus, la réaffiche.
- Bandeau compact en bas d’écran (titre, contexte, bouton tactile `FERMER`) affiché sur l’application courante sans changer d’application en MANUAL.
- La fermeture tactile appelle uniquement `SmartBuddy::dismissNotification()` : aucun message NDJSON, aucune autorisation et aucune réponse ne sont envoyés à OpenCode. Toute autorisation reste dans OpenCode.

### Robustesse et corrections associées

- `StateManager::begin()` réinitialise désormais aussi `metrics_`, `versions_`, `mock_` et `configMock_` (corrige la persistance de métriques/versions après déconnexion USB, identifiée lors de l’audit préalable).
- `AnimationEngine::begin()` réinitialise l’état courant et le drapeau de changement.
- Le traitement USB reste inconditionnel dans `loop()` (`buddySerialPoll()`), donc les ACK, heartbeats et la négociation continuent pendant toutes les vues et pendant une notification.
- Aucune attente bloquante, aucun `delay()` ajouté dans les chemins d’animation ou de navigation ; aucun usage de PSRAM.
- Les déconnexions effacent la notification locale et permettent un retour AUTO après 10 s hors ligne ; une reconnexion active annule le retour et déclenche une nouvelle activité ; la reconnexion au repos ne bascule pas inutilement.
- Les changements de session/focus sont suivis via `SessionBoard` : focus vers une session active = nouvelle activité, rafraîchissement de fenêtre sans changement de focus = pas de nouvelle bascule, sessions actives en arrière-plan = pas de faux retour au repos.

## Architecture retenue

| Fichier | Rôle |
|---|---|
| `firmware/NiceMCU/smart_buddy.h/.cpp` | Machine à états pure `buddy::SmartBuddy` : modes, détection d’activité/session/focus, retour 10 s, suppression manuelle, dédoublonnage notifications, formatage des métriques. Sans dépendance matérielle. |
| `firmware/NiceMCU/smart_preferences.h/.cpp` | Persistance NVS du mode (`loadSmartMode` / `saveSmartMode`). |
| `firmware/NiceMCU/opencode.h/.cpp` | Propriétaire du `BridgeLink`, de l’`AnimationEngine` et du contrôleur Smart Buddy ; rendu du visage, des métriques, du badge de mode et du bandeau de notification ; accès `buddyModel()`, `buddyConnected()`, `buddySmartController()`. |
| `firmware/NiceMCU/navigation.h/.cpp` | Intégration : appelle `SmartBuddy::update()` à chaque boucle, applique les bascules AUTO, affiche/ferme le bandeau, gère les boutons de mode et transmet les sélections manuelles. |
| `firmware/NiceMCU/applications.cpp` | Badge/bouton de mode dans l’écran Applications. |
| `firmware/NiceMCU/buddy/StateManager.cpp`, `AnimationEngine.cpp` | Réinitialisation complète au démarrage/timeout. |
| `tests/native/nicemcu_smart_buddy_test.cpp` | Suite dédiée 12ᵉ : logique complète, trame `sessions` réelle via `ProtocolParser`, NVS, formatage. |
| `tests/native/nicemcu_navigation_test.cpp` | Intégration navigation : AUTO Crypto/Weather, retour, notification tactile en MANUAL, restauration de mode au redémarrage. |

Le bridge et le plugin n’ont pas été modifiés ; le protocole NDJSON v1 reste inchangé.

## Résultats des tests

Commandes exécutées le 21 décembre 2026 :

| Commande | Résultat |
|---|---|
| `python3 tests/run.py` | **12/12 suites OK** |
| Réexécution des 12 suites avec `-fsanitize=address,undefined` | **12/12 OK**, aucune erreur |
| `pio run -e nicemcu-32s-dev` | **SUCCESS** |
| `pio run -e lolin_s2_mini` | **SUCCESS** (même alerte framework `esp32-hal-uart.c:153` qu’avant, aucune alerte projet) |
| `git diff --check` | propre |

Couverture ajoutée par `nicemcu_smart_buddy_test.cpp` et le test de navigation :

- Crypto → Buddy → retour Crypto (unitaire et navigation) ;
- Weather → Buddy → retour Weather (unitaire et navigation) ;
- changement manuel pendant une tâche, y compris transitions `thinking`/`working`, puis nouvelle activité ;
- tâche longue simulée > 10 minutes sans retour ni nouvelle bascule ;
- deux tâches successives séparées par un repos inférieur à 10 s ;
- plusieurs sessions concurrentes, changement de focus, session active en arrière-plan, trame `sessions` parsée depuis le JSON réel ;
- demande d’autorisation, fermeture tactile locale, absence de nouvelle notification sur snapshot répété, nouvelle notification après résolution puis nouvel événement ;
- réponse attendue, erreur, fin de tâche et dédoublonnage ;
- déconnexion USB, remise à zéro du modèle, reconnexion active et retour hors ligne ;
- redémarrage avec restauration NVS du mode (AUTO/MANUAL/BUDDY ONLY), valeur NVS invalide et échec d’écriture ;
- dépassement de `millis()` autour de `UINT32_MAX` ;
- formatage durée/tokens/sessions/outils et métriques réelles du parseur.

## RAM et Flash avant / après

Mesures PlatformIO du 21 décembre 2026, avant modifications (`36036c9`) et après la phase 3.3 :

| Cible | Mesure | Avant | Après | Écart |
|---|---|---:|---:|---:|
| `nicemcu-32s-dev` | RAM statique | 69 116 / 327 680 (21,1 %) | 69 220 / 327 680 (21,1 %) | **+104 o** |
| `nicemcu-32s-dev` | Flash PlatformIO | 1 130 393 / 1 310 720 (86,2 %) | 1 135 801 / 1 310 720 (86,7 %) | **+5 408 o** |
| `nicemcu-32s-dev` | `firmware.bin` | 1 136 976 o | 1 142 384 o | **+5 408 o** |
| `nicemcu-32s-dev` | Marge restante dans `app0` | 173 744 o (13,3 %) | 168 336 o (12,8 %) | −5 408 o |
| `lolin_s2_mini` | RAM statique | 87 244 / 327 680 (26,6 %) | 87 244 / 327 680 (26,6 %) | 0 |
| `lolin_s2_mini` | Flash PlatformIO | 991 146 / 1 310 720 (75,6 %) | 991 146 / 1 310 720 (75,6 %) | 0 |
| `lolin_s2_mini` | `firmware.bin` | 991 504 o | 991 504 o | 0 |

L’augmentation est confinée à la cible NiceMCU ; la LOLIN n’embarque pas les nouveaux modules.

## Risques résiduels et limites

- **Validation physique non effectuée** : aucun téléversement, aucune observation écran/tactile/SPI réelle, aucune mesure de scintillement, de latence ou de pile/heap sous charge. La validation VMware/CH340 reste à faire selon la checklist ci-dessous.
- **Marge flash** : 168 336 octets (12,8 %) dans `app0` après cette phase ; toute évolution supplémentaire doit être re-mesurée, et le protocole d’endurance 2 h reste à exécuter.
- **Notifications** : le bandeau suspend le rafraîchissement de la vue sous-jacente tant qu’il est affiché (le réseau, le protocole USB et `SmartBuddy` continuent) ; la fermeture redessine la vue. C’est un choix volontaire pour éviter le scintillement, à valider visuellement sur carte.
- **Sessions** : l’activité et le repos combinent l’état focus, `activeSessions` et les lignes de la fenêtre `sessions` ; une trame `sessions` retardée peut retarder le retour au repos de quelques centaines de millisecondes, sans bloquer le traitement USB.
- **Mode BUDDY ONLY** : une sélection manuelle est respectée jusqu’à l’activité suivante, puis Buddy revient ; le mode par défaut au repos reste Buddy.
- **Métriques** : `OUTILS` additionne les compteurs connus succès + échecs + en cours ; une valeur non fournie par le bridge reste `--`. La durée utilise `elapsedSeconds` du bridge et ne fabrique pas de chronomètre local.
- **Persistance** : un échec d’écriture NVS laisse le mode actif pour la session mais ne sera pas restauré au redémarrage ; aucun message d’erreur visuel n’est ajouté pour ce cas (retour booléen disponible dans `saveSmartMode`).
- **Audit antérieur** : le défaut F01 (BTC/ETH non ajoutés si `cryptos` sature `MAX_CRYPTOS`) reste hors périmètre de cette phase et n’a pas été modifié.

## Procédure de téléversement manuel

> Aucun flash n’a été exécuté pendant cette phase. Le service `opencode-buddy.service` utilise actuellement le port série : il doit être arrêté avant le téléversement et relancé après.

```bash
# 1. Vérifier le port de la NiceMCU
pio device list

# 2. Libérer le port série occupé par le bridge
systemctl --user stop opencode-buddy.service

# 3. Téléverser manuellement (adapter le port si nécessaire)
pio run -e nicemcu-32s-dev -t upload --upload-port /dev/ttyUSB0

# 4. Relancer le bridge et vérifier la reconnexion
systemctl --user start opencode-buddy.service
journalctl --user -u opencode-buddy.service -n 30 --no-pager
```

Ne pas lancer `pio device monitor` en même temps que le bridge. Après téléversement, vérifier que la carte redémarre et que le bridge renégocie `hello` → `ready` → `config` → `state` → `sessions`.

## Checklist de validation physique

1. **Démarrage** : mode AUTO par défaut, app Crypto affichée, badge `BUDDY // AUTO` accessible via `APPS` → `OpenCode Buddy`.
2. **Mode AUTO Crypto** : lancer une tâche OpenCode depuis Crypto → bascule Buddy immédiate ; laisser revenir `idle` → retour Crypto après ~10 s ; relancer une tâche avant les 10 s → le retour est annulé.
3. **Mode AUTO Weather** : refaire le scénario depuis `Clock & Weather` ; vérifier le retour Weather et l’arrêt/reprise de `setWeatherActive`.
4. **Sélection manuelle pendant tâche** : pendant une tâche, choisir une autre application via `APPS` → rester sur cette application ; nouvelle tâche → Buddy revient.
5. **Tâche longue > 10 min** : vérifier la continuité de l’animation, l’absence de retour Crypto/Weather et l’absence de reset watchdog.
6. **Deux tâches successives** : vérifier deux bascules et le retour unique 10 s après la seconde.
7. **Sessions multiples/focus** : lancer deux sessions (dont une active en arrière-plan), vérifier le compteur `SESS`, le changement de focus et l’absence de retour tant qu’une session reste active.
8. **Permission** : déclencher une demande d’autorisation → bandeau `AUTORISATION REQUISE` ; toucher `FERMER` → le bandeau disparaît localement, OpenCode garde la demande ouverte et aucune approbation n’est envoyée.
9. **Répétition** : laisser le même événement se répéter → pas de nouvelle notification ; après résolution puis nouvel événement → nouvelle notification.
10. **MANUAL** : vérifier l’absence de bascule automatique et l’affichage discret des notifications sur Crypto/Weather.
11. **BUDDY ONLY** : vérifier que Buddy reste affiché au repos et pendant les tâches ; sélection manuelle puis nouvelle activité → Buddy revient.
12. **Persistance des modes** : choisir AUTO, MANUAL puis BUDDY ONLY, redémarrer entre chaque → mode restauré depuis la NVS.
13. **Métriques** : vérifier `DUREE`, `TOKENS`, `SESS`, `OUTILS` et l’état USB avec de vraies données bridge ; vérifier `--` lorsque le bridge est absent.
14. **Tactile** : bouton de mode sur Buddy et dans `Applications`, bouton `FERMER` du bandeau, navigation `APPS`/`DIAG`/`Retour`.
15. **Expressions** : parcourir les états réels (`idle`, `thinking`, `working`, `generating`, `permission_required`, `user_input_required`, `compacting`, `retrying`, `error`, `success`, `interrupted`) et vérifier lisibilité, formes, clignotement et absence de scintillement ; tester le mode calme.
16. **USB** : débrancher/rebrancher le CH340 en pleine tâche et au repos ; vérifier timeout 6 s, reconnexion, ACK/heartbeat et absence de boucle de reset.
17. **Réseau** : vérifier que les cours crypto continuent pendant les bascules Buddy et qu’une notification n’interrompt pas la tâche réseau.
18. **Endurance/mémoire** : surveiller heap/pile et reset watchdog sur plusieurs heures ; comparer aux seuils de `docs/phase-1-2.md`.
19. **LOLIN** : vérifier que la cible historique reste inchangée (cycle GIF/crypto/météo/horloge).
