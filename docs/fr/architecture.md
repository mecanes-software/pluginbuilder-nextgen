# Architecture

## 1. Objectifs et contraintes

Plugin Builder Next Gen est une application de bureau locale qui automatise les
builds de plugins Unreal Engine. Sa conception suit quelques contraintes :

1. **Pas de serveur** : tout est stocké dans les données applicatives de
   l'utilisateur.
2. **Pas de threads de travail** : le travail long est confié à `QProcess`, de
   façon asynchrone. La boucle d'événements reste réactive sans introduire
   d'état mutable partagé.
3. **Concurrence bornée** : plusieurs plugins peuvent builder en même temps,
   mais un plugin ne lance jamais deux versions d'Engine simultanément. Le
   parallélisme vaut 1 par défaut ; il est configurable lorsque la machine et le
   flux de travail le justifient.
4. **Entrées défensives** : les files de jobs peuvent être importées depuis une
   autre machine et sont traitées comme non fiables.
5. **Persistance récupérable** : un crash ou un disque plein ne doit pas
   détruire silencieusement la file.

## 2. Couches

Le projet est séparé en une bibliothèque de logique métier et une couche
d'adaptateurs QML.

| Couche | Emplacement | Dépend de | Responsabilité |
|---|---|---|---|
| **PbCore** | `App/core/` | Qt Core | Modèle de tâches, ordonnancement, exécution, commande UAT, parsing, registre UE, logs, packaging |
| **Adaptateurs** | `App/*.h`, `App/*.cpp` | PbCore + Qt Quick | Propriétés et modèles exposés au QML, stockage, réglages, mise à jour |
| **Interface** | `PluginBuilderNextGenContent/` | Adaptateurs via propriétés de contexte | Rendu et interaction uniquement |

`PbCore` est une bibliothèque statique (`PbCore`) construite par
`App/core/CMakeLists.txt`. Les adaptateurs et les tests la lient directement.
Rien dans `PbCore` n'inclut Qt Quick ou QML.

## 3. Carte des composants

| Composant | Couche | Responsabilité | Fichier clé |
|---|---|---|---|
| `TaskScheduler` | core | Fait tourner jusqu'à N plugins en parallèle, par priorité ; rejoue les courses perdues UAT ; annulation et pause | `core/exec/TaskScheduler.*` |
| `ITaskRunner` | core | Exécuteur abstrait d'une tâche ; couture de test | `core/exec/ITaskRunner.h` |
| `ProcessTaskRunner` | core | Un `QProcess` + un pipeline de packaging par tâche ; arrêt courtois puis forcé | `core/exec/ProcessTaskRunner.*` |
| `UatCommandBuilder` | core | Traduction pure d'une `BuildTask` en invocation `RunUAT.bat BuildPlugin` | `core/exec/UatCommandBuilder.*` |
| `OutputParser` | core | Progression, sévérité et diagnostics compilateur depuis la sortie UAT | `core/exec/OutputParser.*` |
| `BuildTask` | core | Unité atomique : un plugin × une version UE, toutes plateformes en un appel | `core/model/BuildTask.*` |
| `JobExecution` | core | Agrège les statuts et la progression des tâches en statut de job | `core/model/JobExecution.*` |
| `BuildTypes` | core | Enums et types valeur ; clés stables pour le JSON | `core/model/BuildTypes.*` |
| `UnrealInstallRegistry` | core | Liste d'installations Engine à l'exécution, persistance JSON | `core/config/UnrealInstallRegistry.*` |
| `UnrealDetector` | core | Découverte via manifeste Launcher, registre et dossiers conventionnels | `core/config/UnrealInstallRegistry.*` |
| `PlatformSupport` | core | Vérification préalable des plateformes manifestement indisponibles | `core/config/PlatformSupport.*` |
| `JobLogWriter` | core | Fichier journal complet par job, indépendant du modèle mémoire plafonné | `core/io/JobLogWriter.*` |
| `PostBuildPipeline` | core | Valider, nettoyer, archiver et livrer un package UAT | `core/post/PostBuildPipeline.*` |
| `IArchiver` / `SystemZipArchiver` | core | Sélection et vérification du backend de compression | `core/post/*` |
| `BuildQueue` | adaptateur | Façade QML ; possède modèle, stockage, ordonnanceur, journal et exécutions | `App/buildqueue.*` |
| `BuildJob` | adaptateur | Données du job, propriétés, sérialisation JSON | `App/buildjob.*` |
| `BuildJobModel` | adaptateur | `QAbstractListModel` des jobs ; rôles pour QML | `App/buildjobmodel.*` |
| `JobStorage` | adaptateur | Persistance JSON atomique avec écritures regroupées | `App/jobstorage.*` |
| `LogModel` | adaptateur | Journal en direct, filtrage par job, plafond FIFO | `App/logmodel.*` |
| `DiagnosticModel` | adaptateur | Erreurs compilateur extraites du journal, filtrables par job | `App/diagnosticmodel.*` |
| `SettingsManager` | adaptateur | QSettings, registre Engine, dossier de logs, parallélisme, détection | `App/settingsmanager.*` |
| `UnrealInstallModel` | adaptateur | Modèle de liste en lecture seule sur le registre | `App/unrealinstallmodel.*` |
| `UpdateChecker` | adaptateur | Vérification des releases GitHub via QApi | `App/updatechecker.*` |
| `main.cpp` | adaptateur | Graphe d'objets, traducteur, propriétés de contexte QML | `App/main.cpp` |

```mermaid
classDiagram
    class BuildQueue {
      +model: BuildJobModel
      +addJob()
      +startQueue()
      +buildNow()
      +cancelJob()
      +pauseQueue()
    }
    class TaskScheduler
    class ProcessTaskRunner
    class UatCommandBuilder
    class PostBuildPipeline
    class JobExecution
    class JobStorage
    class JobLogWriter
    class SettingsManager
    class UnrealInstallRegistry

    BuildQueue --> BuildJobModel
    BuildQueue --> JobStorage
    BuildQueue --> TaskScheduler
    BuildQueue --> JobLogWriter
    BuildQueue --> SettingsManager
    TaskScheduler --> ProcessTaskRunner
    ProcessTaskRunner --> UatCommandBuilder
    ProcessTaskRunner --> PostBuildPipeline
    TaskScheduler --> JobExecution
    SettingsManager --> UnrealInstallRegistry
```

## 4. Modèle job et tâche

### Job

Un job est l'unité visible par l'utilisateur :

- nom et version ;
- chemin du `.uplugin` ;
- dossier de sortie ;
- liste des versions UE ;
- liste des plateformes cibles ;
- profil de build (`Production` → `-Rocket`, `Debug` → sans `-Rocket`) ;
- priorité (`Normal`, `High`, `Urgent`) ;
- options de packaging (`optFAB`, `optZIP`, `optCleanInter`, `optCleanBin`,
  `optValidation`) ;
- statut, progression, message et dernier chemin de sortie.

Un job ne correspond **pas** à une seule invocation UAT lorsque plusieurs
versions d'Engine sont sélectionnées.

### Tâche

`pb::BuildTask` est un build atomique :

```text
taskId, jobId, jobName, jobVersion
pluginPath, outputRoot, ueVersion, enginePath, platforms
profile, options, priority
```

Un job avec `UE 5.4, 5.5` et `Win64, Linux` produit **deux** tâches, pas quatre.
`BuildPlugin` d'UAT compile les modules partagés une fois et package toutes les
plateformes passées via `-TargetPlatforms=Win64+Linux` dans une seule
arborescence, ce qui est aussi la structure attendue par FAB. Découper par
plateforme recompilerait tout deux fois et produirait deux packages
incompatibles.

Chaque tâche reçoit un `stagingDir()` distinct contenant le nom du plugin, sa
version, la version d'Engine et un identifiant court. Deux tâches d'un même job
n'écrivent donc jamais dans le même dossier, ce qui rend l'exécution parallèle
sûre sans verrou.

### Statut du job

`pb::JobExecution` dérive le statut du job depuis ses tâches ; aucun callback de
tâche ne fixe directement le statut du job.

| Statut | Signification |
|---|---|
| `queued` | en attente d'un emplacement libre |
| `building` | au moins une tâche tourne |
| `done` | toutes les tâches ont réussi |
| `failed` | toutes les tâches ont échoué |
| `partial` | résultat mixte : certaines ont réussi, d'autres échoué ou été annulées |
| `cancelled` | toutes les tâches ont été annulées |

La progression est la moyenne des tâches : un job à deux versions dont une
tâche est à 100 % et l'autre à 0 % affiche 50 %. Une tâche réussie compte pour
100 ; une tâche en échec ou annulée garde son dernier pourcentage, de sorte que
la barre ne recule jamais.

```mermaid
stateDiagram-v2
    [*] --> queued
    queued --> building: première tâche démarrée
    building --> building: tâche finie, reste > 0
    building --> done: toutes les tâches ont réussi
    building --> failed: toutes les tâches ont échoué
    building --> partial: résultat mixte
    building --> cancelled: toutes annulées
    done --> queued: relancer
    failed --> queued: réessayer
    partial --> queued: réessayer
```

## 5. Ordonnancement

`TaskScheduler` est le moteur de concurrence. Il n'utilise **aucun thread** :
chaque runner possède son propre `QProcess`, et la boucle d'événements Qt les
multiplexe.

### Emplacements

Un emplacement tient un **plugin**, pas une tâche. Avec `maxParallelJobs = 3`,
trois plugins buildent côte à côte, chacun enchaînant ses versions d'Engine. Un
plugin redevient éligible dès que sa version courante se termine.

Cela évite les deux formes de contention mesurées sous Windows :

- deux exécutions UAT depuis la même installation d'Engine entrent en collision
  sur le mutex nommé d'AutomationTool (2 min 15 s d'un emplacement à attendre) ;
- deux plugins sur des versions d'Engine différentes peuvent se disputer
  l'assembly de règles partagée d'UnrealBuildTool.

`ProcessTaskRunner` passe aussi `-WaitForUATMutex` à UAT : un build lancé en
dehors de l'application est attendu plutôt que tué.

### Priorité

Les tâches en attente sont triées par priorité décroissante avec un tri
**stable**, donc à priorité égale l'ordre d'insertion est conservé (FIFO). La
priorité ne préempte jamais une tâche déjà démarrée : tuer un UAT en cours pour
en lancer un plus urgent gâcherait le travail déjà effectué.

### Nouveaux essais

Une tâche en échec n'est rejouée que si le runner la marque `retryable`. Ce
drapeau est posé lorsqu'UAT a perdu la course sur le dossier BuildRules partagé
— un échec sur lequel l'utilisateur ne peut rien. `maxAttempts` vaut 3 par
défaut ; `retryDelayMs` vaut 0. Un échec de compilation ordinaire n'est jamais
rejoué.

### Annulation et pause

- `cancelJob(jobId)` retire les tâches en attente de ce job, demande l'arrêt de
  ses tâches actives et laisse tous les autres jobs intacts.
- `cancelAll()` arrête tout.
- `setPaused(true)` empêche le démarrage de nouvelles tâches mais laisse les
  tâches en cours finir.
- Un processus annulé est rapporté comme `Cancelled`, jamais `Failed`, même si
  un processus tué sort avec un code non nul.

L'arrêt est d'abord courtois : `terminate()`, puis `kill()` après un délai de
grâce de 5 secondes, pour qu'UAT puisse nettoyer ses compilateurs enfants.

## 6. Pipeline de packaging

Une fois UAT terminé avec succès, `ProcessTaskRunner` confie le dossier de
staging à `PostBuildPipeline` :

1. **Valider** (avant UAT, si `optValidation` est actif) : le `.uplugin` existe,
   se parse en JSON et contient les champs nécessaires à UAT.
2. **Vérifier que le package existe** : un code de sortie 0 sans dossier de
   sortie est un échec, pas un succès.
3. **Supprimer `Intermediate/`** si demandé ; s'arrêter au premier échec.
4. **Supprimer `Binaries/`** si demandé ; s'arrêter au premier échec.
5. **Refuser un package vide** : tout nettoyer puis zipper du vide est signalé
   comme une erreur avec un message actionnable.
6. **Archiver** si demandé. L'archive est écrite sous le dossier de sortie en
   `<packageName>.zip` ; le dossier de staging n'est supprimé qu'après
   vérification de l'archive.
7. **Livrer** : sans ZIP, le dossier de staging est le résultat.

Si aucun archiveur n'est disponible, le package est conservé en dossier et le
job réussit avec un avertissement. Une compression ratée ne supprime jamais un
build réussi.

Les cinq options de packaging sont indépendantes. La case **Prepare for FAB**
est un confort d'interface : la cocher coche ZIP, « Delete Intermediate » et
« Delete Binaries » (voir `MainScreen.qml`) ; décocher ensuite l'une d'elles est
respecté par le pipeline. Il n'y a aucun forçage caché côté C++.

## 7. Journalisation

Deux journaux existent pour deux usages différents :

| Journal | Plafond | Rôle |
|---|---|---|
| `LogModel` | configurable, FIFO | Panneau en direct ; rapide, borné, filtrable par job |
| `JobLogWriter` | aucun | Fichier complet par job, conservé après le build |

Le modèle mémoire jette ses plus anciennes lignes quand un build bavard atteint
le plafond — précisément là où se trouve d'ordinaire la première erreur. Le
fichier garde tout ce qu'UAT a dit.

Les fichiers sont nommés :

```text
<AppData>/logs/<nomJobAssaini>_<yyyyMMdd-HHmmss>_<jobId8>.log
```

Chaque exécution démarre un nouveau fichier. Une ligne d'en-tête rappelle le nom
du job et l'heure de début ; chaque ligne est `[hh:mm:ss] [LEVEL] message`. Les
fichiers de plus de 30 jours sont élagués au démarrage.

## 8. Contrôle des processus et progression

- `QProcess` s'exécute de façon asynchrone ; l'interface n'est jamais bloquée.
- `stdout` et `stderr` sont fusionnés pour conserver l'ordre d'UAT. La sévérité
  vient du contenu de la ligne, jamais du flux d'arrivée.
- `OutputParser` mappe le compteur `[X/Y]` d'UAT sur 0–85 % ; le packaging
  utilise les 15 % restants. UAT redémarre son compteur à chaque plateforme : le
  runner compte les cycles et les répartit sur le nombre de cibles, en bornant
  la progression pour qu'elle ne recule jamais.
- `OutputParser` reconnaît aussi les diagnostics MSVC/Clang et le message de
  verrou BuildRules partagé.

## 9. Persistance

`JobStorage` écrit `jobs.json` avec `QSaveFile` (fichier temporaire + commit
atomique). Les écritures sont regroupées sur 300 ms pour qu'éditer un champ ne
resérialise pas toute la file à chaque frappe. `flush()` est appelé à la
destruction.

Au chargement, un job resté en `building` lors d'une session interrompue est
remis à `queued` avec un message explicatif, afin de pouvoir le relancer sans le
recréer.

Les réglages sont dans `QSettings` ; le registre Engine est un document JSON
compact sous `unreal/installs`. Voir [Configuration](configuration.md).

## 10. Règles de conception

- QML ne crée jamais de `QProcess`, ne parse pas de fichier de file et n'écrit
  pas de réglages.
- `BuildQueue` est le seul propriétaire de la comptabilité job/tâche.
- `TaskScheduler` possède la concurrence, les nouveaux essais et l'annulation.
- `ProcessTaskRunner` possède un processus et un pipeline de packaging.
- `UatCommandBuilder` est le seul endroit qui connaît la ligne de commande UAT.
- `JobStorage` est le seul écrivain de `jobs.json`.
- `SettingsManager` est le seul propriétaire de `QSettings` et du registre
  Engine.
- `JobLogWriter` est le seul écrivain des journaux par job.
- Les nouveaux statuts sont ajoutés à `pb::JobStatus` / `pb::TaskStatus` et
  traités par `JobExecution` et `BuildQueue`.
