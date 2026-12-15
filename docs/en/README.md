# Developer documentation (English)

This documentation explains **what** Plugin Builder Next Gen does, **how** the
code is organised, and **why** the main technical decisions were made.

## Who is this for?

- contributors who want to fix a bug or add a feature;
- maintainers who need to understand the scheduling and packaging pipeline;
- reviewers who need to check security and persistence behaviour;
- advanced users who want to script or troubleshoot builds.

## Reading order

1. [Architecture](architecture.md): layers, job/task model, scheduling, data flow.
2. [Backend](backend.md): PbCore classes, QML adapters, persistence, logs.
3. [QML UI](ui.md): screens, components, theme, bindings and dialogs.
4. [Build & test](build-and-test.md): toolchain, CMake, tests, deployment.
5. [Scripts](scripts.md): release and installer helpers, parameters and errors.
6. [Configuration](configuration.md): QSettings keys, UE detection, JSON schema.
7. [Security & limitations](security.md): trust boundaries and non-goals.
8. [FAQ](faq.md): common questions and troubleshooting.
9. [Contributing](contributing.md): style, comments, tests and review checklist.

## Quick facts

| Item | Value |
|---|---|
| Language | C++17 / QML (Qt 6.8+) |
| UI | Qt Quick Controls 2, Material dark theme |
| Build | CMake 3.21.1+, MinGW 13.1 reference kit |
| Reference Qt | 6.11.1 MinGW 64-bit |
| Persistence | JSON (`jobs.json`) + `QSettings` |
| Tests | Qt Test / CTest: 11 suites |
| License | MIT |

## Screenshots

![Main screen with a queued job selected](../images/main-screen.png)

See [QML UI](ui.md#screenshots) for the Settings pages.

## The 30-second version

The codebase has **two layers**.

**PbCore** (`App/core/`) is plain Qt Core business logic. It knows nothing about
QML: it defines a `BuildTask`, aggregates tasks into a `JobExecution`, schedules
them with a `TaskScheduler`, runs UAT through a `ProcessTaskRunner`, builds the
command line in `UatCommandBuilder`, and packages the output with
`PostBuildPipeline`.

**Adapters** (`App/*.h/.cpp`) expose that logic to QML. `BuildQueue` is the
single facade the interface talks to; `BuildJob` and `BuildJobModel` hold the
queue, `JobStorage` persists it, `SettingsManager` owns preferences and the
Unreal Engine registry, `LogModel`/`DiagnosticModel` hold the live output, and
`UpdateChecker` performs the optional GitHub release check.

A **job** describes one plugin and its targets. It expands into one **task per
Unreal Engine version**; every selected platform is passed to a single UAT call
per version. `TaskScheduler` runs up to `maxParallelJobs` plugins at once, but
never two versions of the same plugin simultaneously. A job is only marked
`done` once all of its tasks succeeded.

## Source tree

```text
PluginBuilderNextGen/
├─ App/
│  ├─ core/                  PbCore: business logic, Qt Core only
│  │  ├─ model/              job and task types, status aggregation
│  │  ├─ exec/               scheduler, process runner, UAT command, parser
│  │  ├─ config/             Unreal Engine registry and detection
│  │  ├─ io/                 per-job log writer
│  │  └─ post/               packaging pipeline and archiving
│  ├─ *.cpp                  adapters for QML (models, controllers)
│  └─ main.cpp               object graph and QML context properties
├─ PluginBuilderNextGen/     QML singleton module
├─ PluginBuilderNextGenContent/  QML screens and components
├─ Dependencies/             generated Qt Quick Studio components
├─ tests/                    Qt Test suites
└─ i18n/                     translations
libs/QApi/                   HTTP library (submodule), used by the update check
```

`PbCore` deliberately depends on Qt Core alone: no Quick, no Widgets, no QML.
That is what lets the tests link it directly and exercise the scheduler without
ever starting a GUI.

## Documentation mirrors

Every page in this folder has a French counterpart in
[`docs/fr/`](../fr/README.md).
