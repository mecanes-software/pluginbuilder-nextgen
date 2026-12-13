# Backend (C++)

Cette page documente la couche C++ : `PbCore` dans
`PluginBuilderNextGen/App/core/` et les adaptateurs QML dans
`PluginBuilderNextGen/App/`.

## 1. Graphe d'objets

`main.cpp` construit :

```text
QApplication
├─ SettingsManager        (QSettings + registre UE + détection)
├─ LogModel               (journal en direct)
├─ DiagnosticModel        (diagnostics compilateur filtrés)
├─ BuildQueue             (façade QML)
│  ├─ BuildJobModel       (jobs)
│  ├─ JobStorage          (jobs.json)
│  ├─ TaskScheduler       (concurrence)
│  │  └─ ProcessTaskRunner × N
│  │     ├─ UatCommandBuilder
│  │     └─ PostBuildPipeline
│  └─ JobLogWriter        (journaux par job)
├─ UnrealInstallModel     (vue lecture seule du registre)
└─ UpdateChecker          (releases GitHub via QApi)
```

Les objets exposés au QML comme propriétés de contexte sont :

```cpp
engine.rootContext()->setContextProperty("buildQueue",      queue);
engine.rootContext()->setContextProperty("logModel",        logModel);
engine.rootContext()->setContextProperty("diagnostics",     diagnostics);
engine.rootContext()->setContextProperty("settingsManager", settings);
engine.rootContext()->setContextProperty("unrealInstalls",  unrealInstalls);
engine.rootContext()->setContextProperty("updateChecker",   updateChecker);
```

`main.cpp` installe aussi le traducteur avant de créer le moteur, pour que les
`qsTr()` soient résolus dès le premier rendu. Si aucun catalogue ne correspond à
la locale du système, rien n'est installé et l'anglais s'applique — c'est
volontaire.

## 2. Types du modèle PbCore

### `BuildTypes`

Enums et types valeur partagés :

- `JobStatus` : `Queued`, `Running`, `Succeeded`, `Failed`, `Cancelled`,
  `PartiallyFailed`.
- `TaskStatus` : `Pending`, `Running`, `Succeeded`, `Failed`, `Cancelled`.
- `Priority` : `Normal = 0`, `High = 1`, `Urgent = 2`.
- `BuildProfile` : `Production` (ajoute `-Rocket`), `Debug`.
- `LogLevel` : `Info`, `Warning`, `Error`, `Success`.
- `PackagingOptions` : `fabPreset`, `zip`, `cleanIntermediate`, `cleanBinaries`,
  `validate`, avec des accesseurs `effective*()` lus tels quels par le pipeline.

`toKey()` / `*FromKey()` sont l'unique point de conversion entre les enums et les
chaînes stables écrites dans `jobs.json` et lues par QML. Ils ne s'appellent
volontairement pas `toString`/`fromString` : QTest résout son formateur de
valeurs par recherche dépendante des arguments et capterait un `pb::toString`
libre.

### `BuildTask`

Un plugin × une version d'Engine. Champs : `taskId`, `jobId`, `jobName`,
`jobVersion`, `pluginPath`, `outputRoot`, `ueVersion`, `enginePath`, `platforms`,
`profile`, `options`, `priority`.

Helpers :

| Méthode | Signification |
|---|---|
| `packageName()` | `EOSAuth_UE5.4_v1.0` — partagé par le dossier et l'archive |
| `stagingDir()` | `outputRoot/.staging/<packageName>-<id8>` ; unique par tâche concurrente |
| `isValid()` | la tâche porte assez d'informations pour s'exécuter |
| `resourceKey()` | chemin Engine normalisé, pour raisonner sur le mutex UAT |

### `JobExecution`

Agrège les tâches d'un job. Elle enregistre le statut, la progression et le
démarrage de chaque tâche, puis dérive :

- `status()` : `Succeeded` seulement si toutes les tâches ont réussi ; `Failed`
  si toutes ont échoué ; `PartiallyFailed` pour un résultat mixte ; `Cancelled`
  si toutes les tâches terminées ont été annulées.
- `progress()` : moyenne des tâches ; une réussite compte pour 100, un échec ou
  une annulation garde son dernier pourcentage.
- `isComplete()` : toutes les tâches enregistrées ont terminé.
- `taskIds()`, `hasTask()`, `finishedTasks()`, `totalTasks()`.

## 3. Exécution PbCore

### `ITaskRunner` / `ITaskRunnerFactory`

Exécuteur abstrait d'une seule tâche. Chaque runner possède sa tâche et son
processus, et ne partage jamais d'état mutable avec un autre runner.

`Result` porte `taskId`, `jobId`, `status`, `exitCode`, `errorMessage`,
`producedPath` et `retryable`. Signaux : `progress(taskId, percent)`,
`logLine(taskId, level, message)` et `finished(result)`, émis exactement une
fois.

La factory est injectée dans l'ordonnanceur pour que les tests puissent utiliser
`FakeTaskRunner`.

### `TaskScheduler`

Fait tourner jusqu'à N plugins en parallèle, par ordre de priorité.

| Méthode | Rôle |
|---|---|
| `enqueue(task)` / `enqueue(list)` | Ajoute du travail ; un tri stable conserve le FIFO à priorité égale |
| `setMaxParallel(n)` | Borne [1, 8] ; augmenter démarre immédiatement les tâches en attente, diminuer ne tue jamais une tâche en cours |
| `setMaxAttempts(n)` | Borne [1, 5] ; seuls les échecs `retryable` sont rejoués |
| `setRetryDelayMs(ms)` | Délai avant un nouvel essai ; 0 rejoue de façon synchrone |
| `setPaused(bool)` | Empêche le démarrage de nouvelles tâches ; les tâches en cours finissent |
| `cancelTask(id)` | Annule une tâche, en attente ou en cours |
| `cancelJob(jobId)` | Annule toutes les tâches d'un job, sans toucher aux autres |
| `cancelAll()` | Annule tout |
| `activeCount()` / `pendingCount()` / `isIdle()` | Introspection |
| `taskCountForJob(jobId)` | Tâches en attente plus tâches en cours d'un job |

Signaux : `taskStarted`, `taskProgress`, `taskLog`, `taskFinished`, `idle`,
`activeCountChanged`, `pendingCountChanged`.

Points internes à connaître :

- `m_activeJobs` retient les plugins ayant une tâche en cours ; une seconde
  version du même plugin ne peut pas démarrer avant la fin de la première.
- `indexOfNextRunnable()` saute une tâche bloquée au lieu d'arrêter la file
  derrière elle, pour qu'un autre plugin démarre immédiatement.
- `m_attempts` et `m_retryPending` implémentent la comptabilité des nouveaux
  essais ; un job annulé n'est pas ramené par un nouvel essai en attente.
- `pump()` est protégé contre la réentrance, car un faux runner peut terminer de
  façon synchrone.

### `ProcessTaskRunner`

Un runner concret = un `QProcess` + un archiveur + un `PostBuildPipeline`. Rien
n'est partagé avec un runner voisin.

- `start(task)` valide le descripteur si demandé, crée le dossier de staging,
  construit l'invocation UAT avec `UatCommandBuilder::build()` et démarre le
  processus.
- `requestCancel()` pose le drapeau d'annulation, appelle `terminate()`, puis
  `kill()` après `gracePeriodMs` (5000 ms par défaut). Le statut du résultat est
  `Cancelled`.
- `onProcessFinished()` interprète le code de sortie, détecte la contention et
  démarre le pipeline de packaging en cas de succès.
- `reportBuildProgress()` mappe le pourcentage brut d'UAT sur 0–85 %, compte les
  redémarrages de compteur par plateforme et borne la valeur pour que la barre
  ne recule jamais.
- `setExtraArguments()` ajoute des arguments spécifiques à l'engine à chaque
  invocation.

`ProcessTaskRunnerFactory` crée les runners et applique les arguments
supplémentaires.

### `UatCommandBuilder`

Pur et statique : aucune E/S, aucun état. `build(task, extra)` retourne :

```text
program:   <engine>/Engine/Build/BatchFiles/RunUAT.bat
arguments: BuildPlugin
           -Plugin=<chemin brut du plugin>
           -Package=<dossier de staging brut>
           -TargetPlatforms=Win64+Linux
           [-Rocket pour Production]
           -VS2022
           -Progress
           -WaitForUATMutex
           [arguments supplémentaires]
workingDirectory: dossier de RunUAT.bat
```

Deux règles sont structurantes :

1. **UAT, pas UBT.** `BuildPlugin` est une commande d'AutomationTool. Viser
   `RunUBT.bat` produit une erreur de commande inconnue.
2. **Pas de guillemets écrits à la main.** `QProcess` protège chaque argument.
   Entourer une valeur de guillemets littéraux transmet ces caractères et UAT ne
   trouve plus le fichier.

`runUatPath()` tolère une racine d'engine, un chemin finissant déjà par
`RunUAT.bat`, ou un dossier `BatchFiles`. `targetPlatformsValue()` joint les
plateformes avec `+`, déduplique et retombe sur `Win64` si la liste est vide.

### `OutputParser`

Helpers statiques utilisés par `ProcessTaskRunner` :

| Helper | Rôle |
|---|---|
| `extractProgress(line)` | Lit le compteur `[X/Y]` d'UAT |
| `classify(line)` | Mappe une ligne sur `Info`, `Warning`, `Error` ou `Success` |
| `parseDiagnostic(line)` | Extrait fichier, ligne, colonne et message d'une sortie MSVC/Clang |
| `looksLikeContention(line)` | Détecte une course perdue sur le verrou BuildRules partagé |

La sévérité est basée sur le contenu ; un avertissement n'est jamais promu en
erreur parce qu'il est arrivé sur stderr.

## 4. Config, IO et post de PbCore

### `UnrealInstall` / `UnrealInstallRegistry` / `UnrealDetector`

Une installation est identifiée par sa chaîne de version. Elle porte un nom
d'affichage, la racine de l'Engine (`enginePath`), un drapeau `obsolete` et un
drapeau `autoDetected`. `isUsable()` vérifie que `RunUAT.bat` existe vraiment.

Le registre :

- `addOrUpdate()` traite la version comme identité : ajouter `5.4` deux fois met
  à jour au lieu de dupliquer ;
- `mergeDetected()` n'écrase jamais un chemin saisi à la main, il ne remplit que
  les manques ;
- `selectableInstalls()` exclut les entrées obsolètes ou inutilisables ;
- `toJson()` / `loadFromJson()` font l'aller-retour ; des données invalides
  donnent un registre vide plutôt qu'un crash ;
- `sortInstalls()` ordonne naturellement les versions, la plus récente en
  dernier.

`UnrealDetector` lit `LauncherInstalled.dat` d'Epic, les clés de registre par
version, et balaie les dossiers d'installation conventionnels.
`versionFromPath()` dérive `5.4` de `.../UE_5.4`.

### `PlatformSupport`

Vérification préalable des cibles manifestement impossibles. Sur un hôte non
macOS, les plateformes Apple sont rejetées avant le lancement d'UAT ; une cible
Android avec un `NDKROOT` invalide est nommée explicitement. Les plateformes
inconnues sont laissées à UAT — la vérification est volontairement prudente.

### `JobLogWriter`

Un fichier par job, ouvert à la première ligne, complété avec un tampon par
ligne, vidé et fermé à la fin du job. `beginJob()` démarre un nouveau fichier
pour une réexécution (il n'ajoute pas à la session précédente).
`pruneOlderThan(30)` est appelé au démarrage. `removeAllLogs()` supprime les
fichiers mais saute celui qu'un build en cours tient encore ouvert.

L'assainissement garde le nom du job utilisable comme nom de fichier : tout ce
qui sort de `[A-Za-z0-9._-]` devient `_`.

### `PostBuildPipeline`

Étapes, dans l'ordre :

1. Valider les options `Intermediate/` / `Binaries/`.
2. Vérifier qu'UAT a réellement produit le dossier de staging.
3. Supprimer `Intermediate/` si demandé.
4. Supprimer `Binaries/` si demandé.
5. Refuser d'archiver un package vide.
6. Compresser si demandé ; vérifier l'archive ; puis supprimer le dossier de
   staging.
7. Sans ZIP, conserver le dossier et le rapporter comme chemin produit.

`validatePluginDescriptor()` est une vérification statique préalable : le
fichier existe, a l'extension `.uplugin`, se parse en JSON et porte
`FileVersion`. Elle est utilisée à la fois par le runner avant UAT et par
`BuildQueue::validationProblems()`.

### Archiveurs

`SystemZipArchiver` utilise `%SystemRoot%/System32/tar.exe` sous Windows
(délibérément pas le `tar` du `PATH`, qui peut venir de Git/MSYS et ne pas
écrire de ZIP) et `bsdtar` ailleurs. `NullArchiver` signale l'indisponibilité de
façon asynchrone. Le pipeline se replie sur un dossier non zippé lorsqu'aucun
backend n'est pris en charge.

## 5. Adaptateurs

### `BuildJob`

Un `QObject` avec des `Q_PROPERTY`, utilisé depuis C++ et QML. C'est un objet de
données avec des setters protégés contre les changements inutiles.

| Propriété | Type | Notes |
|---|---|---|
| `id` | `QString` | UUID, constant après création |
| `name` | `QString` | nom du plugin |
| `version` | `QString` | version du plugin |
| `pluginPath` | `QString` | chemin du `.uplugin` |
| `distPath` | `QString` | dossier de sortie |
| `ueVersions` | `QStringList` | versions d'Engine à builder |
| `platforms` | `QStringList` | toutes passées dans un seul appel UAT |
| `buildProfile` | `QString` | `Production` ou `Debug` |
| `priority` | `QString` | `Normal`, `High`, `Urgent` |
| `optFAB` … `optValidation` | `bool` | options de packaging |
| `status` | `QString` | `queued`/`building`/`done`/`failed`/`partial`/`cancelled` |
| `progress` | `int` | 0–100 |
| `message` | `QString` | texte de statut court |
| `lastOutputPath` | `QString` | dossier ou archive du dernier succès |

`toJson()` écrit tous les champs ; `fromJson()` fournit des valeurs par défaut
pour les clés absentes (`optFAB`/`optZIP`/`optCleanInter`/`optValidation` valent
true, `optCleanBin` false, statut `queued`). `setOptFAB()` est un simple setter :
le preset FAB est appliqué par l'interface, pas caché dans le C++.

### `BuildJobModel`

`QAbstractListModel` avec un rôle par champ du job (`name`, `status`,
`progress`, `meta`, `ueVersionsStr`, `platformsStr`, `lastOutputPath`, …).

- `addJob(job)` recrée le parent, appelle `beginInsertRows()` et connecte les
  signaux.
- `removeJob(id)` trouve la ligne, appelle `beginRemoveRows()` et utilise
  `deleteLater()`.
- `replaceAll(jobs)` est utilisé par `JobStorage` au chargement/import.
- `connectJob()` émet `dataChanged()` avec les rôles précis affectés, pas un
  rafraîchissement global. `MetaRole`, `UeVersionsStrRole` et `PlatformsStrRole`
  sont mis à jour avec leurs listes sources.

### `BuildQueue`

Le seul objet backend que l'interface appelle pour les actions de file.

| Méthode | Rôle |
|---|---|
| `addJob(...)` → `QString` | crée et persiste un job ; retourne son id |
| `updateJob(...)` | met à jour un job éditable |
| `removeJob(id)` | annule + retire + persiste |
| `clearAll()` | annule tout, vide le modèle |
| `startQueue()` | met en file tous les jobs `queued` et reprend |
| `buildNow(id)` | met un job en file immédiatement et reprend |
| `pauseQueue()` / `resumeQueue()` | arrête/relance les nouveaux démarrages |
| `cancelJob(id)` / `cancelAll()` | annulation sans perturber les autres jobs |
| `isJobEditable(id)` | un job en file ou terminé est éditable ; un job en cours ne l'est pas |
| `validationProblems(...)` | une phrase par blocage, avant création du job |
| `openJobOutput(id)` | révèle le package/archive dans le gestionnaire de fichiers |
| `exportJobs(path)` / `importJobs(path)` | échange de file JSON |
| `logsFolder()` / `openLogsFolder()` / `clearLogs()` | emplacement et nettoyage des logs |
| `openJobLogFile(id)` | ouvre le journal complet du job |

Signaux : `runningChanged`, `activeCountChanged`, `pausedChanged`,
`maxParallelJobsChanged`, `jobAdded`, `jobRemoved`, `jobUpdated`,
`buildStarted`, `buildFinished`, `errorOccurred`, `statsChanged`,
`logsFolderChanged`.

Flux d'une tâche :

1. `submit(job)` appelle `planTasks()` → une `BuildTask` par version d'Engine.
2. Une nouvelle `JobExecution` est enregistrée ; les diagnostics du job sont
   effacés.
3. Les tâches sont mises en file ; `TaskScheduler` les démarre quand un
   emplacement et le plugin sont libres.
4. `onTaskStarted` passe le job à `building`, ouvre le journal à la première
   tâche et émet `buildStarted`.
5. `onTaskProgress` met à jour l'agrégat et la progression moyenne du job.
6. `onTaskLog` ajoute au `LogModel`, au fichier par job et (pour les erreurs et
   avertissements) au `DiagnosticModel`.
7. `onTaskFinished` met à jour l'exécution ; seul `isComplete()` finalise le
   job, ferme le journal, émet `buildFinished` et persiste.

Compteurs exposés au QML : `countBuilding`, `countQueued`, `countDone`,
`countFailed`.

### `JobStorage`

Persiste la file sous la forme :

```json
{ "jobs": [ { ... }, { ... } ] }
```

- `save(model)` programme une écriture après 300 ms (regroupe les éditions
  rapides).
- `flush()` force une écriture en attente ; appelé à la destruction.
- `writeNow()` utilise `QSaveFile` et `cancelWriting()` en cas d'écriture
  partielle, pour qu'un crash ne laisse pas un `jobs.json` tronqué.
- `load(model)` parse, remet les jobs `building` interrompus à `queued` et
  appelle `replaceAll()`.
- `importFromFile()` ne remplace le modèle que si au moins un job a été parsé ;
  un fichier corrompu ou vide n'efface jamais la file existante.
- `exportToFile()` écrit le même format vers un chemin choisi par l'utilisateur.

Le fichier vit dans `QStandardPaths::AppDataLocation/jobs.json`.

### `LogModel`

Modèle de stockage en ajout seul, plus un `QSortFilterProxyModel` exposé au QML :

- `appendLine(jobId, level, message)` avec un plafond FIFO (`setMaxEntries`).
- `setFilter(jobId)` / `clearFilter()` ; un filtre vide montre tout.
- `lineText(row)`, `allText()` (respecte le filtre actif), helpers de copie.
- `clear()` et `clearForJob()`.
- Rôles : horodatage, niveau, message, id du job, ligne formatée.

Les plus anciennes lignes sont jetées au plafond. L'historique complet est dans
le fichier par job, pas ici.

### `DiagnosticModel`

`OutputParser::parseDiagnostic()` récupère déjà fichier/ligne/colonne/message
depuis la sortie compilateur ; ce modèle les collecte pour que le panneau de
journal propose une vue **Errors**. C'est un proxy sur
`DiagnosticEntryModel` :

- `ingest(jobId, message)` stocke un diagnostic reconnu et retourne true.
- `setFilter(jobId)` / `clearFilter()`.
- `errorCount` compte les erreurs séparément des avertissements.
- `revealFile(row)` ouvre le dossier du fichier source fautif.
- Plafond : 500 entrées, bien en dessous du plafond du journal à dessein.

### `SettingsManager`

Possède `QSettings`, le `UnrealInstallRegistry` et la détection.

- API Engine : `enginePathForVersion`, `isVersionConfigured`,
  `availableUeVersions`, `availableUeDisplayNames`, `addUnrealInstall`,
  `removeUnrealInstall`, `setUnrealInstallObsolete`, `browseUnrealInstall`,
  `detectUnrealInstalls`, `detectUnrealInstallsAsync`.
- Logs : `logsPath`, `setLogsPath`, `browseLogsPath`, `resetLogsPath`,
  `effectiveLogsPath`.
- Général : `defaultDistPath`, `maxParallelJobs` (borné 1–8),
  `checkUpdatesOnStartup`.
- Cycle de vie : `save`, `load`, `reset`.
- Les shims dépréciés `ubtPath51`…`ubtPath55` et `ubtPathForVersion()` font
  encore fonctionner l'ancien QML ; le nouveau code utilise l'API du registre.

`load()` migre les anciennes clés `ubt/pathXX` dans le registre. `save()` écrit
`unreal/installs` en JSON compact. `detectUnrealInstallsAsync()` lève
`detecting`, laisse l'interface se peindre, effectue la détection, puis
maintient brièvement l'état occupé pour qu'une détection rapide ne clignote pas.

### `UnrealInstallModel`

`QAbstractListModel` en lecture seule sur le registre, avec les rôles `version`,
`displayName`, `enginePath`, `obsolete`, `autoDetected`, `usable`, et une
propriété `count`. Toute mutation passe par `SettingsManager`, il n'y a donc
qu'un seul chemin d'écriture.

### `UpdateChecker`

Compare la version en cours au dernier tag de release GitHub. Il est
volontairement discret : hors ligne, quota atteint ou dépôt renommé laissent
l'application inchangée. Rien n'est téléchargé ni installé ; trouver une mise à
jour ne fait qu'afficher un lien. `compareVersions()` est statique et pur, pour
que l'ordre soit testé sans réseau.

C'est l'unique fonctionnalité réseau du projet, et la seule raison d'être de
`libs/QApi`.
