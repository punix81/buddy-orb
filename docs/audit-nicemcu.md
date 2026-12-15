# Stabilisation NiceMCU du 15 décembre 2026

Base `feat/nicemcu-cyberpunk` à `81feb4eb1fcfe96b8f05dfd4e6ab0bc5f03c5b93`. Contrôles Windows et Ubuntu WSL, sans écriture sur carte.

## Constats et décisions

- F01. Le profil PlatformIO omettait le drapeau et le header choisissait le diagnostic. Le profil NiceMCU force désormais le tableau de bord. Le montage SD et le tactile restent dans setup. Les deux boutons et les erreurs SD existaient déjà.
- F02. Le rendu conservait déjà les dernières bougies après échec, sans expiration. Une file de longueur un pouvait perdre un succès suivi d’une erreur pendant le diagnostic. La tâche transmet désormais le dernier historique complet avec son état. Le lecteur valide les 48 lignes avant remplacement. Le cache expire après quatre périodes de 30 minutes depuis la clôture. La tâche réserve les 30 dernières secondes avant le prochain cours et partage la pause Retry-After avec les cours. Un appel déjà lancé ne peut pas être préempté.
- F03. Le démarrage était mémorisé avant les allocations. La boucle graphique est seule propriétaire du démarrage. Elle libère les files en cas d’échec et réessaie après 30 secondes sur le tableau de bord. Le réseau démarre dans la tâche après création des trois files. Le rendu reçoit des copies. La configuration reste immuable après préparation.
- F04. La météo passait en clair et des traces exposaient lieu, coordonnées, IP et quantités. La météo attend NTP et utilise les racines ISRG existantes. Les connexions TLS 1.2 aux deux domaines ont réussi sous WSL avec ces seules racines.

## Revue complémentaire et limites

- Le total CHF additionne les produits cours × quantité lorsque les deux actifs sont disponibles. Un total non fini ou un cours expiré invalide le total. Les prix utilisent les dates source. Les temporisations utilisent des différences non signées.
- Le tampon commun de 6 144 octets plus le zéro terminal borne les corps HTTP, y compris en transfert segmenté. Il suppose un seul client actif. Les deux sondes OHLC publiques ont répondu HTTP 200 avec 48 lignes chacune (BTC 2 305 octets, ETH 2 283). Une réponse plus grosse sera refusée. ArduinoJson, TLS et les en-têtes HTTP utilisent encore le heap. La taille du JSON sur SD reste à surveiller.
- Les tests natifs injectent des échecs de files, tâche et statuts HTTP. Ils ne reproduisent ni l’ordonnanceur ni les délais réels du transport. La pile réseau reste à 16 384 octets. Relever son minimum libre, le heap minimum et le plus grand bloc après plusieurs cycles HTTPS. La mesure du bloc est ponctuelle.
- Vérifier sur carte le démarrage hors ligne, le retour DIAG/DASH, la perte Wi-Fi, le tactile et le scintillement en animation, puis le retrait SD. La sonde SD peut être retardée par HTTPS. Le diagnostic conserve le statut initial. Redémarrer pour recharger la configuration.
- Sur LOLIN, vérifier météo, NTP et retour aux GIF. Les attentes synchrones de la LOLIN peuvent retarder le tactile. Tester plusieurs heures sans redémarrage watchdog avant fusion.
