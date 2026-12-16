# PUNIX CyberDesk — capacité et stabilité de la NiceMCU

**GO WITH RESERVATIONS** pour prototyper les trois applications. Deux points restent à valider avant intégration complète, la taille du binaire combiné et la stabilité sous charge pendant deux heures.

## Budget en octets

| Ressource | Valeur | Origine |
|---|---:|---|
| Flash physique | 4 194 304 | Lecture ROM esptool flash_id, identifiant 68:4016 |
| app0 et app1 | 1 310 720 chacune | Table de partitions générée, une image par emplacement |
| Flash PlatformIO | 1 074 405 | Production, 82,0 % |
| Image firmware.bin | 1 080 976 | Fichier généré, marge réelle de 229 744 dans app0 |
| RAM statique | 60 728 / 327 680 | Édition de liens, 18,5 % |
| Heap libre en fin de démarrage | À mesurer | Diagnostic setup |
| Heap minimum depuis le démarrage | 119 160 | Relevé matériel de phase 1.1 après les premières requêtes |
| Minimum propre à chaque requête HTTPS | À mesurer | Échantillonnage optionnel |
| Plus grand bloc libre | 110 580 | Relevé ponctuel de phase 1.1 après les historiques |
| Pile réseau | 16 384 réservés, 9 536 libres au minimum observé | Phase 1.1, consommation maximale observée de 6 848 |
| Pile interface | 8 192 réservés | Configuration Arduino, marge à mesurer |
| PSRAM | Présence physique inconnue | Profil standard sans détection, budget retenu de zéro |

La fenêtre matérielle précédente a duré 55 secondes. Les minima globaux et le plus grand bloc correspondent à des instants différents. Leur différence ne mesure pas la fragmentation. La RAM statique disponible au lien exclut les besoins dynamiques du Wi-Fi, de TLS et de FreeRTOS.

Les symboles ELF de `charts` et `saved` pèsent chacun 1 552 octets. Deux files contiennent chacune un historique de 776 octets. Les graphiques mobilisent donc 4 656 octets de données persistantes, hors structures de contrôle et alignement des files. Les temporaires de lecture et de décodage occupent chacun 776 octets dans les piles déjà réservées. Le rendu partage une bande de 1 452 octets et une ligne de 592 octets sur la pile. Le tampon HTTP commun occupe 6 168 octets statiques. ArduinoJson et TLS ont un coût dynamique supplémentaire.

Un écran RGB565 complet nécessiterait 153 600 octets contigus, au-delà du bloc observé. Conserver les bandes et le dessin partiel. Mesurer le coût incrémental des deux ports sur le binaire lié. Si la marge devient insuffisante, étudier deux emplacements OTA de 1,75 Mio en réduisant SPIFFS, après contrôle de ses usages, des offsets et de la migration des données. Conserver NVS et la partition de diagnostic. Le partitionnement actuel convient à la phase 1.2.

## Stabilité

- La tâche réseau sur le cœur 0 partage la priorité de la tâche de repos. Le partage du temps permet à IDLE0 de s’exécuter pendant les attentes actives de HTTPS. Le watchdog reste actif. Surveiller la latence réseau sous charge. Le cœur 1 conserve le tactile et l’affichage.
- Un seul client à la fois protège le tampon HTTP partagé. Les caches, les files de longueur un et les alertes sont bornés. Les objets locaux HTTP, TLS, JSON et Preferences ont une durée de vie limitée. Les allocations répétées peuvent fragmenter le heap. Le code et les relevés courts ne suffisent pas à exclure une fuite lente.
- Wi-Fi utilise la reconnexion automatique du cœur Arduino. Le firmware attend jusqu’à 5 s pour le Wi-Fi et 8 s pour NTP. Tester les pertes prolongées. Les cours réussis sont espacés de 5 min, les échecs de 30 s puis 10 min après trois échecs. La pause Retry-After est partagée. Une requête longue peut retarder le contrôle SD et le prochain cours.
- Expiration des cours après 15 min et des bougies après 2 h depuis la dernière clôture. Les historiques sont décalés et les cours prioritaires. Une réponse partielle conserve les dernières valeurs utilisables des actifs omis.
- Après redémarrage, seuls les réglages NVS persistent. Chaque seuil attend un premier cours valide. La source doit ensuite avancer. Les cours identiques en date et les instantanés en cache ne réarment aucune alerte. Pendant DIAG ou une saisie, le premier franchissement en attente par règle est conservé. Une notification retardée peut donc afficher un prix ancien. Une oscillation entre deux relevés peut passer inaperçue.

## Protocole de deux heures à exécuter sur carte

Compiler le diagnostic avec la commande suivante. Le second drapeau active la sonde PSRAM du cœur Arduino. Pour comparer à la production, utiliser uniquement le premier drapeau lors de l’essai d’endurance si la sonde détecte de la RAM externe.

```bash
PLATFORMIO_BUILD_FLAGS='-DBUDDY_MEMORY_DIAG=1 -DBOARD_HAS_PSRAM' pio run -e nicemcu-32s-dev
```

Le profil à deux drapeaux compile à 60 824 octets de RAM statique et 1 087 005 de Flash PlatformIO. Son exécution nécessite un téléversement manuel distinct avec les mêmes drapeaux. Une valeur PSRAM positive indique une mémoire initialisée. Zéro peut aussi signaler une erreur d’initialisation. Le profil standard se compile sans ces drapeaux.

Enregistrer le port à 115 200 bauds dès le démarrage, sans le rouvrir pendant l’essai. Les valeurs MEM sont en octets. Les lignes setup et ui donnent la marge de pile Arduino, spot et ohlc celle du réseau. Le minimum échantillonné couvre la requête et son traitement, à un intervalle visé de 10 ms pendant les passages de boucle. Des creux brefs peuvent échapper à la mesure. Le minimum global reste cumulatif.

| Temps | Manipulation et contrôle |
|---|---|
| Avant T0 | Enregistrer les seuils et masquer le portefeuille. Redémarrer, vérifier la persistance et l’absence de notification au premier cours. |
| 0–15 min | Laisser le tableau de bord actif. Relever setup, les deux historiques, puis la référence de heap au repos après stabilisation. |
| 15–35 min | Alterner fiches, œil, éditeur et DIAG. Tester annulation et désactivation. Surveiller les animations, la réactivité et les alertes. |
| 35–55 min | Couper le point d’accès pendant 20 min. Suivre les tentatives, CACHE, puis l’expiration des cours et l’absence d’alerte de cache. |
| 55–80 min | Rétablir le réseau. Attendre le prochain essai autorisé, vérifier la reprise des cours et des historiques et comparer les minima par requête. |
| 80–120 min | Répéter les parcours tactiles puis laisser au repos. Comparer aux relevés après échauffement à phase réseau équivalente. |

Critères proposés pour décision : zéro reset, watchdog, blocage ou échec d’allocation, reprise après retour réseau, marges de pile supérieures à 2 Kio et absence de baisse durable du heap ou du bloc maximal. Examiner toute baisse supérieure à 5 % sur trois relevés comparables. Calculer la tendance de `1 - bloc/heap` sur une même ligne, comme indicateur de dispersion. Rapporter séparément tout franchissement réel non observé pendant le test.

## Architecture à trois applications

Référence analysée dans le [clone OpenCode Buddy à c4322eb](https://github.com/punix81/OpenCode-Buddy/tree/c4322ebb3bd832c35093f2058cd4fd88fe7b6bcb).

1. **Crypto Dashboard** conserve calculs, préférences, cours et historiques. Extraire la cadence et les alertes du cycle graphique pour les maintenir en arrière-plan.
2. **OpenCode Buddy** reprend AnimationEngine, BuddyFace et StateManager pour clignements, regard et expressions de réflexion, travail, réussite, erreur et demande de permission. Adapter ui::Canvas au ST7789 paysage avec des zones redessinées à la demande. Conserver le plugin map.js pour les événements de session, outils et permissions, ainsi que le bridge TypeScript sur l’hôte pour IPC, réduction de l’état, filtrage, validation et transport.
3. **Clock & Weather** réutilise weather.cpp pour Open-Meteo et son cache, network.cpp pour Wi-Fi et NTP, logic.cpp et timezone_rules.h pour les fuseaux. Extraire de clock.cpp et render.cpp les mises à jour horaires et météo, puis adapter les coordonnées du cadran rond au paysage et remplacer les transitions bloquantes par des mises à jour périodiques.

Un gestionnaire tactile sur le cœur 1 possède l’écran et distribue les entrées à une seule vue active. Un sélecteur commun à trois entrées suspend la vue sortante et réutilise son espace de dessin. Les dialogues ont priorité sur la navigation. DIAG reste accessible comme outil de maintenance. Une file bornée de notifications conserve source, priorité, horodatage, dédoublonnage et expiration, avec fermeture tactile et sortie sonore optionnelle.

Un ordonnanceur réseau unique sur le cœur 0 sérialise cours, historiques et météo sur le tampon commun, avec délais par service et diffusion de copies. Préserver la priorité des cours et les quotas propres à chaque fournisseur.

Le transport série reste actif dans toutes les vues. Réutiliser ProtocolParser, FrameWriter, TxBuffer et les vecteurs de test v1. Adapter SerialManager, la découverte et le transport du bridge au CH340 de la NiceMCU. Tester DTR/RTS à l’ouverture et au rebranchement. Un propriétaire unique traite RX/TX à 115 200 bauds 8N1 avec files bornées, écritures partielles et abandon des trames trop longues jusqu’au prochain saut de ligne. NDJSON v1 limite chaque ligne à 2 048 octets, fin comprise. Prévoir hello, séquences, heartbeat, perte du lien après 6 s et resynchronisation par état complet. Isoler les logs du flux protocolaire et ignorer les messages ROM avant la négociation.
