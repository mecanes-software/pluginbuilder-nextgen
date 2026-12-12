# Developer documentation (English)

This documentation explains **what** Plugin Builder Next Gen does, **how** the
code is organised, and **why** the main technical decisions were made.

## Who is this for?

- contributors who want to fix a bug or add a feature;
- maintainers who need to understand the queue/runner state machine;
- reviewers who need to check security and persistence behaviour;
- advanced users who want to script or troubleshoot builds.

## Reading order

1. [Architecture](architecture.md) — components, job/task model, data flow.
2. [Backend](backend.md) — C++ classes, signals, persistence, process runner.
3. [QML UI](ui.md) — screens, components, theme, bindings and dialogs.
4. [Build & test](build-and-test.md) — toolchain, CMake, tests, deployment.
5. [Configuration](configuration.md) — QSettings keys, UE detection, JSON schema.
6. [Security & limitations](security.md) — trust boundaries and non-goals.
7. [FAQ](faq.md) — common questions and troubleshooting.
8. [Contributing](contributing.md) — style, comments, tests and review checklist.

## Quick facts

| Item | Value |
|---|---|
| Language | C++17 / QML (Qt 6.8+) |
| UI | Qt Quick Controls 2, Material dark theme |
| Build | CMake 3.21.1+, MinGW 13.1 reference kit |
| Reference Qt | 6.11.1 MinGW 64-bit |
| Persistence | JSON (`jobs.json`) + `QSettings` |
| Tests | Qt Test / CTest (15 tests) |
| License | MIT |

## The 30-second version

`BuildQueue` is the orchestrator exposed to QML. It owns a `BuildJobModel`
(list of jobs), a `JobStorage` (atomic JSON persistence), a `BuildRunner`
(QProcess driver) and a `LogModel`.

A **job** describes one plugin and its targets. `BuildQueue` expands a job into
one **task** per `(UE version, platform)` pair. `BuildRunner` executes the tasks
sequentially with `RunUBT.bat` or `UnrealBuildTool.exe`, streams the output to
`BuildQueue`, which updates the job status, the live log and the per-job log
file. On success, optional cleanup and ZIP export complete the task before the
next one starts.

`SettingsManager` owns engine paths and general preferences. Its
`autoCompleteUbtPaths()` method detects Epic installations from the registry,
launcher manifests and common install folders.

## Source tree

```
PluginBuilderNextGen/
├─ App/                          C++ backend
│  ├─ buildjob.*                 job data model + JSON + FAB preset
│  ├─ buildjobmodel.*            QAbstractListModel exposed to QML
│  ├─ buildqueue.*               orchestrator / public QML API
│  ├─ buildrunner.*              QProcess lifecycle + UBT/ZIP/cleanup
│  ├─ jobstorage.*               atomic JSON persistence
│  ├─ logmodel.*                 filtered live log model
│  ├─ settingsmanager.*          QSettings + UE detection
│  ├─ ziphelper.*                ZIP creation with tool fallbacks
│  └─ main.cpp                   object graph + single instance
├─ PluginBuilderNextGen/         QML singleton module
├─ PluginBuilderNextGenContent/  QML screens and components
├─ Dependencies/                 generated Qt Quick Studio components
├─ tests/                        Qt Test suite
└─ cmake/                        deployment helpers
```

## Documentation mirrors

Every page in this folder has a French counterpart in
[`docs/fr/`](../fr/README.md).
