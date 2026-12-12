# Backend (C++)

This page documents the `PluginBuilderNextGen/App` layer. All classes are on the
GUI thread; long-running work is delegated to `QProcess`.

## 1. Object graph

`main.cpp` builds:

```text
QApplication
├─ SettingsManager        (QSettings + UE detection)
├─ LogModel               (live log model)
└─ BuildQueue             (orchestrator)
   ├─ BuildJobModel       (jobs)
   ├─ JobStorage          (jobs.json)
   └─ BuildRunner         (QProcess + ZipHelper)
```

The first three objects are exposed to QML as context properties:

```cpp
engine.rootContext()->setContextProperty("buildQueue", queue);
engine.rootContext()->setContextProperty("logModel", logModel);
engine.rootContext()->setContextProperty("settingsManager", settings);
```

## 2. `BuildJob`

`BuildJob` is a `QObject` with `Q_PROPERTY` declarations so the same data can be
read from C++ and QML. It is a pure data object with validation on write.

### Properties

| Property | Type | Notes |
|---|---|---|
| `id` | `QString` | UUID, immutable after creation (except storage de-duplication) |
| `name` | `QString` | trimmed, max 200 chars |
| `version` | `QString` | max 64 chars |
| `pluginPath` | `QString` | cleaned path, max 4096 chars |
| `distPath` | `QString` | cleaned output folder |
| `ueVersions` | `QStringList` | deduplicated, empty values removed, max 32 |
| `platforms` | `QStringList` | same limits |
| `buildProfile` | `QString` | `Production` or `Debug` |
| `priority` | `QString` | `Normal`, `High`, `Urgent` |
| `optFAB` … `optValidation` | `bool` | packaging options |
| `status` | `QString` | queued/building/done/failed/partial/cancelled |
| `progress` | `int` | clamped 0–100 |
| `message` | `QString` | short status text |

### FAB preset

`setOptFAB(true)` forces:

- `optZIP = true`
- `optCleanInter = true`
- `optCleanBin = true`

The same normalisation is applied by `fromJson()` for old queue files. `BuildQueue`
sets the individual options **before** `setOptFAB()` so the preset wins.

### JSON

`toJson()` writes every property. `fromJson()` sanitises the input:

- invalid/missing UUID → generated UUID;
- unknown status → `queued`;
- progress clamped;
- lists deduplicated and bounded;
- unknown build profile → `Production`;
- unknown priority → `Normal`;
- invalid FAB/package combination → FAB preset applied.

`assignId()` exists for `JobStorage` de-duplication.

## 3. `BuildJobModel`

`BuildJobModel` derives from `QAbstractListModel` and exposes one role per job
field (`name`, `status`, `progress`, `meta`, `ueVersionsStr`, …).

- `addJob(job)` sets the model as the job parent, calls `beginInsertRows()` and
  connects all job signals.
- `removeJob(id)` finds the row, calls `beginRemoveRows()` and `deleteLater()`.
- `replaceAll(jobs)` is used by `JobStorage`; it re-parents the jobs.
- `setData()` supports status/progress/message.
- `connectJob()` emits `dataChanged()` with the **specific roles** affected, not
  a blanket refresh. `MetaRole`, `UeVersionsStrRole` and `PlatformsStrRole` are
  updated together with their source lists.

## 4. `BuildQueue`

`BuildQueue` is the only backend object the UI should call for queue actions.

### Public API

| Method | Purpose |
|---|---|
| `addJob(...)` → `QString` | validate, create and persist a job; returns its id or an empty string |
| `updateJob(...)` → `bool` | update a queued/partial job |
| `removeJob(id)` | cancel + remove + persist |
| `clearAll()` | cancel everything, clear the model and counters |
| `startQueue()` | enqueue all `queued`/`partial` jobs by priority |
| `buildNow(id)` | enqueue one job immediately (after current tasks) |
| `pauseQueue()` / `resumeQueue()` | stop/restart task scheduling |
| `cancelJob(id)` | remove queued tasks and kill the current task if it belongs to the job |
| `cancelRunning()` | cancel the active job only |
| `exportJobs(path)` / `importJobs(path)` | JSON queue exchange |
| `logsFolder()` / `openLogsFolder()` | log location |
| `urlToLocalFile(url)` | safe QML URL → local path conversion |

### Task accounting

```cpp
struct JobProgress {
    int  total     { 0 };
    int  remaining { 0 };
    bool success   { true };
};
QHash<QString, JobProgress> m_jobProgress;
```

- `enqueueJob()` computes `total = ueVersions.size() * platforms.size()`.
- `onRunnerTaskStarted()` sets `building` and increments `activeCount`.
- `onRunnerFinished()` decrements `remaining`, accumulates `success`, updates
  progress proportionally; only the last task sets `done`/`failed` and emits
  `buildFinished`.
- `m_cancelledJobs` suppresses the failure status for a killed task.
- `recomputeRunning()` uses the runner state and pending tasks, not the UI status.

### Priority

`priorityRank()` maps `Urgent=2`, `High=1`, `Normal=0`. `startQueue()` stable-sorts
the queued jobs before enqueueing.

### Logs

`onRunnerLogLine()` writes to `LogModel` and to a per-job file:

```text
<AppData>/logs/<safeJobName>_<jobId8>.log
```

The name is sanitised to `[A-Za-z0-9._-]`. All tasks of a job share the file.

### Elapsed time

`m_elapsed` + `m_elapsedTimer` expose a live `hh:mm:ss` string while a build is
active. The timer stops when no task/process remains.

## 5. `BuildRunner`

### Validation

`validateTask()` checks:

- `jobId` non-empty;
- UE version matches `^\d{1,2}\.\d{1,2}$`;
- platform matches `^[A-Za-z][A-Za-z0-9_]{0,31}$`;
- profile is `Production` or `Debug`;
- `pluginPath` and `distPath` are non-empty and contain no `& | < > ^ % ! "`
  or CR/LF;
- the `.uplugin` file exists and has the right extension.

If `optValidation` is true, `validateUplugin()` parses the JSON and requires
`FileVersion`. Success is logged as `Plugin validation passed`.

### Process lifecycle

```mermaid
sequenceDiagram
    participant BR as BuildRunner
    participant QP as QProcess
    participant UBT as UBT

    BR->>BR: startNext()
    BR->>BR: validateTask()
    BR->>QP: setProgram(UBT or .bat)
    BR->>QP: setArguments(...)
    BR->>QP: start()
    QP->>UBT: spawn
    UBT-->>QP: merged stdout/stderr
    QP-->>BR: readyReadStandardOutput
    BR->>BR: parseProgress / parseLevel
    BR-->>BQ: logLine + progressChanged
    UBT-->>QP: exit
    QP-->>BR: finished(exitCode, status)
    BR->>BR: finishCurrentTask()
```

- Channels are merged (`MergedChannels`) so `stderr` is not lost.
- `onProcessError()` only concludes on `FailedToStart`; crashes also emit
  `finished()`, which is handled once.
- `errorOccurred(Crashed)` is intentionally ignored to avoid a double
  `taskFinished`.
- A 2-hour `QTimer` kills the process tree and fails the task.
- `killProcessTree()` uses `taskkill /PID <pid> /T /F` on Windows, then
  `QProcess::kill()`.

### Arguments

```text
BuildPlugin
-Plugin=<absolute .uplugin path>
-Package=<distPath>/<pluginBase>_<ueVersion>_<platform>_<jobId8>
-TargetPlatforms=<platform>
-Configuration=<Shipping|Development>
```

No embedded quotes are added; `QProcess` performs the CRT quoting. Values that
could escape the argument (for a `.bat` run through `cmd.exe`) are rejected.

### Post-processing

`finishCurrentTask()`:

1. on success, `postProcess()` removes `Intermediate/` and/or `Binaries/` in the
   plugin folder according to the options;
2. if `optZIP` is true, `ZipHelper` creates `<packageDir>.zip`;
3. `completeTask()` emits exactly one `taskFinished()` and schedules the next
   task via a queued connection.

`Prepare for FAB` is a preset; it does not create a Fab marketplace layout.

### Success criteria

A task succeeds when:

- `ExitStatus == NormalExit`;
- exit code is `0`;
- no line classified as `ERROR` was seen during the run.

## 6. `JobStorage`

- Constructor creates the AppData directory.
- `save()` uses `QSaveFile`; the previous file is copied to `.bak` first.
- `writeJsonFile()` checks every write and `commit()`.
- `load()` reads at most 16 MiB, parses into a temporary list, resets interrupted
  `building` jobs to `queued`, and replaces the model only on success.
- Invalid files are renamed to `jobs.corrupt-<timestamp>.json`.
- `parseJson()` validates the root object/array, bounds to 5,000 jobs, regenerates
  duplicate IDs and normalises jobs.
- `serializeJson()` writes `schemaVersion: 1`.
- Ownership: jobs are created without a parent; `BuildJobModel::replaceAll()`
  re-parents them.

## 7. `LogModel`

`LogModel` stores all entries plus a sorted index list for the active filter.

- `appendLine()` only emits `beginInsertRows()` when the visible row count
  actually changes.
- `removeOldestEntry()` removes the oldest **real** entry and keeps filtered
  indexes consistent.
- `clearForJob()` uses one model reset.
- `setFilter()` / `clearFilter()` reset the model once and emit `countChanged`.
- `setMaxEntries()` clamps to at least 1 and trims safely.

## 8. `SettingsManager`

### Storage

- `ubt/path<digits>` keys store UBT paths (`path53` → UE 5.3, `path510` → 5.10).
- `unreal/installs` is the legacy JSON array used by older builds; it is read and
  merged for compatibility.
- `general/defaultDistPath`, `general/checkUpdatesOnStartup`.

### Detection

`detectEngines()` looks at:

1. `HKLM\SOFTWARE\EpicGames\Unreal Engine` and WOW6432Node;
2. `HKCU\SOFTWARE\EpicGames\Unreal Engine` and `Epic Games` variants;
3. `C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/*.item`;
4. common `Epic Games/UE_*` folders on C/D/E.

`ubtPathForInstallDir()` prefers `RunUBT.bat`, then
`Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`, then the
AutomationTool variant.

### Public API

| Member | Purpose |
|---|---|
| `supportedUeVersions()` | base versions + configured dynamic versions |
| `configuredVersions()` | versions with a non-empty path |
| `detectedEngines()` | `QVariantList` of detected engines |
| `autoCompleteUbtPaths()` | fill missing/invalid paths; returns the number added |
| `removeUbtPath(version)` | delete a configuration (UI + legacy JSON + QSettings) |
| `revision` / `revisionChanged` | forces QML Repeaters and chips to refresh |

## 9. `ZipHelper`

Tool order:

1. `zipper.exe` next to the application, then `zipper` in `PATH`;
2. Windows `tar.exe` (`-a -c -f`);
3. Unix `zip` (`-r -q`).

The destination is written as `<output>.tmp.zip` (the `.zip` suffix is required
for `tar -a`), checked for existence and non-zero size, then renamed atomically.
`onProcessExit()` verifies the archive before reporting success. No extraction is
performed, so Zip Slip is not applicable to the current code.

## 10. `main.cpp`

- sets organisation/application/version;
- acquires a `QLockFile` (30 s stale timeout) and refuses a second instance;
- creates the object graph;
- exposes the three context properties;
- forwards `BuildQueue::errorOccurred` to `qWarning`;
- loads `qrc:/qt/qml/PluginBuilderNextGenContent/App.qml`;
- adds the application `qml/` and `:/` import paths.

## 11. Signals and slots

| Signal | Emitted by | Consumed by |
|---|---|---|
| `taskStarted(jobId, ueVersion, platform)` | `BuildRunner` | `BuildQueue::onRunnerTaskStarted` |
| `progressChanged(jobId, percent)` | `BuildRunner` | `BuildQueue::onRunnerProgress` |
| `logLine(jobId, level, text)` | `BuildRunner` | `BuildQueue::onRunnerLogLine` |
| `taskFinished(jobId, success)` | `BuildRunner` | `BuildQueue::onRunnerFinished` |
| `allFinished()` | `BuildRunner` | `BuildQueue::recomputeRunning` |
| `runningChanged/pausedChanged` | `BuildQueue` | QML |
| `buildStarted/buildFinished` | `BuildQueue` | QML |
| `revisionChanged` | `SettingsManager` | QML chip/dialog sync |

See [security.md](security.md) for the validation rules and
[build-and-test.md](build-and-test.md) for test coverage.
