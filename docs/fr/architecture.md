# Architecture

## 1. Objectifs et contraintes

Plugin Builder Next Gen est une application desktop locale qui automatise les
builds de plugins Unreal Engine. Sa conception respecte quelques contraintes :

1. **Pas de serveur** : tout est basé sur des fichiers dans le dossier de
   données de l'utilisateur.
2. **Un seul thread UI** : le backend est événementiel ; le travail long est
   réalisé par `QProcess` de façon asynchrone, pas par des threads de travail.
3. **Séquentiel par défaut** : une tâche à la fois évite la contention CPU/
   mémoire et les verrous de fichiers dans UBT.
4. **Entrées défensives** : les fichiers de file peuvent venir d'autres
   machines et sont traités comme non fiables.
5. **Persistance récupérable** : un crash ou un disque plein ne doit pas
   détruire silencieusement la file.

## 2. Carte des composants

| Composant | Responsabilité | Fichier |
|---|---|---|
| `BuildQueue` | Orchestrateur exposé au QML ; possède modèle/stockage/runner ; comptage des tâches ; annulation ; logs ; import/export | `App/buildqueue.*` |
| `BuildJob` | Données d'un job, propriétés, sérialisation JSON, preset FAB | `App/buildjob.*` |
| `BuildJobModel` | `QAbstractListModel` des jobs ; rôles QML | `App/buildjobmodel.*` |
| `BuildRunner` | Cycle QProcess ; arguments UBT ; validation ; timeout ; kill tree ; nettoyage ; ZIP | `App/buildrunner.*` |
| `JobStorage` | Persistance JSON atomique, backup, quarantaine, limites | `App/jobstorage.*` |
| `LogModel` | Log live filtré par job, trimming FIFO | `App/logmodel.*` |
| `SettingsManager` | QSettings, chemins des moteurs, détection UE, auto-complete, suppression | `App/settingsmanager.*` |
| `ZipHelper` | Sélection de l'outil ZIP et création vérifiée | `App/ziphelper.*` |
| `main.cpp` | Graphe d'objets, instance unique, contextes QML | `App/main.cpp` |

```mermaid
classDiagram
    class BuildQueue {
      +model: BuildJobModel
      +addJob()
      +updateJob()
      +startQueue()
      +buildNow()
      +cancelJob()
      +pauseQueue()
      +importJobs()
      +exportJobs()
    }
    class BuildJobModel
    class BuildJob
    class BuildRunner
    class JobStorage
    class LogModel
    class SettingsManager
    class ZipHelper

    BuildQueue --> BuildJobModel
    BuildQueue --> JobStorage
    BuildQueue --> BuildRunner
    BuildQueue --> LogModel
    BuildQueue --> SettingsManager
    BuildRunner --> SettingsManager
    BuildRunner --> ZipHelper
    BuildJobModel --> BuildJob
    JobStorage --> BuildJob
```

## 3. Modèle job / tâche

### Job

Un job est l'unité visible par l'utilisateur :

- nom et version ;
- chemin du `.uplugin` ;
- dossier de sortie ;
- versions UE ;
- plateformes cibles ;
- profil (`Production` → Shipping, `Debug` → Development) ;
- priorité (`Normal`, `High`, `Urgent`) ;
- options (`optFAB`, `optZIP`, `optCleanInter`, `optCleanBin`, `optValidation`) ;
- statut, progression et message.

Un job ne correspond pas forcément à un seul appel UBT lorsqu'il a plusieurs
cibles.

### Tâche

`BuildRunner::BuildTask` est un build atomique :

```text
jobId × pluginPath × distPath × ueVersion × platform × buildProfile × options
```

Un job `UE 5.4, 5.5` × `Win64, Linux` produit quatre tâches, exécutées l'une
après l'autre.

### Statut d'un job

| Statut | Signification |
|---|---|
| `queued` | en attente du runner |
| `building` | au moins une tâche tourne |
| `done` | toutes les tâches ont réussi |
| `failed` | au moins une tâche a échoué, ou le job n'a pas pu démarrer |
| `partial` | build partiel importé/hérité ; éditable et relançable |
| `cancelled` | réservé aux flux d'annulation explicites |

`BuildQueue` conserve un enregistrement `JobProgress` par job (`total`,
`remaining`, `success`) : un job n'est `done` qu'après **toutes** ses tâches.

```mermaid
stateDiagram-v2
    [*] --> queued
    queued --> building: première tâche
    building --> building: tâche finie, reste > 0
    building --> done: toutes les tâches OK
    building --> failed: dernière tâche en échec
    queued --> queued: annulation avant démarrage
    building --> queued: annulation en cours
    partial --> building: relance Start/Build now
```

## 4. Flux de données

### 4.1 Ajout d'un job

```mermaid
sequenceDiagram
    participant UI as Formulaire QML
    participant BQ as BuildQueue
    participant BJ as BuildJob
    participant BJM as BuildJobModel
    participant JS as JobStorage

    UI->>BQ: addJob(...)
    BQ->>BQ: validateJobInput()
    BQ->>BJ: création + setters
    BQ->>BJM: addJob()
    BQ->>JS: save() (QSaveFile)
    BQ-->>UI: id du job
```

`validateJobInput()` rejette les chemins vides/invalides, un `.uplugin`
manquant, les caractères shell dangereux, les listes de cibles vides, les
versions UE invalides et les plateformes invalides. Le dossier de sortie est créé
si nécessaire.

### 4.2 Démarrage de la file

```mermaid
sequenceDiagram
    participant UI as QML
    participant BQ as BuildQueue
    participant BR as BuildRunner
    participant UBT as Processus UBT

    UI->>BQ: startQueue()
    BQ->>BQ: jobs queued, tri par priorité
    loop chaque job
        BQ->>BQ: validation + total des tâches
        BQ->>BR: enqueue(task) × N
    end
    BR->>UBT: start() (une à la fois)
    UBT-->>BR: stdout + stderr fusionnés
    BR-->>BQ: taskStarted / progress / logLine
    BQ-->>UI: mise à jour modèle + LogModel
    UBT-->>BR: finished()
    BR-->>BQ: taskFinished(jobId, success)
    BQ->>BQ: remaining--, statut/progression
    BR->>UBT: tâche suivante
```

### 4.3 Fin d'un job

Quand la dernière tâche se termine :

1. `BuildRunner::finishCurrentTask()` applique le nettoyage puis le ZIP ;
2. `taskFinished(jobId, success)` est émis une seule fois ;
3. `BuildQueue::onRunnerFinished()` décrémente, met `done`/`failed`, émet
   `buildFinished` et persiste ;
4. `recomputeRunning()` déduit `running` de l'état réel du runner, pas du statut
   UI.

### 4.4 Annulation

- Les tâches en attente du job sont retirées de `BuildRunner::m_queue`.
- Le processus courant est tué avec `taskkill /PID <pid> /T /F` sous Windows,
  puis `QProcess::kill()`.
- `BuildQueue` conserve `m_cancelledJobs` pour que le `finished()` tardif ne
  marque pas le job en échec ; il repasse à `queued`.

### 4.5 Pause / reprise

La pause positionne un flag dans `BuildQueue` et `BuildRunner`. Le processus
courant continue ; aucune nouvelle tâche ne démarre avant `resumeQueue()`.

### 4.6 Import / export

`JobStorage::importFromFile()` parse dans une liste temporaire et ne remplace le
modèle qu'en cas de succès. `BuildQueue::importJobs()` refuse l'import pendant un
build et persiste immédiatement la file importée.

## 5. Cycle de persistance

```mermaid
flowchart TD
    A[Démarrage] --> B{jobs.json existe ?}
    B -- non --> C[modèle vide]
    B -- oui --> D[lecture + contrôle taille]
    D --> E{JSON/schéma valide ?}
    E -- non --> F[renomme jobs.corrupt-<timestamp>]
    F --> C
    E -- oui --> G[normalise IDs/statuts/progression]
    G --> H[remplace le modèle]
    H --> I[actions utilisateur]
    I --> J[save avec QSaveFile]
    J --> K[copie l'ancien vers jobs.json.bak]
    K --> L[commit atomique]
```

- **Écriture atomique** : `QSaveFile` écrit un fichier temporaire puis commit par
  renommage.
- **Backup** : l'ancien `jobs.json` est copié en `.bak` avant le commit.
- **Quarantaine** : les fichiers illisibles/trop gros sont renommés, jamais
  supprimés.
- **Limites** : 16 Mio et 5 000 jobs.
- **IDs** : les UUID vides/invalides/dupliqués sont régénérés au chargement.

## 6. Modèle de threading

Le backend tourne sur le thread GUI. `QProcess` fait l'I/O de façon asynchrone et
livre les signaux via la boucle d'événements. Il n'y a ni thread de travail, ni
mutex, ni état mutable partagé entre threads.

Conséquences :

- pas de data races dans la file/le modèle ;
- une opération bloquante (scan des moteurs, grosse sauvegarde JSON) peut
  brièvement figer l'UI ;
- le runner est volontairement séquentiel, ce qui simplifie le comptage des
  tâches et évite des builds UBT concurrents sur les mêmes fichiers.

## 7. Points d'extension

| Besoin | Où étendre |
|---|---|
| Nouvelle étape de packaging | `BuildRunner::finishCurrentTask()` / `postProcess()` |
| Nouvelle plateforme | chips QML + `BuildRunner::isSafePlatform()` |
| Builds parallèles | pool de `BuildRunner` ; mettre à jour le comptage |
| Nouveau réglage | `SettingsManager` + dialogue Settings |
| Nouveau champ de job | `BuildJob`, `BuildJobModel::Roles`, JSON, formulaire QML |
| Nouvelle version du format de file | `JobStorage::parseJson()` / `serializeJson()` |

Voir [backend.md](backend.md) pour le détail des classes.
