# OpenCode-Buddy — prise en charge de la NiceMCU sur USB CH340

Rapport du 17 décembre 2026 · Linux · [OpenCode-Buddy, révision c4322eb](https://github.com/punix81/OpenCode-Buddy/tree/c4322eb) · Buddy-eye, révision `36036c9`

## Décision proposée

**Corriger la sélection du port côté OpenCode-Buddy.** Le bridge actuel sait déjà utiliser le port de la NiceMCU quand il est indiqué explicitement. Pour une prise en charge durable, proposer le CH340 dans le diagnostic, permettre à l’utilisateur de le choisir une fois et mémoriser son choix dans la configuration du bridge. Conserver la découverte automatique actuelle des ESP32-C3.

Le blocage observé précède tout échange avec le firmware. Aucune modification du plugin, du protocole NDJSON v1 ou du firmware NiceMCU n’est justifiée à ce stade. La liaison réelle reste à valider après configuration.

## Diagnostic confirmé

| Observation sur le poste | Interprétation |
|---|---|
| NiceMCU détectée sur `/dev/ttyUSB0`, identifiant USB `1a86:7523` | Linux voit le convertisseur CH340. |
| Service utilisateur `opencode-buddy.service` activé et en cours, plugin référencé par OpenCode | Le superviseur fonctionne. Cela ne garantit pas une session série. |
| Journal du service, environ toutes les 30 secondes — `live failed: no Espressif USB device found` | Le processus de liaison quitte pendant la découverte puis le superviseur réessaie. |
| Aucun processus sur le port lors du contrôle | Le bridge n’avait pas ouvert la NiceMCU. |

Dans [bridge/src/device/discovery.ts](https://github.com/punix81/OpenCode-Buddy/blob/c4322eb/bridge/src/device/discovery.ts), `DeviceDiscovery.list()` ne retient que `303a:1001`. La NiceMCU est donc exclue avant la négociation. Dans `select()`, un `port` explicite est prioritaire et contourne ce filtre. Renseigner seulement `deviceSerial` ne résout pas ce cas.

La météo peut fonctionner pendant que Buddy reste hors ligne. La première utilise le Wi-Fi, le second reçoit les événements du plugin via le bridge USB.

## Solution disponible dans la version installée

1. Identifier le fichier lu par le service. Sur Linux, [config.ts](https://github.com/punix81/OpenCode-Buddy/blob/c4322eb/bridge/src/config.ts) consulte dans l’ordre `BUDDY_CONFIG`, `config.local.json` dans le répertoire de travail puis `$XDG_CONFIG_HOME/opencode-buddy/config.json` ou, par défaut, `~/.config/opencode-buddy/config.json`. Le service observé travaille dans le dossier personnel. Ce fichier est distinct de la configuration OpenCode et du fichier sur microSD.
2. Vérifier que le lien ci-dessous désigne bien la NiceMCU. Ce chemin a été observé sur le poste. Son libellé générique ne distingue pas forcément deux CH340 identiques. En cas d’ambiguïté, identifier le connecteur physique avec `/dev/serial/by-path/` et conserver ce connecteur.
3. Sauvegarder le fichier existant puis fusionner ces paramètres en conservant les autres réglages. Si le fichier est absent, ce bloc suffit.

```json
{
  "port": "/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0",
  "autoDetect": false,
  "baudRate": 115200
}
```

4. Fermer tout moniteur série, puis relancer uniquement le service utilisateur. L’ouverture du port peut redémarrer la carte.

```bash
systemctl --user restart opencode-buddy.service
journalctl --user -u opencode-buddy.service -n 30 --no-pager
```

Ne pas lancer un deuxième bridge en parallèle. Pour un téléversement PlatformIO, arrêter temporairement le service avec `systemctl --user stop opencode-buddy.service`, puis le relancer avec `systemctl --user start opencode-buddy.service`.

**Retour arrière** — Restaurer le fichier sauvegardé ou retirer les paramètres ajoutés et rétablir leurs valeurs initiales, puis redémarrer le service. Un port explicite reste prioritaire même si `autoDetect` revient à `true`.

## Évolution à intégrer dans OpenCode-Buddy

| Composant du dépôt | Modification proposée |
|---|---|
| `bridge/src/device/discovery.ts` | Séparer l’inventaire USB de la sélection automatique. Signaler `1a86:7523` comme adaptateur compatible à confirmer. Garder `303a:1001` comme seul choix automatique par défaut. Ne jamais ouvrir tous les ports pour les sonder. |
| `bridge/src/cli/doctor.ts` et `doctor-device.ts` | Contrôler d’abord le port configuré, résoudre les liens Linux et vérifier les droits sans ouvrir le port. Aujourd’hui, une liste Espressif vide déclenche un avertissement même avec un port explicite valide. Distinguer port absent, accès refusé, adaptateur à sélectionner et négociation non vérifiée. Masquer les numéros de série dans les rapports. |
| Configuration et assistant d’installation | Proposer une sélection explicite, par exemple « NiceMCU / CH340 », afficher les chemins disponibles et enregistrer le choix dans la clé existante `port`. Conserver les autres paramètres. Prévoir une action pour revenir à la détection ESP32-C3. |
| `bridge/src/cli/live.ts`, `common.ts`, `transport/serial.ts` et `bridge.ts` | Réutiliser le verrou IPC, la reconnexion et la négociation existants. Vérifier le retour sur le port choisi après débranchement. Attendre un `hello` valide avant toute donnée de session. Éviter les bascules DTR/RTS répétées. |
| Documentation et paquet distribué | Documenter le diagnostic et le partage du port avec PlatformIO. Reconstruire puis installer le paquet pour tester le service réel, qui exécute la copie installée de `bridge/dist`. Une modification du clone seul ne met pas le service à jour. |

**Pourquoi demander une sélection initiale ?** L’identifiant CH340 décrit le convertisseur USB. D’autres appareils utilisent le même identifiant. Les ouvrir automatiquement risque de les réinitialiser ou de monopoliser leur port. En l’absence du port choisi, attendre son retour sans basculer sur un autre adaptateur.

## Recette et critères d’acceptation

| Cas | Résultat attendu |
|---|---|
| ESP32-C3 seul, puis ESP32-C3 et CH340 sans sélection | Le comportement automatique existant reste inchangé. |
| Un ou deux CH340 sans configuration | Le diagnostic propose une sélection. Aucun port CH340 n’est ouvert spontanément. |
| NiceMCU choisie, port présent et accessible | Le bridge reçoit `hello`, termine la négociation et maintient la liaison au-delà de six secondes. Le message `USB / EN ATTENTE DU BRIDGE` disparaît. |
| Bridge connecté mais `USB / OPENCODE HORS LIGNE` | Vérifier le plugin et sa connexion IPC. Déclencher une vraie session OpenCode et observer les changements d’expression. |
| Carte absente au démarrage, puis branchée ou renumérotée | Le service retrouve la carte via le lien configuré et renvoie un état complet sans intervention. |
| Port occupé, droits insuffisants ou périphérique sans `hello` valide | Le diagnostic identifie l’étape en échec. Aucune donnée de session n’est transmise au périphérique non confirmé. |
| Téléversement puis redémarrage du service | PlatformIO obtient le port, puis Buddy se reconnecte sans boucle de réinitialisation. |

## Vérifications effectuées et limites

Sur la copie installée, une énumération simulée avec le seul identifiant `1a86:7523` reproduit l’erreur. Le même test avec le JSON proposé sélectionne le chemin attendu. Les trois fichiers de tests existants passent sur le clone local.

```bash
cd bridge
node --import tsx --test test/config.test.ts test/discovery.test.ts test/doctor-device.test.ts
```

Ces vérifications n’ouvrent aucun port. Ajouter les cas CH340 aux tests de découverte et de diagnostic, puis exécuter la recette physique. Aucun réglage du poste, fichier du dépôt OpenCode-Buddy ou firmware n’a été modifié pour ce rapport.
