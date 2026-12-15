# Plugin Builder Next Gen

![Qt](https://img.shields.io/badge/Qt-6.8%2B-green.svg) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg) ![License](https://img.shields.io/badge/License-MIT-yellow.svg)

> Build, package and export Unreal Engine plugins for [FAB](https://www.fab.com/sellers/Mecanes) — several at a time, from one screen.

🇫🇷 [Version française](README_FR.md)

---

## Table of Contents

- [What it does](#what-it-does)
- [Screenshots](#screenshots)
- [Building several plugins at once](#building-several-plugins-at-once)
- [Requirements](#requirements)
- [Building from source](#building-from-source)
- [Running the tests](#running-the-tests)
- [How a build works](#how-a-build-works)
- [Project layout](#project-layout)
- [Translations](#translations)
- [Developer documentation](#developer-documentation)
- [License](#license)
- [Contact](#contact)

---

## What it does

You point it at a `.uplugin` file, tick the engine versions and platforms you
target, and it produces a distributable package for each version — cleaned,
zipped and named the way FAB expects.

| | |
|---|---|
| **Plugin queue** | Queue several plugins and walk away; each is built across every engine version you ticked. |
| **Job queue** | Add jobs, reorder by priority, run them all or one at a time. |
| **Per-job logs** | Each build has its own log, filtered per job, with severities parsed from the UAT output. |
| **Individual cancel** | Stop one build without touching the others. |
| **Auto-detected engines** | Installed Unreal Engine versions are found on first launch; any version can be added by hand. |
| **FAB packaging** | Strips `Intermediate/` and `Binaries/`, archives the package, and names it `Plugin_UE5.4_v1.0.zip`. |
| **Pre-flight validation** | The `.uplugin` is checked before a build starts, so a typo costs a second instead of ten minutes. |
| **Crash recovery** | A build interrupted by a crash comes back as queued, ready to run again. |

---

## Screenshots

![Main screen with a queued job selected](docs/images/main-screen.png)

**Settings — Unreal Engine**

![Unreal Engine settings](docs/images/settings-unreal-engine.png)

**Settings — Build**

![Build settings](docs/images/settings-build.png)

---

## Building several plugins at once

This is the part that changed most from the previous generation.

A **job** is one plugin. A **task** is that plugin built for one engine
version, with every selected platform packaged together in a single UAT call —
which is both faster than one call per platform and the layout FAB expects.

So a job targeting UE 5.4 and 5.5, on Win64 and Android, becomes two tasks:

```
EOSAuth · UE 5.4 · Win64+Android
EOSAuth · UE 5.5 · Win64+Android
```

A slot holds a **plugin**, not a task. Each worker takes one plugin, builds its
engine versions in the order they were queued, and picks up the next plugin
only once it is done:

```
worker 1   EOSAuth 5.4  ██████  →  EOSAuth 5.5  ██████  →  EOSAuth 5.6  ███
waiting    ASA 5.4, ASA 5.5, ASA 5.6
```

**The number of workers ships at 1**, because on a single Windows account
running two plugins at once buys nothing. Both halves of that were measured on
a real two-plugin queue:

- *Same engine version.* AutomationTool holds a mutex derived from the path of
  its own `AutomationTool.dll`. We pass `-WaitForUATMutex`, so the second run
  waits rather than aborting — it waited 2 min 15 s with its slot doing
  nothing, then took as long as if it had simply been queued.
- *Different engine versions.* These do run side by side, and they race over
  UnrealBuildTool's rules assembly. For an installed engine that is compiled
  into `%LOCALAPPDATA%\UnrealEngine\Intermediate\Build\BuildRules`, a path
  carrying neither the engine version nor a build id, so every concurrent build
  on the account shares it. Five tasks died there in a single run; four
  recovered on a retry and one did not.

Raising the limit therefore costs reliability without saving time. It stays a
setting, for machines where that is not true.

A build that loses that race is replayed rather than reported as broken: the
failure is recognised by its message and the task is run again, up to three
attempts. `-WaitForUATMutex` also means a build started outside this
application — from the editor, say — makes ours wait instead of fail.

Two builds is the default on purpose: UAT already saturates several cores, and
past two or three concurrent builds the gain collapses under disk and memory
contention.

A job only reports **done** once *all* of its tasks are — if UE 5.4 builds and
UE 5.5 fails, the job reads *partially failed*, because neither "done" nor
"failed" would be honest.

Cancelling a job stops its tasks and drops its queued ones, and leaves every
other build running. A cancelled build is reported as **cancelled**, never as
failed, so you can tell "I stopped this" from "this is broken".

---

## Requirements

| Tool | Version |
|---|---|
| Qt | 6.8 or newer |
| CMake | 3.21.1+ |
| Compiler | C++17 — MSVC 2022 and MinGW 13 are both tested |
| Unreal Engine | Any version with `Engine/Build/BatchFiles/RunUAT.bat` |

Windows 10 (1803) or newer for the archiving step, which uses the ZIP support
already present in the system. No third-party library, no Python, nothing to
ship alongside the executable.

---

## Building from source

```bash
git clone --recurse-submodules https://github.com/Mecanes-Org/pluginBuilder-nextgen.git
cd pluginBuilder-nextgen
```

If you already cloned without the flag:

```bash
git submodule update --init
```

Then configure and build:

```bash
cmake -S PluginBuilderNextGen -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.11.1/mingw_64
cmake --build build
```

> **Windows note.** Build in a short path such as `<short-build-path>`. A deep build
> directory pushes generated file paths past the 260-character limit, and MSVC
> fails with `C1041: cannot open program database` — an error that looks like a
> code problem but is not.

---

## Building a portable Windows release

### From Qt Creator (recommended)

This assumes Qt Creator already configures and builds the project.

#### 1. Build in Release

1. Open `PluginBuilderNextGen/CMakeLists.txt` in Qt Creator.
2. At the bottom left, click the selected kit and choose a **Release** kit
   (for example `Desktop Qt 6.11.1 MinGW 64-bit`). Do not stay in Debug.
3. Click the **Build** hammer and wait for compilation to finish.

#### 2. Find the executable

1. Open the **Compile Output** pane in Qt Creator.
2. Note the build directory printed at the start of the build. It looks like
   `build-PluginBuilderNextGenApp-Desktop_Qt_6_11_1_MinGW_64_bit-Release`.
3. Open that directory in Windows Explorer.
4. Find `PluginBuilderNextGenApp.exe`:
   - with MinGW or Ninja it is usually at the root of the build directory;
   - with MSVC it may be in a `Release\` subdirectory.
5. Copy **only the executable**, not the whole build directory.

#### 3. Create `dist` and copy the executable

1. At the repository root (the folder containing `README.md`), create an empty
   folder named `dist`.
2. Copy `PluginBuilderNextGenApp.exe` into `dist`.
3. Check that the path is `dist\PluginBuilderNextGenApp.exe`.

#### 4. Open PowerShell inside `dist`

1. Open the `dist` folder in Windows Explorer.
2. Click the **address bar** (the one showing the path, not the search box).
3. Clear the path, type `powershell`, and press **Enter**.
4. A PowerShell window opens, already positioned in `dist`.
5. Check:

   ```powershell
   Get-Location
   Get-ChildItem
   ```

   `Get-Location` must show the `dist` folder, and `Get-ChildItem` must list
   `PluginBuilderNextGenApp.exe`.

#### 5. Deploy Qt

1. Set the Qt kit directory used for the build:

   ```powershell
   $QtDir = "C:\Qt\6.11.1\mingw_64"
   ```

   Replace this value with the path to **your** Qt kit. The folder must contain
   `bin\windeployqt.exe`.

2. Check that the tool exists:

   ```powershell
   Test-Path "$QtDir\bin\windeployqt.exe"
   ```

   The result must be `True`. If it is `False`, fix `$QtDir`.

3. Run the deployment:

   ```powershell
   & "$QtDir\bin\windeployqt.exe" `
     --release --compiler-runtime `
     --qmldir "..\PluginBuilderNextGen\PluginBuilderNextGenContent" `
     ".\PluginBuilderNextGenApp.exe"
   ```

   `--qmldir` points at the source QML folder; this assumes `dist` is at the
   repository root. `--compiler-runtime` adds the MinGW DLLs.

4. Wait for completion. `dist` must now contain `Qt6Core.dll`, `Qt6Gui.dll`,
   `Qt6Qml.dll`, a `platforms` folder, a `qml` folder, and so on.

#### 6. Copy the licence and README files

Still in PowerShell, from `dist`:

```powershell
Copy-Item ..\LICENSE, ..\README.md, ..\README_FR.md .
```

#### 7. Test the package

Still in `dist`:

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\PluginBuilderNextGenApp.exe
```

The application must open. If it starts while Qt is not on `PATH`, the package
is self-contained.

#### 8. Create the ZIP

Still in `dist`:

```powershell
Compress-Archive -Path * `
  -DestinationPath ..\PluginBuilderNextGen-0.3.0-win64.zip
```

The result is a portable folder and ZIP, not a signed installer.

The same procedure, with more detail and a command-line alternative for CI, is
in [docs/en/build-and-test.md](docs/en/build-and-test.md).

---

## Running the tests

```bash
ctest --test-dir build --output-on-failure
```

Eleven suites, 188 test functions, roughly four seconds. They need no network
and no Unreal Engine installation: the scheduler tests drive a fake runner that
completes on a timer instead of launching UAT, which is what makes concurrency
and cancellation verifiable at all.

| Suite | Covers |
|---|---|
| `tst_taskscheduler` | Parallelism limits, priority ordering, per-job cancellation |
| `tst_jobexecution` | Aggregating task outcomes into a job status |
| `tst_uatcommandbuilder` | The generated UAT command line, pinned by golden tests |
| `tst_outputparser` | Progress and severity parsed from UAT output |
| `tst_archiver` | Real compress-then-read-back round trip, on real files |
| `tst_unrealregistry` | Engine discovery, ordering and persistence |
| `tst_logmodel` | Log model contract, capping and filtering |
| `tst_joblogwriter` | Per-job log files, capping, path safety |
| `tst_diagnosticmodel` | Compiler diagnostics, per-job filtering |
| `tst_platformsupport` | Host platform rules and pre-flight rejection |
| `tst_updatechecker` | Version ordering |

---

## How a build works

```
Job  ──►  planTasks()  ──►  one BuildTask per engine version
                                    │
                            TaskScheduler (N at a time)
                                    │
                            ProcessTaskRunner
                                    ├── RunUAT.bat BuildPlugin …
                                    ├── output parsed → progress + log
                                    └── PostBuildPipeline
                                            ├── remove Intermediate/
                                            ├── remove Binaries/
                                            └── archive, then drop the folder
```

The package folder is only deleted once its archive exists, so a failed
compression can never cost you a successful build.

---

## Project layout

```
PluginBuilderNextGen/
├─ App/
│  ├─ core/                 PbCore — business logic, Qt Core only
│  │   ├─ model/            job and task types, status aggregation
│  │   ├─ exec/             scheduler, process runner, UAT command, output parsing
│  │   ├─ config/           Unreal Engine registry and detection
│  │   └─ post/             packaging pipeline and archiving
│  └─ *.cpp                 QML-facing adapters (models, controllers)
├─ PluginBuilderNextGenContent/   QML — user interface only
├─ tests/                   Qt Test suites
└─ i18n/                    translations
libs/QApi/                  HTTP library (submodule), used by the update check
```

`PbCore` deliberately depends on Qt Core alone — no Quick, no Widgets, no QML.
That is what lets the tests link it directly and exercise the scheduler without
ever starting a GUI.

---

## Translations

The interface is written in English; French is supplied as a translation.

To refresh the catalogue after changing UI strings:

```bash
cmake --build build --target update_translations
```

Then edit `i18n/PluginBuilderNextGen_fr_FR.ts` with Qt Linguist. Untranslated
entries fall back to English rather than showing a blank.

---

## Developer documentation

In-depth documentation is available in both languages:

- **English:** [docs/en/README.md](docs/en/README.md)
- **Français :** [docs/fr/README.md](docs/fr/README.md)

The pages cover the architecture, the PbCore library, the QML layer, the build
and test workflow, configuration, security and contribution guidelines.

---

## License

MIT — see [LICENSE](LICENSE).

---

## Contact

- FAB — [fab.com/sellers/Mecanes](https://www.fab.com/sellers/Mecanes)
- Discord — [join the server](https://discord.com/invite/xb78rVQ7F2)
