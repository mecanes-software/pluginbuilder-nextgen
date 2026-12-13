# Architecture

## 1. Goals and constraints

Plugin Builder Next Gen is a local desktop application that automates Unreal
Engine plugin builds. Its design follows a few constraints:

1. **No server**: everything is file-based under the user's application data.
2. **No worker threads**: long-running work is done by `QProcess` asynchronously.
   The event loop stays responsive without introducing shared mutable state.
3. **Bounded concurrency**: several plugins may build at once, but a single
   plugin never builds two Engine versions simultaneously. Default parallelism
   is 1; it is configurable when the machine and the workflow justify more.
4. **Defensive input handling**: queue files can be imported from other
   machines and are treated as untrusted.
5. **Recoverable persistence**: a crash or full disk must not silently destroy
   the queue.

## 2. Layers

The project is split into a business-logic library and a QML adapter layer.

| Layer | Location | Depends on | Responsibility |
|---|---|---|---|
| **PbCore** | `App/core/` | Qt Core | Task model, scheduling, process execution, UAT command, output parsing, UE registry, logs, packaging |
| **Adapters** | `App/*.h`, `App/*.cpp` | PbCore + Qt Quick | QML-facing properties, models, storage, settings, update check |
| **UI** | `PluginBuilderNextGenContent/` | Adaptaters via context properties | Rendering and user interaction only |

`PbCore` is a static library (`PbCore`) built from `App/core/CMakeLists.txt`.
The adapter layer and the tests link it directly. Nothing in `PbCore` includes
Qt Quick or QML.

## 3. Component map

| Component | Layer | Responsibility | Key file |
|---|---|---|---|
| `TaskScheduler` | core | Runs up to N plugins concurrently, in priority order; retries lost UAT races; cancellation and pause | `core/exec/TaskScheduler.*` |
| `ITaskRunner` | core | Abstract one-task executor; the test seam | `core/exec/ITaskRunner.h` |
| `ProcessTaskRunner` | core | One `QProcess` + one packaging pipeline per task; graceful then forceful termination | `core/exec/ProcessTaskRunner.*` |
| `UatCommandBuilder` | core | Pure translation of a `BuildTask` into a `RunUAT.bat BuildPlugin` invocation | `core/exec/UatCommandBuilder.*` |
| `OutputParser` | core | Progress, severity and compiler diagnostics from UAT output | `core/exec/OutputParser.*` |
| `BuildTask` | core | One atomic unit: one plugin × one UE version, all platforms in one call | `core/model/BuildTask.*` |
| `JobExecution` | core | Aggregates task statuses and progress into a job status | `core/model/JobExecution.*` |
| `BuildTypes` | core | Enums and value types; stable string keys for JSON | `core/model/BuildTypes.*` |
| `UnrealInstallRegistry` | core | Runtime list of Engine installations, JSON persistence | `core/config/UnrealInstallRegistry.*` |
| `UnrealDetector` | core | Discovery from Launcher manifest, registry and common install folders | `core/config/UnrealInstallRegistry.*` |
| `PlatformSupport` | core | Pre-flight check for obviously unavailable target platforms | `core/config/PlatformSupport.*` |
| `JobLogWriter` | core | Full per-job log file, independent of the capped in-memory model | `core/io/JobLogWriter.*` |
| `PostBuildPipeline` | core | Validate, clean, archive and deliver a UAT package | `core/post/PostBuildPipeline.*` |
| `IArchiver` / `SystemZipArchiver` | core | Compression backend selection and verification | `core/post/*` |
| `BuildQueue` | adapter | QML facade; owns model, storage, scheduler, log writer and executions | `App/buildqueue.*` |
| `BuildJob` | adapter | Job data, properties, JSON serialization | `App/buildjob.*` |
| `BuildJobModel` | adapter | `QAbstractListModel` of jobs; roles for QML | `App/buildjobmodel.*` |
| `JobStorage` | adapter | Atomic JSON persistence with debounced writes | `App/jobstorage.*` |
| `LogModel` | adapter | Live log entries with per-job filtering and FIFO trimming | `App/logmodel.*` |
| `DiagnosticModel` | adapter | Compiler errors extracted from the log, filterable by job | `App/diagnosticmodel.*` |
| `SettingsManager` | adapter | QSettings, Engine registry, logs path, parallelism, detection | `App/settingsmanager.*` |
| `UnrealInstallModel` | adapter | Read-only list model over the registry | `App/unrealinstallmodel.*` |
| `UpdateChecker` | adapter | GitHub release check through QApi | `App/updatechecker.*` |
| `main.cpp` | adapter | Object graph, translator, QML context properties | `App/main.cpp` |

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

## 4. Job and task model

### Job

A job is the user-facing unit:

- name and version;
- `.uplugin` path;
- output folder;
- list of UE versions;
- list of target platforms;
- build profile (`Production` → `-Rocket`, `Debug` → no `-Rocket`);
- priority (`Normal`, `High`, `Urgent`);
- packaging options (`optFAB`, `optZIP`, `optCleanInter`, `optCleanBin`,
  `optValidation`);
- runtime status, progress, message and last output path.

A job is **not** a single UAT invocation when several Engine versions are
selected.

### Task

`pb::BuildTask` is one atomic build:

```text
taskId, jobId, jobName, jobVersion
pluginPath, outputRoot, ueVersion, enginePath, platforms
profile, options, priority
```

A job with `UE 5.4, 5.5` and `Win64, Linux` produces **two** tasks, not four.
UAT's `BuildPlugin` compiles the shared modules once and packages every platform
given in `-TargetPlatforms=Win64+Linux` into one output tree, which is also the
layout FAB expects. Splitting per platform would recompile everything twice and
produce two incompatible packages.

Each task gets a distinct `stagingDir()` containing the plugin name, version,
Engine version and a short id. Two tasks of the same job therefore never write
to the same folder, which is what makes parallel execution safe without locks.

### Job status

`pb::JobExecution` derives the job status from its tasks; no task callback sets
the job status directly.

| Status | Meaning |
|---|---|
| `queued` | waiting for a free scheduler slot |
| `building` | at least one task is running |
| `done` | every task succeeded |
| `failed` | every task failed |
| `partial` | mixed outcome: some succeeded, others failed or were cancelled |
| `cancelled` | every task was cancelled |

Progress is averaged across tasks: a two-version job with one task at 100% and
one at 0% reads 50%. A succeeded task counts as 100; a failed or cancelled task
keeps its last known percentage, so the bar never jumps backwards.

```mermaid
stateDiagram-v2
    [*] --> queued
    queued --> building: first task starts
    building --> building: task finished, remaining > 0
    building --> done: all tasks succeeded
    building --> failed: all tasks failed
    building --> partial: mixed outcome
    building --> cancelled: all tasks cancelled
    done --> queued: run again
    failed --> queued: retry
    partial --> queued: retry
```

## 5. Scheduling

`TaskScheduler` is the concurrency engine. It uses **no threads**: each runner
owns its own `QProcess`, and Qt's event loop multiplexes them.

### Slots

A slot holds a **plugin**, not a task. With `maxParallelJobs = 3`, three
plugins build side by side, each running its Engine versions one after another.
A plugin becomes eligible again as soon as its current version finishes.

This avoids the two forms of contention measured on Windows:

- two UAT runs from the same Engine installation collide on AutomationTool's
  named mutex (2 min 15 s of a slot waiting for nothing);
- two plugins on different Engine versions can race over UnrealBuildTool's
  shared rules assembly.

`ProcessTaskRunner` also passes `-WaitForUATMutex` to UAT, so a build started
outside the application is waited for rather than killed.

### Priority

Pending tasks are sorted by descending priority with a **stable** sort, so equal
priorities keep insertion order (FIFO). Priority never preempts a task that has
already started: killing a running UAT to start a more urgent one would waste
the work already done.

### Retries

A failed task is replayed only when the runner marks it `retryable`. That flag
is set when UAT lost the race over the shared BuildRules directory — a failure
the user cannot act on. `maxAttempts` defaults to 3; `retryDelayMs` defaults to
0. An ordinary compile failure is never retried.

### Cancellation and pause

- `cancelJob(jobId)` drops that job's pending tasks, asks its running tasks to
  stop, and leaves every other job untouched.
- `cancelAll()` stops everything.
- `setPaused(true)` stops starting new tasks but lets running ones finish.
- A cancelled process is reported as `Cancelled`, never `Failed`, even though a
  killed process exits with a non-zero code.

Termination is graceful first: `terminate()`, then `kill()` after a 5-second
grace period, so UAT can clean up its child compilers.

## 6. Packaging pipeline

After UAT reports success, `ProcessTaskRunner` hands the staging directory to
`PostBuildPipeline`:

1. **Validate** (before UAT starts, when `optValidation` is on): the `.uplugin`
   exists, parses as JSON and carries the fields UAT needs.
2. **Check the package exists**: a zero exit code with no output folder is a
   failure, not a success.
3. **Clean `Intermediate/`** when requested; stop on failure.
4. **Clean `Binaries/`** when requested; stop on failure.
5. **Refuse an empty package**: cleaning everything out and zipping nothing is
   reported as an error with an actionable message.
6. **Archive** when requested. The archive is written under the output folder as
   `<packageName>.zip`; the staging folder is deleted only after a verified
   archive exists.
7. **Deliver**: without ZIP, the staging folder is the result.

If no archiver is available, the package is kept as a folder and the job still
succeeds with a warning. A failed compression never deletes a successful build.

The five packaging options are independent. The **Prepare for FAB** checkbox is
a UI convenience: ticking it ticks ZIP, "Delete Intermediate" and "Delete
Binaries" (see `MainScreen.qml`); unticking any of them afterwards is respected
by the pipeline. There is no hidden forcing in C++.

## 7. Logging

Two logs exist for two different purposes:

| Log | Cap | Purpose |
|---|---|---|
| `LogModel` | configurable, FIFO | Live panel; fast, bounded, filterable by job |
| `JobLogWriter` | none | Full per-job file, kept after the build |

The in-memory model drops its oldest lines when a chatty build fills the cap —
exactly where the first error usually is. The file keeps everything UAT said.

Log files are named:

```text
<AppData>/logs/<sanitisedJobName>_<yyyyMMdd-HHmmss>_<jobId8>.log
```

Each run starts a new file. A header line records the job name and start time;
each line is `[hh:mm:ss] [LEVEL] message`. Files older than 30 days are pruned
at startup.

## 8. Process control and progress

- `QProcess` runs asynchronously; the UI is never blocked.
- `stdout` and `stderr` are merged so interleaved output keeps UAT's order.
  Severity comes from the line content, never from the stream it arrived on.
- `OutputParser` maps UAT's `[X/Y]` counter to 0–85%; packaging uses the
  remaining 15%. UAT restarts its counter for every platform, so the runner
  counts cycles and spreads them over the target count, clamping progress so it
  never moves backwards.
- `OutputParser` also recognises MSVC/Clang diagnostics and the shared
  BuildRules lock message.

## 9. Persistence

`JobStorage` writes `jobs.json` with `QSaveFile` (temporary file + atomic
commit). Writes are debounced by 300 ms so editing a job field by field does not
re-serialize the whole queue on every keystroke. `flush()` is called on
destruction.

On load, a job left in `building` from an interrupted session is reset to
`queued` with an explanatory message, so it can be restarted without being
recreated.

Settings are stored in `QSettings`; the Engine registry is a compact JSON
document under `unreal/installs`. See [Configuration](configuration.md).

## 10. Design rules

- QML never creates a `QProcess`, parses queue files or writes settings.
- `BuildQueue` is the only owner of job/task accounting.
- `TaskScheduler` owns concurrency, retries and cancellation.
- `ProcessTaskRunner` owns one process and one packaging pipeline.
- `UatCommandBuilder` is the only place that knows UAT's command line.
- `JobStorage` is the only writer of `jobs.json`.
- `SettingsManager` is the only owner of `QSettings` and the Engine registry.
- `JobLogWriter` is the only writer of per-job log files.
- New statuses are added to `pb::JobStatus` / `pb::TaskStatus` and handled by
  `JobExecution` and `BuildQueue`.
