# Architecture

## 1. Goals and constraints

Plugin Builder Next Gen is a local desktop application that automates Unreal
Engine plugin builds. Its design follows a few constraints:

1. **No server**: everything is file-based under the user's application data.
2. **One UI thread**: the backend is event-driven; long-running work is done by
   `QProcess` asynchronously, not by worker threads.
3. **Sequential by default**: one build task at a time avoids CPU/memory
   contention and file-lock issues in UBT.
4. **Defensive input handling**: queue files can be imported from other
   machines and are treated as untrusted.
5. **Recoverable persistence**: a crash or full disk must not silently destroy
   the queue.

## 2. Component map

| Component | Responsibility | Key file |
|---|---|---|
| `BuildQueue` | Orchestrator exposed to QML; owns model/storage/runner; task accounting; cancellation; logs; import/export | `App/buildqueue.*` |
| `BuildJob` | Job data, properties, JSON serialization, FAB preset | `App/buildjob.*` |
| `BuildJobModel` | `QAbstractListModel` of jobs; roles for QML | `App/buildjobmodel.*` |
| `BuildRunner` | QProcess lifecycle; UBT arguments; validation; timeout; process tree kill; cleanup; ZIP hand-off | `App/buildrunner.*` |
| `JobStorage` | Atomic JSON persistence, backup, quarantine, schema limits | `App/jobstorage.*` |
| `LogModel` | Live log entries with per-job filtering and FIFO trimming | `App/logmodel.*` |
| `SettingsManager` | QSettings, engine paths, UE detection, auto-complete, deletion | `App/settingsmanager.*` |
| `ZipHelper` | ZIP tool selection and verified archive creation | `App/ziphelper.*` |
| `main.cpp` | Object graph, single instance, QML context properties | `App/main.cpp` |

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

## 3. Job and task model

### Job

A job is the user-facing unit:

- name and version;
- `.uplugin` path;
- output folder;
- list of UE versions;
- list of target platforms;
- build profile (`Production` → Shipping, `Debug` → Development);
- priority (`Normal`, `High`, `Urgent`);
- packaging options (`optFAB`, `optZIP`, `optCleanInter`, `optCleanBin`,
  `optValidation`);
- runtime status, progress and message.

A job does **not** correspond to one UBT invocation when several targets are
selected.

### Task

`BuildRunner::BuildTask` is one atomic build:

```text
jobId × pluginPath × distPath × ueVersion × platform × buildProfile × options
```

For a job with `UE 5.4, 5.5` and `Win64, Linux`, `BuildQueue` creates four
tasks. `BuildRunner` executes them one after the other.

### Job status

| Status | Meaning |
|---|---|
| `queued` | waiting for the runner |
| `building` | at least one task is running |
| `done` | all tasks finished successfully |
| `failed` | at least one task failed, or the job could not start |
| `partial` | imported/legacy partial build; editable and restartable |
| `cancelled` | reserved for explicit cancellation flows |

`BuildQueue` keeps a `JobProgress` record per job (`total`, `remaining`,
`success`) so a job is only marked `done` after **all** tasks complete.

```mermaid
stateDiagram-v2
    [*] --> queued
    queued --> building: first task starts
    building --> building: task finished, remaining > 0
    building --> done: all tasks successful
    building --> failed: last task failed
    queued --> queued: cancel before start
    building --> queued: cancel running
    partial --> building: restart via Start/Build now
```

## 4. Data flow

### 4.1 Adding a job

```mermaid
sequenceDiagram
    participant UI as QML form
    participant BQ as BuildQueue
    participant BJ as BuildJob
    participant BJM as BuildJobModel
    participant JS as JobStorage

    UI->>BQ: addJob(...)
    BQ->>BQ: validateJobInput()
    BQ->>BJ: create + setters
    BQ->>BJM: addJob()
    BQ->>JS: save() (QSaveFile)
    BQ-->>UI: job id
```

`validateJobInput()` rejects empty/invalid paths, missing `.uplugin`, unsafe
shell characters, empty target lists, invalid UE versions and invalid platform
names. The output folder is created if needed.

### 4.2 Starting the queue

```mermaid
sequenceDiagram
    participant UI as QML
    participant BQ as BuildQueue
    participant BR as BuildRunner
    participant UBT as UBT process

    UI->>BQ: startQueue()
    BQ->>BQ: collect queued jobs, sort by priority
    loop each job
        BQ->>BQ: validate + compute total tasks
        BQ->>BR: enqueue(task) × N
    end
    BR->>UBT: start() (one at a time)
    UBT-->>BR: stdout + stderr (merged)
    BR-->>BQ: taskStarted / progressChanged / logLine
    BQ-->>UI: update model + LogModel
    UBT-->>BR: finished()
    BR-->>BQ: taskFinished(jobId, success)
    BQ->>BQ: remaining--, status/progress
    BR->>UBT: next task
```

### 4.3 Completion

When the last task of a job finishes:

1. `BuildRunner::finishCurrentTask()` optionally runs cleanup, then ZIP.
2. `taskFinished(jobId, success)` is emitted exactly once.
3. `BuildQueue::onRunnerFinished()` decrements the counter, sets `done`/`failed`,
   emits `buildFinished` and persists.
4. `recomputeRunning()` derives `running` from the runner state, not from the
   UI status.

### 4.4 Cancellation

- Queued tasks of the job are removed from `BuildRunner::m_queue`.
- The running process is terminated with `taskkill /PID <pid> /T /F` on Windows,
  then `QProcess::kill()`.
- `BuildQueue` keeps a `m_cancelledJobs` set so the late `finished()` signal
  does not mark the job as failed; it returns to `queued`.

### 4.5 Pause / resume

Pause sets a flag in `BuildQueue` and `BuildRunner`. The current process
continues; no new task starts until `resumeQueue()`.

### 4.6 Import / export

`JobStorage::importFromFile()` parses into a temporary list and only replaces
the model on success. `BuildQueue::importJobs()` refuses to import while a build
is running and persists the imported queue immediately.

## 5. Persistence lifecycle

```mermaid
flowchart TD
    A[App start] --> B{Jobs.json exists?}
    B -- no --> C[empty model]
    B -- yes --> D[read + size check]
    D --> E{valid JSON/schema?}
    E -- no --> F[rename jobs.corrupt-<timestamp>]
    F --> C
    E -- yes --> G[normalize IDs/status/progress]
    G --> H[replace model]
    H --> I[user actions]
    I --> J[save with QSaveFile]
    J --> K[copy previous to jobs.json.bak]
    K --> L[commit atomically]
```

- **Atomic write**: `QSaveFile` writes to a temporary file and commits by rename.
- **Backup**: the previous `jobs.json` is copied to `jobs.json.bak` before the
  commit.
- **Quarantine**: unreadable/oversized files are renamed, never deleted.
- **Limits**: 16 MiB and 5,000 jobs.
- **IDs**: empty/invalid/duplicate UUIDs are regenerated during load.

## 6. Threading model

The backend runs on the GUI thread. `QProcess` performs I/O asynchronously and
delivers signals through the event loop. There are no worker threads, mutexes or
shared mutable state between threads.

Consequences:

- no data races in the queue/model;
- a blocking operation (disk scan during UE detection, large JSON save) can
  briefly block the UI;
- the runner is intentionally sequential, which simplifies task accounting and
  avoids concurrent UBT builds competing for the same files.

## 7. Extension points

| Need | Where to extend |
|---|---|
| New packaging step | `BuildRunner::finishCurrentTask()` / `postProcess()` |
| New platform | QML chips + `BuildRunner::isSafePlatform()` (regex/whitelist) |
| Parallel builds | introduce a pool of `BuildRunner` instances; update task accounting |
| New setting | `SettingsManager` + Settings dialog |
| New job field | `BuildJob`, `BuildJobModel::Roles`, JSON, QML form |
| New queue format version | `JobStorage::parseJson()` / `serializeJson()` |

See [backend.md](backend.md) for class-level details.
