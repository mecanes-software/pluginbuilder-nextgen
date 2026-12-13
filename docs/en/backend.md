# Backend (C++)

This page documents the C++ layer: `PbCore` in `PluginBuilderNextGen/App/core/`
and the QML adapters in `PluginBuilderNextGen/App/`.

## 1. Object graph

`main.cpp` builds:

```text
QApplication
├─ SettingsManager        (QSettings + UE registry + detection)
├─ LogModel               (live log model)
├─ DiagnosticModel        (filtered compiler diagnostics)
├─ BuildQueue             (QML facade)
│  ├─ BuildJobModel       (jobs)
│  ├─ JobStorage          (jobs.json)
│  ├─ TaskScheduler       (concurrency)
│  │  └─ ProcessTaskRunner × N
│  │     ├─ UatCommandBuilder
│  │     └─ PostBuildPipeline
│  └─ JobLogWriter        (per-job log files)
├─ UnrealInstallModel     (read-only view of the registry)
└─ UpdateChecker          (GitHub releases via QApi)
```

The objects exposed to QML as context properties are:

```cpp
engine.rootContext()->setContextProperty("buildQueue",      queue);
engine.rootContext()->setContextProperty("logModel",        logModel);
engine.rootContext()->setContextProperty("diagnostics",     diagnostics);
engine.rootContext()->setContextProperty("settingsManager", settings);
engine.rootContext()->setContextProperty("unrealInstalls",  unrealInstalls);
engine.rootContext()->setContextProperty("updateChecker",   updateChecker);
```

`main.cpp` also installs the translator before creating the engine, so `qsTr()`
is resolved from the first render. If no catalogue matches the system locale,
nothing is installed and English is used — that is intentional.

## 2. PbCore model types

### `BuildTypes`

Shared enums and value types:

- `JobStatus`: `Queued`, `Running`, `Succeeded`, `Failed`, `Cancelled`,
  `PartiallyFailed`.
- `TaskStatus`: `Pending`, `Running`, `Succeeded`, `Failed`, `Cancelled`.
- `Priority`: `Normal = 0`, `High = 1`, `Urgent = 2`.
- `BuildProfile`: `Production` (adds `-Rocket`), `Debug`.
- `LogLevel`: `Info`, `Warning`, `Error`, `Success`.
- `PackagingOptions`: `fabPreset`, `zip`, `cleanIntermediate`, `cleanBinaries`,
  `validate`, with `effective*()` accessors read as-is by the pipeline.

`toKey()` / `*FromKey()` are the only conversion point between enums and the
stable strings written to `jobs.json` and read by QML. They are deliberately not
named `toString`/`fromString`: QTest resolves its value formatter through
argument-dependent lookup and would pick up a free `pb::toString(enum)`.

### `BuildTask`

One plugin × one Engine version. Fields: `taskId`, `jobId`, `jobName`,
`jobVersion`, `pluginPath`, `outputRoot`, `ueVersion`, `enginePath`, `platforms`,
`profile`, `options`, `priority`.

Helpers:

| Method | Meaning |
|---|---|
| `packageName()` | `EOSAuth_UE5.4_v1.0` — shared by the folder and the archive |
| `stagingDir()` | `outputRoot/.staging/<packageName>-<id8>`; unique per concurrent task |
| `isValid()` | task carries enough information to run |
| `resourceKey()` | normalised Engine path, used to reason about UAT's mutex |

### `JobExecution`

Aggregates one job's tasks. It records each task's status, progress and whether
it started, and derives:

- `status()`: `Succeeded` only when every task succeeded; `Failed` when every
  task failed; `PartiallyFailed` for a mixed outcome; `Cancelled` when every
  finished task was cancelled.
- `progress()`: average across tasks; succeeded counts as 100, failed/cancelled
  keeps its last percentage.
- `isComplete()`: every registered task has finished.
- `taskIds()`, `hasTask()`, `finishedTasks()`, `totalTasks()`.

## 3. PbCore exec

### `ITaskRunner` / `ITaskRunnerFactory`

Abstract executor for exactly one task. Each runner owns its task and process,
and never shares mutable state with another runner.

`Result` carries `taskId`, `jobId`, `status`, `exitCode`, `errorMessage`,
`producedPath` and `retryable`. Signals: `progress(taskId, percent)`,
`logLine(taskId, level, message)` and `finished(result)`, emitted exactly once.

The factory is injected into the scheduler so tests can swap in
`FakeTaskRunner`.

### `TaskScheduler`

Runs up to N plugins concurrently in priority order.

| Method | Purpose |
|---|---|
| `enqueue(task)` / `enqueue(list)` | Add work; a stable sort keeps FIFO within a priority |
| `setMaxParallel(n)` | Clamp to [1, 8]; raising starts queued work immediately, lowering never kills a running task |
| `setMaxAttempts(n)` | Clamp to [1, 5]; only `retryable` failures are replayed |
| `setRetryDelayMs(ms)` | Delay before a replay; 0 replays synchronously |
| `setPaused(bool)` | Stop starting new tasks; running ones finish |
| `cancelTask(id)` | Cancel one task, pending or running |
| `cancelJob(jobId)` | Cancel every task of one job, leave the others |
| `cancelAll()` | Cancel everything |
| `activeCount()` / `pendingCount()` / `isIdle()` | Introspection |
| `taskCountForJob(jobId)` | Pending plus running tasks for a job |

Signals: `taskStarted`, `taskProgress`, `taskLog`, `taskFinished`, `idle`,
`activeCountChanged`, `pendingCountChanged`.

Internals worth knowing:

- `m_activeJobs` records which plugins have a running task; a second version of
  the same plugin cannot start until the first finishes.
- `indexOfNextRunnable()` skips a blocked task instead of stalling the queue
  behind it, so another plugin starts immediately.
- `m_attempts` and `m_retryPending` implement retry accounting; a cancelled job
  is not brought back by a pending replay.
- `pump()` is re-entrancy guarded because a fake runner can finish
  synchronously.

### `ProcessTaskRunner`

One concrete runner = one `QProcess` + one archiver + one `PostBuildPipeline`.
Nothing is shared with a sibling.

- `start(task)` validates the descriptor when requested, creates the staging
  directory, builds the UAT invocation with `UatCommandBuilder::build()`, and
  starts the process.
- `requestCancel()` sets the cancel flag, calls `terminate()`, then `kill()`
  after `gracePeriodMs` (default 5000 ms). The result status is `Cancelled`.
- `onProcessFinished()` interprets the exit code, checks for contention, and
  starts the packaging pipeline on success.
- `reportBuildProgress()` maps the raw UAT percentage into 0–85%, counting
  platform counter restarts and clamping so the bar never moves backwards.
- `setExtraArguments()` appends engine-specific switches to every invocation.

`ProcessTaskRunnerFactory` creates runners and applies extra arguments.

### `UatCommandBuilder`

Pure and static: no I/O, no state. `build(task, extra)` returns:

```text
program:   <engine>/Engine/Build/BatchFiles/RunUAT.bat
arguments: BuildPlugin
           -Plugin=<raw plugin path>
           -Package=<raw staging dir>
           -TargetPlatforms=Win64+Linux
           [-Rocket for Production]
           -VS2022
           -Progress
           -WaitForUATMutex
           [extra arguments]
workingDirectory: RunUAT.bat's folder
```

Two rules are load-bearing:

1. **UAT, not UBT.** `BuildPlugin` is an AutomationTool command. Pointing at
   `RunUBT.bat` produces an unknown-command failure.
2. **No hand-written quotes.** `QProcess` quotes each argument itself. Wrapping
   a value in literal quotes passes the quote characters through and UAT cannot
   find the file.

`runUatPath()` tolerates an engine root, a path already ending in `RunUAT.bat`,
or a `BatchFiles` directory. `targetPlatformsValue()` joins platforms with `+`,
deduplicates, and falls back to `Win64` when empty.

### `OutputParser`

Static helpers used by `ProcessTaskRunner`:

| Helper | Purpose |
|---|---|
| `extractProgress(line)` | Reads UAT's `[X/Y]` counter |
| `classify(line)` | Maps a line to `Info`, `Warning`, `Error` or `Success` |
| `parseDiagnostic(line)` | Extracts file, line, column and message from MSVC/Clang output |
| `looksLikeContention(line)` | Detects a lost race over the shared BuildRules lock |

Severity is content-based; a warning is never promoted to an error just because
it arrived on stderr.

## 4. PbCore config, IO and post

### `UnrealInstall` / `UnrealInstallRegistry` / `UnrealDetector`

An installation is identified by its version string. It carries a display name,
the Engine root (`enginePath`), an `obsolete` flag and an `autoDetected` flag.
`isUsable()` checks that `RunUAT.bat` actually exists.

The registry:

- `addOrUpdate()` treats the version as identity, so adding `5.4` twice updates
  rather than duplicates;
- `mergeDetected()` never overwrites a hand-set path, only fills gaps;
- `selectableInstalls()` excludes obsolete or unusable entries;
- `toJson()` / `loadFromJson()` round-trip the list; garbage yields an empty
  registry rather than a crash;
- `sortInstalls()` orders versions naturally, newest last.

`UnrealDetector` reads Epic's `LauncherInstalled.dat`, the per-version registry
keys, and scans the conventional install folders. `versionFromPath()` derives
`5.4` from `.../UE_5.4`.

### `PlatformSupport`

Pre-flight check for obviously impossible targets. On a non-macOS host, Apple
platforms are rejected before UAT is launched; an Android target with a dangling
`NDKROOT` is named explicitly. Unknown platforms are left to UAT — the check is
conservative by design.

### `JobLogWriter`

One file per job, opened on the first line, appended with line buffering,
flushed and closed when the job ends. `beginJob()` starts a fresh file for a
re-run (it does not append to the previous session). `pruneOlderThan(30)` is
called at startup. `removeAllLogs()` deletes files but skips a file a running
build still holds open.

Sanitisation keeps the job name safe for a file name: anything outside
`[A-Za-z0-9._-]` becomes `_`.

### `PostBuildPipeline`

Stages, in order:

1. Validate `Intermediate/` / `Binaries/` options.
2. Ensure UAT actually produced the staging directory.
3. Remove `Intermediate/` when requested.
4. Remove `Binaries/` when requested.
5. Refuse to archive an empty package.
6. Compress when requested; verify the archive; then delete the staging folder.
7. Without ZIP, keep the folder and report it as the produced path.

`validatePluginDescriptor()` is a static pre-flight check: the file exists, has
the `.uplugin` extension, parses as JSON, and carries `FileVersion`. It is used
both by the runner before UAT and by `BuildQueue::validationProblems()`.

### Archivers

`SystemZipArchiver` uses `%SystemRoot%/System32/tar.exe` on Windows (deliberately
not `tar` from `PATH`, which may be Git/MSYS and may not write ZIP) and `bsdtar`
elsewhere. `NullArchiver` reports unavailability asynchronously. The pipeline
degrades to an unzipped folder when no backend is supported.

## 5. Adapters

### `BuildJob`

A `QObject` with `Q_PROPERTY` declarations, used from both C++ and QML. It is a
data object with change-guarded setters.

| Property | Type | Notes |
|---|---|---|
| `id` | `QString` | UUID, constant after creation |
| `name` | `QString` | plugin name |
| `version` | `QString` | plugin version |
| `pluginPath` | `QString` | path to the `.uplugin` |
| `distPath` | `QString` | output folder |
| `ueVersions` | `QStringList` | Engine versions to build |
| `platforms` | `QStringList` | all passed in one UAT call |
| `buildProfile` | `QString` | `Production` or `Debug` |
| `priority` | `QString` | `Normal`, `High`, `Urgent` |
| `optFAB` … `optValidation` | `bool` | packaging options |
| `status` | `QString` | `queued`/`building`/`done`/`failed`/`partial`/`cancelled` |
| `progress` | `int` | 0–100 |
| `message` | `QString` | short status text |
| `lastOutputPath` | `QString` | package folder or archive from the last success |

`toJson()` writes every field; `fromJson()` supplies defaults for missing keys
(`optFAB`/`optZIP`/`optCleanInter`/`optValidation` default to true,
`optCleanBin` to false, status to `queued`). `setOptFAB()` is a plain setter:
the FAB preset is applied by the UI, not hidden in C++.

### `BuildJobModel`

`QAbstractListModel` with one role per job field (`name`, `status`, `progress`,
`meta`, `ueVersionsStr`, `platformsStr`, `lastOutputPath`, …).

- `addJob(job)` re-parents the job, calls `beginInsertRows()`, connects signals.
- `removeJob(id)` finds the row, calls `beginRemoveRows()`, uses
  `deleteLater()`.
- `replaceAll(jobs)` is used by `JobStorage` on load/import.
- `connectJob()` emits `dataChanged()` with the specific roles affected, not a
  blanket refresh. `MetaRole`, `UeVersionsStrRole` and `PlatformsStrRole` are
  updated with their source lists.

### `BuildQueue`

The only backend object the UI calls for queue actions.

| Method | Purpose |
|---|---|
| `addJob(...)` → `QString` | create and persist a job; returns its id |
| `updateJob(...)` | update an editable job |
| `removeJob(id)` | cancel + remove + persist |
| `clearAll()` | cancel everything, clear the model |
| `startQueue()` | enqueue every `queued` job and unpause |
| `buildNow(id)` | enqueue one job immediately and unpause |
| `pauseQueue()` / `resumeQueue()` | stop/restart new starts |
| `cancelJob(id)` / `cancelAll()` | cancellation without disturbing other jobs |
| `isJobEditable(id)` | queued or finished jobs are editable; a building job is not |
| `validationProblems(...)` | one sentence per blocker, before a job is created |
| `openJobOutput(id)` | reveal the package/archive in the file manager |
| `exportJobs(path)` / `importJobs(path)` | JSON queue exchange |
| `logsFolder()` / `openLogsFolder()` / `clearLogs()` | log location and cleanup |
| `openJobLogFile(id)` | open the job's full log |

Signals: `runningChanged`, `activeCountChanged`, `pausedChanged`,
`maxParallelJobsChanged`, `jobAdded`, `jobRemoved`, `jobUpdated`,
`buildStarted`, `buildFinished`, `errorOccurred`, `statsChanged`,
`logsFolderChanged`.

Task flow:

1. `submit(job)` calls `planTasks()` → one `BuildTask` per Engine version.
2. A fresh `JobExecution` is registered; diagnostics for that job are cleared.
3. Tasks are enqueued; `TaskScheduler` starts them when a slot and the plugin
   are free.
4. `onTaskStarted` sets the job to `building`, opens the log file on the first
   task, and emits `buildStarted`.
5. `onTaskProgress` updates the execution aggregate and the job's averaged
   progress.
6. `onTaskLog` appends to `LogModel`, the per-job file, and (for errors and
   warnings) `DiagnosticModel`.
7. `onTaskFinished` updates the execution; only `isComplete()` finalizes the
   job, closes the log, emits `buildFinished` and persists.

Counters exposed to QML: `countBuilding`, `countQueued`, `countDone`,
`countFailed`.

### `JobStorage`

Persists the queue as:

```json
{ "jobs": [ { ... }, { ... } ] }
```

- `save(model)` schedules a write after 300 ms (coalesces rapid edits).
- `flush()` forces a pending write; called on destruction.
- `writeNow()` uses `QSaveFile` and `cancelWriting()` on a short write, so a
  crash cannot leave a truncated `jobs.json`.
- `load(model)` parses, resets interrupted `building` jobs to `queued`, and
  calls `replaceAll()`.
- `importFromFile()` replaces the model only when at least one job was parsed;
  a corrupt or empty file never erases the existing queue.
- `exportToFile()` writes the same format to a user-chosen path.

The file lives at `QStandardPaths::AppDataLocation/jobs.json`.

### `LogModel`

Append-only storage model plus a `QSortFilterProxyModel` exposed to QML:

- `appendLine(jobId, level, message)` with a FIFO cap (`setMaxEntries`).
- `setFilter(jobId)` / `clearFilter()`; an empty filter shows everything.
- `lineText(row)`, `allText()` (respects the active filter), `copy*` helpers.
- `clear()` and `clearForJob()`.
- Roles: timestamp, level, message, job id, formatted line.

The oldest lines are dropped at the cap. The full history is in the per-job
file, not here.

### `DiagnosticModel`

`OutputParser::parseDiagnostic()` already recovers file/line/column/message from
compiler output; this model collects them so the log panel can offer an
**Errors** view. It is a proxy over `DiagnosticEntryModel`:

- `ingest(jobId, message)` stores a recognised diagnostic and returns true.
- `setFilter(jobId)` / `clearFilter()`.
- `errorCount` counts errors separately from warnings.
- `revealFile(row)` opens the offending source file's folder.
- Cap: 500 entries, far below the log cap on purpose.

### `SettingsManager`

Owns `QSettings`, the `UnrealInstallRegistry` and detection.

- Engine API: `enginePathForVersion`, `isVersionConfigured`,
  `availableUeVersions`, `availableUeDisplayNames`, `addUnrealInstall`,
  `removeUnrealInstall`, `setUnrealInstallObsolete`, `browseUnrealInstall`,
  `detectUnrealInstalls`, `detectUnrealInstallsAsync`.
- Logs: `logsPath`, `setLogsPath`, `browseLogsPath`, `resetLogsPath`,
  `effectiveLogsPath`.
- General: `defaultDistPath`, `maxParallelJobs` (clamped 1–8),
  `checkUpdatesOnStartup`.
- Lifecycle: `save`, `load`, `reset`.
- Deprecated shims `ubtPath51`…`ubtPath55` and `ubtPathForVersion()` still back
  the older QML; new code uses the registry API.

`load()` migrates the old `ubt/pathXX` keys into the registry. `save()` writes
`unreal/installs` as compact JSON. `detectUnrealInstallsAsync()` sets
`detecting`, lets the UI paint, performs detection, then holds the busy state
briefly so a fast detection does not flash.

### `UnrealInstallModel`

Read-only `QAbstractListModel` over the registry, with roles `version`,
`displayName`, `enginePath`, `obsolete`, `autoDetected`, `usable`, and a
`count` property. Every mutation goes through `SettingsManager`, so there is one
write path.

### `UpdateChecker`

Compares the running version with the latest GitHub release tag. It is
deliberately quiet: offline, rate-limited or renamed-repository failures leave
the application unchanged. Nothing is downloaded or installed; finding an update
only reveals a link. `compareVersions()` is static and pure so ordering is
unit-tested without a network.

This is the project's only network feature, and the only reason `libs/QApi`
exists.
