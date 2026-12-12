# Sécurité et limites

## 1. Modèle de menace

Plugin Builder Next Gen est une application de bureau locale, mono-utilisateur.
Elle n'expose aucun service réseau. Les frontières de confiance pertinentes
sont :

| Frontière | Niveau de confiance | Exemples |
|---|---|---|
| QML → invokables C++ | interface fiable, valeurs non fiables | chemins, listes de cibles, noms |
| Fichier de file importé | **non fiable** | `queue.json` reçu d'une autre machine |
| `jobs.json` sur disque | non fiable après édition externe | fichier édité à la main ou corrompu |
| Réglages (`QSettings`) | utilisateur local / autres applications | chemins Engine, défauts |
| Installation Unreal Engine | chaîne d'outils locale fiable | `RunUAT.bat`, `AutomationTool` |
| Source du plugin | fiable par le développeur, mais son `Build.cs` s'exécute au build | logique C# arbitraire |

## 2. Gestion de la ligne de commande

UAT est lancé ainsi :

```text
<engine>/Engine/Build/BatchFiles/RunUAT.bat
  BuildPlugin -Plugin=<chemin> -Package=<dossier> -TargetPlatforms=...
  [-Rocket] -VS2022 -Progress -WaitForUATMutex
```

`UatCommandBuilder` est pur et statique, et `ProcessTaskRunner` passe le
programme et la liste d'arguments à `QProcess::setProgram()` /
`setArguments()`. Il n'y a :

- aucun appel à `system()` ;
- aucune concaténation shell ;
- aucun guillemet manuel. `QProcess` effectue lui-même le quoting Win32 ;
  entourer une valeur de guillemets littéraux transmettrait ces caractères et
  casserait le chemin.

Le dossier de travail est celui de `BatchFiles`, et le dossier de staging est
créé par l'application. Les noms de plateformes sont des valeurs de type jeton
jointes avec `+` ; les doublons et entrées vides sont retirés.

### Validation préalable

`BuildQueue::validationProblems()` et
`PostBuildPipeline::validatePluginDescriptor()` attrapent les erreurs
actionnables avant de lancer UAT :

- le `.uplugin` existe, a la bonne extension, se parse en JSON et porte
  `FileVersion` ;
- un dossier de sortie est défini (ou un défaut est configuré) ;
- au moins une version d'Engine est sélectionnée et possède un engine
  configuré ;
- au moins une plateforme est sélectionnée et n'est pas manifestement
  indisponible sur cet hôte (`PlatformSupport`).

`PlatformSupport` est volontairement prudent : il rejette les plateformes Apple
sur un hôte non macOS et une cible Android dont `NDKROOT` est invalide, mais
laisse les plateformes inconnues à UAT. Être permissif ne fait que retrouver
l'ancien comportement ; être strict bloquerait des builds qui auraient réussi.

## 3. JSON non fiable

`JobStorage::importFromFile()` et `load()` parsent le document et construisent
les objets `BuildJob` via `BuildJob::fromJson()`, qui fournit des défauts pour
les clés absentes et n'accepte que les champs qu'il connaît. Un document
malformé est signalé via `loadError()` et donne une liste vide.

`importFromFile()` ne remplace le modèle que si au moins un job a été parsé. Un
fichier corrompu, vide ou illisible n'efface donc jamais la file actuelle.

Limites et non-objectifs actuels :

- il n'y a pas de plafond explicite de taille de fichier ou de nombre de jobs
  dans le lecteur ; les imports sont des fichiers locaux déclenchés par
  l'utilisateur. Une passe de durcissement future devrait ajouter les deux ;
- les identifiants manquants ou dupliqués ne sont pas régénérés par le lecteur ;
  l'id vient du fichier ;
- la file est écrite avec `QSaveFile` (fichier temporaire + commit atomique) et
  `cancelWriting()` en cas d'écriture partielle, pour qu'un crash ne laisse pas
  un `jobs.json` tronqué.

## 4. Gestion des ZIP

L'application **crée** des archives ZIP ; elle ne les extrait jamais, donc Zip
Slip ne s'applique pas au code actuel. La création reste défensive :

- le dossier source doit exister et être un dossier ;
- un package vide est refusé avant compression ;
- les entrées de premier niveau sont listées explicitement au lieu de passer
  `.`, pour que l'Explorateur Windows affiche correctement le contenu ;
- sous Windows, l'archiveur est `%SystemRoot%/System32/tar.exe`, résolu depuis le
  dossier système plutôt que depuis `PATH` (un `tar` Git/MSYS peut ne pas écrire
  de ZIP) ;
- sur les autres plateformes, `bsdtar` est requis ;
- une compression ratée ou annulée supprime l'archive partielle ;
- le dossier de staging n'est supprimé qu'après la réussite d'une archive.

Si l'extraction est ajoutée un jour, elle devra valider chaque entrée :

- rejeter les chemins absolus, les lettres de lecteur, `..`, les ADS (`:`) et
  les noms réservés Windows ;
- canoniser la cible et exiger qu'elle reste sous la racine d'extraction ;
- rejeter les liens symboliques/jonctions sauf prise en charge explicite ;
- imposer des limites de taille et de nombre d'entrées.

## 5. Contrôle des processus

- `QProcess` s'exécute de façon asynchrone ; l'interface n'est jamais bloquée
  en attente d'UAT.
- L'annulation appelle d'abord `terminate()`, puis `kill()` après un délai de
  grâce de 5 secondes, pour qu'UAT nettoie ses propres compilateurs enfants.
- Un processus annulé est rapporté comme `Cancelled`, pas `Failed`, même si un
  processus tué sort avec un code non nul.
- `stdout` et `stderr` sont fusionnés pour qu'aucun flux ne soit perdu ni
  bufferisé sans limite. La sévérité est basée sur le contenu ; un
  avertissement sur stderr n'est pas un échec.
- `-WaitForUATMutex` fait attendre UAT derrière une autre instance
  d'AutomationTool au lieu de mourir sur le mutex nommé.
- Il n'y a pas de watchdog dans la version actuelle. Un UAT bloqué peut être
  annulé depuis l'interface.

## 6. Données locales

- Les logs contiennent des chemins de plugins, des chemins d'Engine et la sortie
  de build ; les traiter comme des données développeur avant de les partager.
- `QSettings` peut contenir des chemins locaux ; il ne contient aucun secret ni
  jeton.
- La vérification de mise à jour est l'unique requête réseau : un GET non
  authentifié sur l'API publique des releases GitHub, sans paramètre de requête
  ni identifiant. Aucune télémétrie n'est collectée.
- Les journaux sont élagués après 30 jours ; la file et les réglages sont
  conservés jusqu'à réinitialisation par l'utilisateur.

## 7. Non-objectifs

- **Pas un bac à sable.** Builder un plugin Unreal exécute son `Build.cs` ; un
  plugin malveillant peut exécuter du code arbitraire avec les privilèges de
  l'utilisateur. Ne builder que des plugins de confiance.
- **Pas un service multi-utilisateur.** Il n'y a ni authentification, ni
  autorisation, ni API distante.
- **Pas un gestionnaire de paquets généraliste.** Il orchestre UAT et un export
  ZIP facultatif.

## 8. Signaler une vulnérabilité

Merci de ne pas ouvrir d'issue publique pour un problème de sécurité. Contacter
les mainteneurs en privé (voir le profil du dépôt) avec :

- la version/le commit affecté ;
- les étapes de reproduction ;
- l'évaluation de l'impact ;
- une correction suggérée si disponible.

## 9. Checklist contributeur

- [ ] Toute nouvelle valeur externe est validée avant usage dans une ligne de
      commande.
- [ ] Aucun `system()` / concaténation shell.
- [ ] Les changements JSON restent compatibles avec les files existantes.
- [ ] La persistance utilise toujours `QSaveFile` et signale les échecs
      d'écriture.
- [ ] Les nouvelles opérations fichiers vérifient erreurs et chemins.
- [ ] Une annulation supprime la sortie partielle au lieu de laisser une archive
      corrompue.
- [ ] Les tests couvrent le chemin d'échec, pas seulement le cas nominal.
