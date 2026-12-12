# Plugin Builder Next Gen

[![Qt](https://img.shields.io/badge/Qt-6.8%2B-41CD52?logo=qt&logoColor=white)](https://www.qt.io/)
[![CMake](https://img.shields.io/badge/CMake-3.21%2B-064F8C?logo=cmake&logoColor=white)](https://cmake.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D4?logo=windows&logoColor=white)](#requirements)

**A desktop build queue for Unreal Engine plugins.** Configure your engine
installations once, queue several plugins and targets, and let the application
run the Unreal Build Tool jobs, stream the logs and package the artefacts.

> Documentation: [English](docs/en/README.md) · [Français](docs/fr/README.md)

---

## Table of contents

- [Overview](#overview)
- [Features](#features)
- [Architecture](#architecture)
- [Requirements](#requirements)
- [Quick start](#quick-start)
- [Using the application](#using-the-application)
- [Configuration](#configuration)
- [Logs](#logs)
- [Tests](#tests)
- [Installation and deployment](#installation-and-deployment)
- [Project layout](#project-layout)
- [Documentation](#documentation)
- [Security notes](#security-notes)
- [Known limitations](#known-limitations)
- [Contributing](#contributing)
- [License](#license)

## Overview

Plugin Builder Next Gen is a Qt 6 / QML front-end around Unreal Engine's
`UnrealBuildTool` (UBT). It is meant for plugin developers who repeatedly build
the same plugin for several engine versions and platforms.

A **job** describes one plugin, its output folder, the UE versions, the target
platforms, the build profile and packaging options. The queue expands a job into
one **task** per `(UE version, platform)` pair and runs them sequentially.

The application is deliberately local and file-based:

- job definitions are stored in a JSON file under the user's application data;
- engine paths and general preferences are stored with `QSettings`;
- each job has its own log file;
- no server, account or cloud service is involved.

## Features

- Multiple Unreal Engine installations, with automatic detection from the Epic
  registry, Epic Games Launcher manifests and common install folders.
- Automatic fallback from `RunUBT.bat` to `UnrealBuildTool.exe` when an engine
  installation does not ship the batch wrapper.
- Job queue with priority ordering (`Normal`, `High`, `Urgent`).
- One task per UE version × platform, with per-job progress and final status.
- Pause / resume, cancel one job, cancel the running job.
- Live log panel with per-job filtering and colour-coded levels.
- Persistent per-job log files under the application data folder.
- Packaging preset **Prepare for FAB** = ZIP export + clean `Intermediate` +
  clean `Binaries`.
- Optional `.uplugin` validation (`FileVersion` / JSON sanity check) before
  building.
- ZIP export using `zipper.exe` when available, otherwise `tar` on Windows or
  `zip` on Unix; the archive is verified before being renamed into place.
- Atomic queue persistence (`QSaveFile`), `.bak` backup and quarantine of
  corrupted `jobs.json`.
- Import/export of queue files, with schema and bounds validation.
- Single-instance protection.
- Qt Quick dark theme, accessible controls and themed combo boxes.
- Qt Test suite (15 tests) covering persistence, validation, multi-target
  accounting, fake UBT execution, stderr capture and ZIP creation.

## Architecture

```mermaid
flowchart LR
    UI["QML UI<br/>App.qml / MainScreen.qml"] -->|invokable calls| BQ[BuildQueue]
    BQ --> MODEL[BuildJobModel<br/>QAbstractListModel]
    BQ --> STORAGE[JobStorage<br/>jobs.json]
    BQ --> RUNNER[BuildRunner<br/>QProcess]
    RUNNER --> UBT["RunUBT.bat or<br/>UnrealBuildTool.exe"]
    RUNNER --> ZIP[ZipHelper]
    RUNNER -->|taskStarted / progress / log / taskFinished| BQ
    BQ --> LOG[LogModel]
    LOG --> UI
    SETTINGS[SettingsManager<br/>QSettings + UE detection] --> BQ
    SETTINGS --> UI
```

The UI never talks to QProcess directly. `BuildQueue` is the orchestrator; it
owns the model, storage, runner and per-job task counters. `BuildRunner` owns
the QProcess lifecycle. `SettingsManager` owns engine paths and detection.

A more detailed architecture, including the job/task state machine and the data
flow, is available in [docs/en/architecture.md](docs/en/architecture.md) and
[docs/fr/architecture.md](docs/fr/architecture.md).

## Requirements

- **Qt 6.8 or newer** (the reference build uses **Qt 6.11.1 MinGW 64-bit**).
- **CMake 3.21.1 or newer**.
- A C++17 compiler. The reference toolchain is **MinGW 13.1**.
- Unreal Engine installed, with either:
  - `Engine/Build/BatchFiles/RunUBT.bat`, or
  - `Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`.
- Windows is the primary and tested platform. The Qt/QML code is portable, but
  engine detection and process-tree termination are Windows-oriented.

## Quick start

```powershell
git clone <repository-url> pb-ng
cd pb-ng

# Use the MinGW bin directory of your Qt kit so cc1plus can find its DLLs.
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;$env:PATH"

cmake -S .\PluginBuilderNextGen `
      -B .\PluginBuilderNextGenApp-Debug `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64

cmake --build .\PluginBuilderNextGenApp-Debug --parallel
.\PluginBuilderNextGenApp-Debug\PluginBuilderNextGenApp.exe
```

Qt Creator users can simply open `PluginBuilderNextGen/CMakeLists.txt` and use
the provided kit; the default build directory is
`../PluginBuilderNextGenApp-Debug`.

> **Moving the repository:** CMake build trees contain absolute paths. Delete
> the build directory and configure from scratch after moving the project.

## Using the application

1. Open **Tools → Unreal Engine**.
2. Click **Auto complete**. The application detects installed engines and fills
   their UBT paths. Missing or invalid paths are replaced; existing valid paths
   are kept.
3. Browse manually if an engine is not detected. Delete removes a configured
   engine and its legacy settings entry.
4. Create a job: choose the `.uplugin`, the output folder, the UE versions and
   platforms, the build profile and priority.
5. Check **Prepare for FAB** if you want the ZIP + cleanup preset, or select
   the packaging options individually.
6. Click **Add to queue**, then **Build now** for one job or **Queue → Start**
   for all queued jobs.
7. Select a job in the sidebar to see its live log and per-job status.

`Run validation before build` parses the `.uplugin` JSON and checks that
`FileVersion` is present. A successful check is written to the job log as
`Plugin validation passed`.

## Configuration

The application uses `QSettings`:

| Platform | Location |
|---|---|
| Windows | `HKEY_CURRENT_USER\Software\Mecanes\PluginBuilderNextGen` |
| Linux | `~/.config/Mecanes/PluginBuilderNextGen.conf` |
| macOS | `~/Library/Preferences/com.Mecanes.PluginBuilderNextGen.plist` |

Main keys:

| Key | Meaning |
|---|---|
| `ubt/path51` … `ubt/path58` | UBT path for UE 5.1 … 5.8 (and dynamically detected versions) |
| `unreal/installs` | Legacy JSON array of engine installations (kept for compatibility) |
| `general/defaultDistPath` | Default output folder for new jobs |
| `general/checkUpdatesOnStartup` | Reserved preference |

Queue persistence:

```text
%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json
%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json.bak
%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.corrupt-YYYYMMDD-HHMMSS.json
```

The queue file is written atomically with `QSaveFile`, keeps one `.bak` copy and
quarantines unreadable files instead of silently clearing the queue. The format
is documented in [docs/en/configuration.md](docs/en/configuration.md).

## Logs

Each job writes to its own file:

```text
%APPDATA%\Mecanes\PluginBuilderNextGen\logs\<JobName>_<jobId8>.log
```

All tasks of the same job append to the same file. The live log panel filters by
job; `Clear` only clears the panel, not the historical file. The **Open logs
folder** action is available in Settings and in the Tools menu.

## Tests

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target pbng_tests
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

The suite runs without a GUI and covers:

- job JSON round-trip, validation and status normalisation;
- FAB preset enforcement;
- UBT argument construction and dangerous-value rejection;
- atomic storage, backup and corrupt-file quarantine;
- log filtering/trimming;
- model role updates and progress clamping;
- a real QProcess execution against a fake `RunUBT.bat`;
- stderr capture and error detection;
- multi-target job accounting;
- ZIP archive creation with `PK` magic verification.

## Installation and deployment

```powershell
cmake --install .\PluginBuilderNextGenApp-Debug --prefix .\dist
```

`qt_generate_deploy_qml_app_script()` copies the Qt runtime, QML plugins and the
MinGW runtime DLLs next to the executable, so the installed application runs
without Qt in `PATH`.

## Project layout

```text
pb-ng/
├─ README.md                  ← this file
├─ LICENSE                    ← MIT
├─ docs/
│  ├─ en/                     ← English developer documentation
│  └─ fr/                     ← documentation développeur en français
└─ PluginBuilderNextGen/
   ├─ CMakeLists.txt          ← root CMake project
   ├─ App/                    ← C++ backend
   ├─ PluginBuilderNextGen/   ← QML singleton module (QDS)
   ├─ PluginBuilderNextGenContent/ ← QML screens and components
   ├─ Dependencies/           ← generated Qt Quick Studio components
   ├─ tests/                  ← Qt Test suite
   └─ cmake/                  ← deployment helpers
```

## Documentation

| English | Français |
|---|---|
| [Documentation index](docs/en/README.md) | [Index de la documentation](docs/fr/README.md) |
| [Architecture](docs/en/architecture.md) | [Architecture](docs/fr/architecture.md) |
| [Backend](docs/en/backend.md) | [Backend](docs/fr/backend.md) |
| [QML UI](docs/en/ui.md) | [Interface QML](docs/fr/ui.md) |
| [Build & test](docs/en/build-and-test.md) | [Build & tests](docs/fr/build-and-test.md) |
| [Configuration](docs/en/configuration.md) | [Configuration](docs/fr/configuration.md) |
| [Security & limitations](docs/en/security.md) | [Sécurité & limites](docs/fr/security.md) |
| [FAQ](docs/en/faq.md) | [FAQ](docs/fr/faq.md) |
| [Contributing](docs/en/contributing.md) | [Contribuer](docs/fr/contributing.md) |

## Security notes

Imported queue files are treated as **untrusted input**:

- engine versions, platforms and paths are validated before being used in a
  command line;
- shell metacharacters (`&`, `|`, `<`, `>`, `^`, `%`, `!`, quotes, CR/LF) are
  rejected in command-line fields;
- UBT paths must point to an existing file;
- `jobs.json` writes are atomic, bounded and backed up;
- a single instance is enforced with `QLockFile`;
- ZIP output is written to a temporary file, checked for the `PK` signature and
  renamed atomically.

Building an Unreal plugin inherently executes the plugin's `Build.cs`; this is
an explicit developer action, not a sandbox. See
[docs/en/security.md](docs/en/security.md) for the full threat model.

## Known limitations

- **Prepare for FAB** is a preset (ZIP + cleanup). It does not generate a Fab
  marketplace folder layout yet.
- Build tasks run sequentially; there is no parallel build pool.
- Automatic engine detection is Windows-first. Other platforms may require
  manual browsing.
- Native file dialogs follow the operating system theme; the QML dark theme
  cannot restyle them.
- Qt Design Studio owns the generated QML module scaffolding and the
  `Dependencies/Components` tree.

## Contributing

Contributions are welcome. Please read
[docs/en/contributing.md](docs/en/contributing.md) (or the
[French version](docs/fr/contributing.md)) first.

Short version:

1. Keep changes focused and consistent with the existing style.
2. Add bilingual (EN/FR) documentation for every new class, function, property
   and non-trivial variable.
3. Add or update a Qt Test when you change backend behaviour.
4. Run `cmake --build … --target all` and `ctest` before opening a PR.
5. Do not commit build directories or generated Qt Design Studio artefacts.

## License

MIT — see [LICENSE](LICENSE). Copyright (c) 2026 Mecanes.Org.

## Acknowledgements

- [Qt](https://www.qt.io/) and Qt Quick Controls.
- Epic Games / Unreal Engine for UnrealBuildTool.
- The Qt Design Studio team for the generated QML scaffolding.
