# Backend (C++)

Cette page documente la couche `PluginBuilderNextGen/App`. Toutes les classes
vivent sur le thread GUI ; le travail long est délégué à `QProcess`.

## 1. Graphe d'objets

`main.cpp` construit :

```text
QApplication
├─ SettingsManager        (QSettings + détection UE)
├─ LogModel               (modèle de log live)
└─ BuildQueue             (orchestrateur)
   ├─ BuildJobModel       (jobs)
   ├─ JobStorage          (jobs.json)
   └─ BuildRunner         (QProcess + ZipHelper)
```

Les trois premiers objets sont exposés au QML :

```cpp
engine.rootContext()->setContextProperty("buildQueue", queue);
engine.rootContext()->setContextProperty("logModel", logModel);
engine.rootContext()->setContextProperty("settingsManager", settings);
```

## 2. `BuildJob`

`BuildJob` est un `QObject` avec des `Q_PROPERTY` pour être lu depuis C++ et
QML. C'est un objet de données avec validation à l'écriture.

### Propriétés

| Propriété | Type | Remarques |
|---|---|---|
| `id` | `QString` | UUID, immuable après création (sauf dédoublonnage) |
| `name` | `QString` | trim, max 200 caractères |
| `version` | `QString` | max 64 caractères |
| `pluginPath` | `QString` | chemin nettoyé, max 4096 |
| `distPath` | `QString` | dossier de sortie nettoyé |
| `ueVersions` | `QStringList` | dédoublonné, vides retirés, max 32 |
| `platforms` | `QStringList` | mêmes limites |
| `buildProfile` | `QString` | `Production` ou `Debug` |
| `priority` | `QString` | `Normal`, `High`, `Urgent` |
| `optFAB` … `optValidation` | `bool` | options de packaging |
| `status` | `QString` | queued/building/done/failed/partial/cancelled |
| `progress` | `int` | borné 0–100 |
| `message` | `QString` | texte de statut court |

### Preset FAB

`setOptFAB(true)` force :

- `optZIP = true`
- `optCleanInter = true`
- `optCleanBin = true`

La même normalisation est appliquée par `fromJson()` pour les anciennes files.
`BuildQueue` applique les options individuelles **avant** `setOptFAB()` pour que
le preset gagne.

### JSON

`toJson()` écrit toutes les propriétés. `fromJson()` assainit l'entrée :

- UUID absent/invalide → UUID généré ;
- statut inconnu → `queued` ;
- progression bornée ;
- listes dédoublonnées et bornées ;
- profil inconnu → `Production` ;
- priorité inconnue → `Normal` ;
- combinaison FAB/packaging incohérente → preset FAB appliqué.

`assignId()` existe pour le dédoublonnage de `JobStorage`.

## 3. `BuildJobModel`

`BuildJobModel` dérive de `QAbstractListModel` et expose un rôle par champ
(`name`, `status`, `progress`, `meta`, `ueVersionsStr`, …).

- `addJob(job)` définit le modèle comme parent, appelle `beginInsertRows()` et
  connecte tous les signaux.
- `removeJob(id)` retire la ligne et appelle `deleteLater()`.
- `replaceAll(jobs)` est utilisé par `JobStorage` et re-parente les jobs.
- `setData()` gère statut/progression/message.
- `connectJob()` émet `dataChanged()` avec les **rôles concernés**, pas un
  rafraîchissement global. `MetaRole`, `UeVersionsStrRole` et
  `PlatformsStrRole` sont mis à jour avec leurs listes source.

## 4. `BuildQueue`

`BuildQueue` est le seul objet backend que l'UI doit appeler pour la file.

### API publique

| Méthode | Rôle |
|---|---|
| `addJob(...)` → `QString` | valide, crée et persiste un job ; retourne son id ou vide |
| `updateJob(...)` → `bool` | met à jour un job queued/partial |
| `removeJob(id)` | annule + retire + persiste |
| `clearAll()` | annule tout, vide le modèle et les compteurs |
| `startQueue()` | enfile les jobs `queued`/`partial` par priorité |
| `buildNow(id)` | enfile un job immédiatement (après les tâches en cours) |
| `pauseQueue()` / `resumeQueue()` | suspend/reprend l'ordonnancement |
| `cancelJob(id)` | retire les tâches du job et tue la tâche courante si besoin |
| `cancelRunning()` | annule uniquement le job actif |
| `exportJobs(path)` / `importJobs(path)` | échange JSON |
| `logsFolder()` / `openLogsFolder()` | dossier des logs |
| `urlToLocalFile(url)` | conversion fiable URL QML → chemin local |

### Comptage des tâches

```cpp
struct JobProgress {
    int  total     { 0 };
    int  remaining { 0 };
    bool success   { true };
};
QHash<QString, JobProgress> m_jobProgress;
```

- `enqueueJob()` calcule `total = ueVersions.size() * platforms.size()`.
- `onRunnerTaskStarted()` passe à `building` et incrémente `activeCount`.
- `onRunnerFinished()` décrémente `remaining`, accumule `success`, met à jour la
  progression ; seule la dernière tâche passe `done`/`failed` et émet
  `buildFinished`.
- `m_cancelledJobs` empêche un job annulé d'être marqué en échec.
- `recomputeRunning()` se base sur l'état du runner et les tâches en attente,
  pas sur le statut UI.

### Priorité

`priorityRank()` mappe `Urgent=2`, `High=1`, `Normal=0`. `startQueue()` trie les
jobs de façon stable avant de les enfiler.

### Logs

`onRunnerLogLine()` écrit dans `LogModel` et dans un fichier par job :

```text
<AppData>/logs/<safeJobName>_<jobId8>.log
```

Le nom est assaini en `[A-Za-z0-9._-]`. Toutes les tâches d'un job partagent le
même fichier.

### Temps écoulé

`m_elapsed` + `m_elapsedTimer` exposent un `hh:mm:ss` live pendant un build. Le
timer s'arrête quand plus aucune tâche/processus n'existe.

## 5. `BuildRunner`

### Validation

`validateTask()` vérifie :

- `jobId` non vide ;
- version UE `^\d{1,2}\.\d{1,2}$` ;
- plateforme `^[A-Za-z][A-Za-z0-9_]{0,31}$` ;
- profil `Production` ou `Debug` ;
- `pluginPath`/`distPath` non vides, sans `& | < > ^ % ! "` ni CR/LF ;
- `.uplugin` existant et avec la bonne extension.

Si `optValidation` est vrai, `validateUplugin()` parse le JSON et exige
`FileVersion`. Le succès est loggé `Plugin validation passed`.

### Cycle du processus

```mermaid
sequenceDiagram
    participant BR as BuildRunner
    participant QP as QProcess
    participant UBT as UBT

    BR->>BR: startNext()
    BR->>BR: validateTask()
    BR->>QP: setProgram(UBT ou .bat)
    BR->>QP: setArguments(...)
    BR->>QP: start()
    QP->>UBT: spawn
    UBT-->>QP: stdout/stderr fusionnés
    QP-->>BR: readyReadStandardOutput
    BR->>BR: parseProgress / parseLevel
    BR-->>BQ: logLine + progressChanged
    UBT-->>QP: exit
    QP-->>BR: finished(exitCode, status)
    BR->>BR: finishCurrentTask()
```

- Canaux fusionnés (`MergedChannels`) pour ne pas perdre `stderr`.
- `onProcessError()` ne conclut que sur `FailedToStart` ; un crash émet aussi
  `finished()`, traité une seule fois.
- `errorOccurred(Crashed)` est ignoré pour éviter un double `taskFinished`.
- Un `QTimer` de 2 heures tue l'arbre de processus et échoue la tâche.
- `killProcessTree()` utilise `taskkill /PID <pid> /T /F` sous Windows puis
  `QProcess::kill()`.

### Arguments

```text
BuildPlugin
-Plugin=<chemin absolu .uplugin>
-Package=<distPath>/<pluginBase>_<ueVersion>_<platform>_<jobId8>
-TargetPlatforms=<platform>
-Configuration=<Shipping|Development>
```

Aucun guillemet interne n'est ajouté ; `QProcess` gère le quoting CRT. Les
valeurs capables de sortir de l'argument (pour un `.bat` via `cmd.exe`) sont
rejetées.

### Post-traitement

`finishCurrentTask()` :

1. en cas de succès, `postProcess()` supprime `Intermediate/` et/ou `Binaries/`
   du plugin selon les options ;
2. si `optZIP` est vrai, `ZipHelper` crée `<packageDir>.zip` ;
3. `completeTask()` émet exactement un `taskFinished()` et planifie la tâche
   suivante via une connexion queued.

`Prepare for FAB` est un preset ; il ne crée pas de structure marketplace Fab.

### Critère de succès

Une tâche réussit si :

- `ExitStatus == NormalExit` ;
- code de sortie `0` ;
- aucune ligne classée `ERROR` pendant l'exécution.

## 6. `JobStorage`

- Le constructeur crée le dossier AppData.
- `save()` utilise `QSaveFile` ; l'ancien fichier est copié en `.bak` avant.
- `writeJsonFile()` vérifie chaque écriture et `commit()`.
- `load()` lit au plus 16 Mio, parse dans une liste temporaire, remet les jobs
  `building` interrompus à `queued`, et ne remplace le modèle qu'en cas de
  succès.
- Les fichiers invalides sont renommés `jobs.corrupt-<timestamp>.json`.
- `parseJson()` valide la racine objet/tableau, borne à 5 000 jobs, régénère les
  IDs dupliqués et normalise les jobs.
- `serializeJson()` écrit `schemaVersion: 1`.
- Propriété : les jobs sont créés sans parent ; `BuildJobModel::replaceAll()`
  les re-parente.

## 7. `LogModel`

`LogModel` stocke toutes les entrées plus une liste d'index triée pour le filtre
actif.

- `appendLine()` n'émet `beginInsertRows()` que si le nombre de lignes visibles
  change réellement.
- `removeOldestEntry()` retire la plus ancienne entrée **réelle** et garde les
  index filtrés cohérents.
- `clearForJob()` fait un seul reset de modèle.
- `setFilter()` / `clearFilter()` font un reset unique et émettent
  `countChanged`.
- `setMaxEntries()` borne à au moins 1 et trime proprement.

## 8. `SettingsManager`

### Stockage

- Les clés `ubt/path<chiffres>` stockent les chemins UBT (`path53` → UE 5.3,
  `path510` → 5.10).
- `unreal/installs` est l'ancien tableau JSON utilisé par les versions
  précédentes ; il est lu et fusionné pour compatibilité.
- `general/defaultDistPath`, `general/checkUpdatesOnStartup`.

### Détection

`detectEngines()` inspecte :

1. `HKLM\SOFTWARE\EpicGames\Unreal Engine` et WOW6432Node ;
2. `HKCU\SOFTWARE\EpicGames\Unreal Engine` et variantes `Epic Games` ;
3. `C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/*.item` ;
4. les dossiers courants `Epic Games/UE_*` sur C/D/E.

`ubtPathForInstallDir()` préfère `RunUBT.bat`, puis
`Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`, puis la variante
AutomationTool.

### API publique

| Membre | Rôle |
|---|---|
| `supportedUeVersions()` | versions de base + versions dynamiques configurées |
| `configuredVersions()` | versions avec un chemin non vide |
| `detectedEngines()` | `QVariantList` des moteurs détectés |
| `autoCompleteUbtPaths()` | remplit les chemins manquants/invalides ; retourne le nombre ajouté |
| `removeUbtPath(version)` | supprime une configuration (UI + JSON legacy + QSettings) |
| `revision` / `revisionChanged` | force le rafraîchissement des Repeater/chips QML |

## 9. `ZipHelper`

Ordre des outils :

1. `zipper.exe` à côté de l'application, puis `zipper` dans `PATH` ;
2. `tar.exe` Windows (`-a -c -f`) ;
3. `zip` Unix (`-r -q`).

La destination est écrite en `<output>.tmp.zip` (le suffixe `.zip` est requis
pour `tar -a`), vérifiée (existe, non vide), puis renommée atomiquement.
`onProcessExit()` vérifie l'archive avant de signaler le succès. Aucune
extraction n'est effectuée : Zip Slip n'est pas applicable au code actuel.

## 10. `main.cpp`

- définit organisation/application/version ;
- acquiert un `QLockFile` (stale 30 s) et refuse une seconde instance ;
- crée le graphe d'objets ;
- expose les trois contextes ;
- relaie `BuildQueue::errorOccurred` vers `qWarning` ;
- charge `qrc:/qt/qml/PluginBuilderNextGenContent/App.qml` ;
- ajoute les chemins d'import `qml/` et `:/`.

## 11. Signaux et slots

| Signal | Émis par | Consommé par |
|---|---|---|
| `taskStarted(jobId, ueVersion, platform)` | `BuildRunner` | `BuildQueue::onRunnerTaskStarted` |
| `progressChanged(jobId, percent)` | `BuildRunner` | `BuildQueue::onRunnerProgress` |
| `logLine(jobId, level, text)` | `BuildRunner` | `BuildQueue::onRunnerLogLine` |
| `taskFinished(jobId, success)` | `BuildRunner` | `BuildQueue::onRunnerFinished` |
| `allFinished()` | `BuildRunner` | `BuildQueue::recomputeRunning` |
| `runningChanged/pausedChanged` | `BuildQueue` | QML |
| `buildStarted/buildFinished` | `BuildQueue` | QML |
| `revisionChanged` | `SettingsManager` | synchro chips/dialogues QML |

Voir [security.md](security.md) pour les règles de validation et
[build-and-test.md](build-and-test.md) pour la couverture de tests.
