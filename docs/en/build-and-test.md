# Build and test

## 1. Reference toolchain

| Tool | Reference value |
|---|---|
| Qt | 6.11.1 MinGW 64-bit |
| Minimum Qt | 6.8 |
| CMake | 3.30.5 (minimum 3.21.1) |
| Compiler | MinGW GCC 13.1.0 |
| Generator | `MinGW Makefiles` (Qt Creator kit) |
| C++ standard | C++17 |

Other Qt 6.8+ kits should work. The QML uses `FileDialog`, `FolderDialog`,
`BusyIndicator`, `reuseItems`, `required` delegate properties and
`Overlay.modal`, which are available in supported Qt 6 versions.

## 2. Get the sources

`libs/QApi` is a Git submodule used by the update check. A plain clone leaves it
empty and CMake stops with an explicit message:

```powershell
git clone --recurse-submodules https://github.com/mecanes-software/pluginbuilder-nextgen.git
# or, in an existing clone:
git submodule update --init --recursive
```

## 3. Configure

```powershell
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;$env:PATH"

cmake -S .\PluginBuilderNextGen `
      -B .\PluginBuilderNextGenApp-Debug `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64 `
      -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
      -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
```

The MinGW `bin` directory must be in `PATH` during configure and build:
`cc1plus.exe` loads DLLs from that directory. Without it, GCC exits with code 1
and no useful message.

### CMake options

| Option | Default | Meaning |
|---|---|---|
| `BUILD_PB_TESTS` | `ON` | Build the 11 Qt Test suites and register them with CTest |
| `BUILD_QDS_COMPONENTS` | `OFF` | Build the generated Qt Quick Studio components |
| `LINK_INSIGHT` | `ON` | Link the optional Qt Insight tracker |

Turn tests off for a pure application build:

```powershell
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ... -DBUILD_PB_TESTS=OFF
```

## 4. Build

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
```

Targets:

| Target | Purpose |
|---|---|
| `PluginBuilderNextGenApp` | the application |
| `PbCore` | static business-logic library (Qt Core only) |
| `PluginBuilderNextGen` | QML singleton module |
| `PluginBuilderNextGenContent` | QML screens/components module |
| `QApi` | HTTP library compiled from the submodule |
| `Dependencies` / generated plugins | Qt Quick Studio components, when enabled |
| `tst_*` | one executable per test suite |

### Clean build from scratch

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ...
cmake --build .\PluginBuilderNextGenApp-Debug --parallel
```

A clean build is the expected way to validate that no generated source artefact
is missing from the repository.

## 5. Run

```powershell
.\PluginBuilderNextGenApp-Debug\PluginBuilderNextGenApp.exe
```

Debug builds keep the console subsystem so `qWarning`/Qt messages are visible.
Release builds use `WIN32_EXECUTABLE`.

## 6. Tests

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

Every suite uses `QTEST_GUILESS_MAIN` where possible and a test-specific
`QStandardPaths` mode, so the real user data is never touched.

| Suite | What it verifies |
|---|---|
| `tst_taskscheduler` | Slot accounting, priority ordering, pause, cancellation, retries, one-version-at-a-time per plugin, idle emission |
| `tst_uatcommandbuilder` | RunUAT (not RunUBT), quoting, platform joining, profiles, staging uniqueness, `-WaitForUATMutex`, resource keys |
| `tst_outputparser` | Progress extraction, severity classification, MSVC/Clang diagnostics, BuildRules contention detection |
| `tst_jobexecution` | Multi-task aggregation, partial/cancelled outcomes, averaged progress that never regresses |
| `tst_archiver` | Real compress/read-back, entry layout, pipeline cleaning, failed ZIP never deletes the package, empty package refusal |
| `tst_joblogwriter` | One file per job, full history, concurrent jobs, re-run files, safe names, pruning, clear-logs safety |
| `tst_logmodel` | FIFO cap, filtering, copying, clear per job, role exposure |
| `tst_diagnosticmodel` | Only real diagnostics kept, file/line display, job filtering, cap |
| `tst_unrealregistry` | Version identity, add/update/remove, natural ordering, obsolete/usable rules, JSON round-trip, detected-vs-manual merge |
| `tst_platformsupport` | Host platform always allowed, Apple rejected away from macOS, NDK checks, unknown platforms left to UAT |
| `tst_updatechecker` | Numeric version ordering, `v` prefix, pre-release suffixes, no update on a fresh checker |

The suites currently contain 188 test functions (187 cases plus
`initTestCase`) across 11 CTest entries. Running a single suite is also possible:

```powershell
ctest --test-dir .\PluginBuilderNextGenApp-Debug -R tst_taskscheduler --output-on-failure
```

### Adding a test

1. Create `tests/tst_<area>.cpp` with `QTEST_GUILESS_MAIN` (add `QTEST_MAIN` only
   when GUI types are genuinely required).
2. Add the name to `PB_TESTS` in `tests/CMakeLists.txt`.
3. Link `PbCore` plus only the Qt modules the test needs. For adapter models,
   see the `EXTRA_SOURCES`/`EXTRA_LIBS` pattern already used by `tst_logmodel`
   and `tst_updatechecker`.
4. Use `QTemporaryDir` for files and `QSignalSpy::wait()` for asynchronous
   paths.
5. Cover the failure and cancellation paths, not only the happy path.

## 7. Installation, deployment and release package

A portable Windows release is a **Release** build plus the Qt runtime, QML
modules and MinGW DLLs, all placed next to the executable.

### 7.1 From Qt Creator (recommended)

This assumes Qt Creator already compiles the project.

#### Step 1 — Build in Release

1. Open `PluginBuilderNextGen/CMakeLists.txt` in Qt Creator.
2. At the bottom left, click the selected kit and choose a **Release** kit
   (for example `Desktop Qt 6.11.1 MinGW 64-bit`). Do not stay in Debug.
3. Click the **Build** hammer and wait for compilation to finish.

#### Step 2 — Find the executable

1. In Qt Creator, open the **Compile Output** pane.
2. Note the build directory printed at the start of the build. It looks like
   `build-PluginBuilderNextGenApp-Desktop_Qt_6_11_1_MinGW_64_bit-Release`.
3. Open that directory in Windows Explorer.
4. Find `PluginBuilderNextGenApp.exe`:
   - with MinGW or Ninja it is usually at the root of the build directory;
   - with MSVC it may be in a `Release\` subdirectory.
5. Copy **only the executable**, not the whole build directory.

#### Step 3 — Create `dist\portable` and copy the executable

1. At the repository root (the folder containing `README.md`), create a folder
   named `dist`, and inside it a folder named `portable`.
2. Copy `PluginBuilderNextGenApp.exe` into `dist\portable`.
3. Check that the path is `dist\portable\PluginBuilderNextGenApp.exe`.

#### Step 4 — Open PowerShell inside `dist\portable`

1. Open the `dist\portable` folder in Windows Explorer.
2. Click the **address bar** (the one showing the path, not the search box).
3. Clear the path, type `powershell`, and press **Enter**.
4. A PowerShell window opens, already positioned in `dist\portable`.
5. Check:

   ```powershell
   Get-Location
   Get-ChildItem
   ```

   `Get-Location` must show the `dist\portable` folder, and `Get-ChildItem` must
   list `PluginBuilderNextGenApp.exe`.

#### Step 5 — Deploy Qt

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
     --qmldir "..\..\PluginBuilderNextGen\PluginBuilderNextGenContent" `
     ".\PluginBuilderNextGenApp.exe"
   ```

   - `&` runs a program whose path is quoted;
   - `--release` deploys the Release Qt DLLs;
   - `--compiler-runtime` adds the MinGW DLLs;
   - `--qmldir` points at the source QML folder. This assumes `dist\portable` is
     two levels below the repository root, so `..\..\PluginBuilderNextGen\...`
     is correct;
   - the last argument is the executable to deploy.

4. Wait for completion. `dist\portable` must now contain `Qt6Core.dll`,
   `Qt6Gui.dll`, `Qt6Qml.dll`, a `platforms` folder, a `qml` folder, and so on.

#### Step 6 — Copy the licence and README files

Still in PowerShell, from `dist\portable`:

```powershell
Copy-Item ..\..\LICENSE, ..\..\README.md, ..\..\README_FR.md .
```

To keep the README screenshots working in the package:

```powershell
New-Item -ItemType Directory -Force .\docs | Out-Null
Copy-Item ..\..\docs\images .\docs -Recurse -Force
```

#### Step 7 — Test the package

Still in `dist\portable`:

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\PluginBuilderNextGenApp.exe
```

The application must open. If it starts while Qt is not on `PATH`, the package
is self-contained. Close the application.

#### Step 8 — Create the ZIP

Still in `dist\portable`:

```powershell
Compress-Archive -Path * `
  -DestinationPath ..\..\PluginBuilderNextGen-1.0.0-win64.zip
```

Or select everything inside `dist\portable`, right-click → **Send to** →
**Compressed (zipped) folder**.

#### Step 9 — Test on another machine

Copy the ZIP to a machine without Qt, extract it, and run
`PluginBuilderNextGenApp.exe`. If it starts, the distribution is ready.

The result is a portable folder and ZIP, not a signed installer. Code signing
and installer creation are separate steps.

### 7.2 Automated packaging helper

After the Release build, the helper performs steps 3 to 6 in one command:

```powershell
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"
```

It recreates `dist/portable/` and an empty `dist/installer/`, copies
`PluginBuilderNextGenApp.exe`, runs `windeployqt` with
`--release --compiler-runtime --qmldir`, copies `LICENSE`, `README.md`,
`README_FR.md` and `docs/images/` into `dist/portable`, and writes a
`dist/README.md` summary.

Arguments:

- `-ExePath` accepts the executable or its build directory. If omitted, the
  script looks for a Release build directory under the repository or its parent.
- `-QtDir` overrides the default `C:\Qt\6.11.1\mingw_64`.
- `-Zip` also creates `release\PluginBuilderNextGen-<version>-win64.zip` from the
  contents of `dist\portable`.
- `-DistDir` changes the distribution folder name. Default: `dist`. The layout
  becomes `<name>\portable` and `<name>\installer`.

The PowerShell script is `scripts\make-release.ps1`; the `.cmd` wrapper only
calls it with execution policy bypassed. If you run the `.ps1` directly, use:

```powershell
.\scripts\make-release.ps1 -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe" -Zip
```

The [Scripts](scripts.md) page lists every option and the common errors for both
release helpers.

### 7.3 Inno Setup installer and signing

The repository includes `installer\PluginBuilderNextGen.iss`: per-user install,
English and French, publisher Mecanes, site `mecanes.fr`, application icon and
license page. With Inno Setup 6 or 7 installed, build the installer with:

```powershell
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip
```

The helper rebuilds `dist/portable` and the ZIP through `make-release.ps1`,
verifies that `MyAppVersion` in the `.iss` matches `PB_VERSION`, compiles the
installer, and copies the setup into `dist/installer`:

```text
release\PluginBuilderNextGen-<version>-win64-setup.exe
dist\installer\PluginBuilderNextGen-<version>-win64-setup.exe
```

Options:

- `-UseExistingDist` compiles from the current `dist/portable` without running
  `windeployqt` again.
- `-Iscc "<path-to-ISCC.exe>"` overrides automatic detection of Inno Setup.
- `-Zip` also rebuilds the portable ZIP.

The installer is unsigned until a certificate is configured. For a
zero-cost option on an eligible OSI open-source project, apply to
[SignPath Foundation](https://signpath.org/apply): the certificate is issued to
the foundation and signing runs in CI (GitHub Actions) with an HSM. Certum Open
Source is a cheaper individual certificate but not free (from about EUR 49 per
year); Azure Trusted Signing is a paid subscription. A self-signed certificate
is only for local tests and does not remove the Windows unknown-publisher
warning.

### 7.4 Command-line equivalent (CI)

For a reproducible build without Qt Creator:

```powershell
$QtDir    = "<Qt-kit-dir>"        # e.g. C:\Qt\6.11.1\mingw_64
$MinGwDir = "<MinGW-toolchain>"   # e.g. C:\Qt\Tools\mingw1310_64
$env:PATH = "$MinGwDir\bin;$env:PATH"

cmake -S .\PluginBuilderNextGen -B .\build-release `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH="$QtDir" `
      -DCMAKE_C_COMPILER="$MinGwDir/bin/gcc.exe" `
      -DCMAKE_CXX_COMPILER="$MinGwDir/bin/g++.exe" `
      -DBUILD_PB_TESTS=OFF

cmake --build .\build-release --target PluginBuilderNextGenApp --parallel
New-Item -ItemType Directory -Force .\dist\portable | Out-Null
Copy-Item .\build-release\PluginBuilderNextGenApp.exe .\dist\portable

& "$QtDir\bin\windeployqt.exe" `
  --release --compiler-runtime `
  --qmldir .\PluginBuilderNextGen\PluginBuilderNextGenContent `
  .\dist\portable\PluginBuilderNextGenApp.exe
```

This produces `dist\portable` like the Qt Creator flow.

### 7.5 GitHub Actions release

`.github/workflows/release.yml` automates the version, tag, build, tests, ZIP,
installer and GitHub Release publication.

When a push to `main` changes `PluginBuilderNextGen/CMakeLists.txt` or
`installer/PluginBuilderNextGen.iss`, the workflow runs:

1. Read `PB_VERSION`.
2. Check that `MyAppVersion` matches.
3. If release `v<version>` already exists, stop without rebuilding.
4. Otherwise install Qt 6.8.3 MinGW (the minimum supported version) and Inno
   Setup.
5. Build Release and run the CTest suites.
6. Create the portable ZIP and the installer.
7. Create and push the tag `v<version>` only if the build and tests succeeded.
8. Publish the GitHub Release with the ZIP, the installer, the required note
   files for that version and the English and French notes.

Each release must have two release note files:

```text
.github\release-notes\<version>.en.md
.github\release-notes\<version>.fr.md
```

The French file is the translation of the English file. Each file can contain
several sections, for example `### News`, `### Changes and improvements` and
`### Fixes and reliability`. The workflow fails before building if either file
is missing or empty.

To publish a new version, first create both release note files for the version,
then:

```powershell
.\scripts\bump-version.ps1 -Version 1.0.1

git add PluginBuilderNextGen/CMakeLists.txt installer/PluginBuilderNextGen.iss README.md README_FR.md docs/en/build-and-test.md docs/fr/build-and-test.md .github/release-notes/1.0.1.en.md .github/release-notes/1.0.1.fr.md
git commit -m "chore(release): prepare version 1.0.1"
git push origin main
```

The workflow does the rest without any click in GitHub. Replace `1.0.1` with
the version you want to publish.

For the current `1.0.0` version, push the tag `v1.0.0` or run the workflow
manually with an empty version input, since the version files already contain
`1.0.0`.

Other triggers:

- **Push to `main` changing the version files:** automatic flow described above.
- **Tag push:** pushing a tag `vX.Y.Z` whose commit already has the matching
  `PB_VERSION` and `MyAppVersion` rebuilds and publishes or updates the release.
- **Manual:** open **Actions → Release → Run workflow**. Leave the version empty
  to use the current `PB_VERSION`, or enter `X.Y.Z` to update and commit the
  version files to `main` first. The pre-release checkbox is optional.

The job runs on `windows-latest`, installs Qt 6.8.3 MinGW and Inno Setup,
builds Release, runs the CTest suites, calls
`scripts/make-installer.ps1 -Zip`, then publishes a GitHub Release with:

```text
PluginBuilderNextGen-<version>-win64.zip
PluginBuilderNextGen-<version>-win64-setup.exe
```

The release description comes from `.github/release-notes-template.md` plus
the required version note files `.github/release-notes/<version>.en.md` and
`.github/release-notes/<version>.fr.md`: a short English section followed by
its French translation. The workflow needs
`contents: write` permission; the manual trigger pushes the version commit and
tag to `main`. Binaries remain unsigned until a signing provider such as
SignPath Foundation is configured separately.

## 8. Troubleshooting

### `CMakeCache.txt directory ... is different`

The build tree was moved with the repository. CMake build trees are not
relocatable. Delete the build directory and configure again.

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
```

### `The CXX compiler identification is unknown` / compiler test fails

`C:\Qt\Tools\mingw1310_64\bin` is not in `PATH`. `cc1plus.exe` cannot find its
DLLs. Add the MinGW `bin` directory to `PATH` and delete the partial build.

### `The QApi submodule is missing`

Run `git submodule update --init --recursive`, then configure again.

### Qt shader warnings during a clean build

Qt tries to cross-compile QDS shaders to SPIR-V/HLSL and reports missing
`spirv-opt`/`fxc`. These warnings are non-fatal; the build still succeeds.

### `qds.cmake` is missing

It is intentionally not tracked or included. The root `CMakeLists.txt` declares
the QML subdirectories explicitly. Qt Design Studio may regenerate `qds.cmake`;
it is ignored by Git and not used by the build.

### QML module not found at runtime

Run the application from the build tree or deploy the QML modules next to it.
The application adds `applicationDirPath()/qml` and `:/` as import paths.

### Qt Creator uses another build directory

Check the project's build configuration: the expected directory is
`../PluginBuilderNextGenApp-Debug` relative to the project. Remove any old
configuration pointing to a moved drive.

## 9. Continuous integration ideas

A minimal CI job would:

1. install Qt 6.8+ with MinGW and initialise the submodule;
2. configure with `-DBUILD_PB_TESTS=ON`;
3. build `all`;
4. run `ctest --output-on-failure`;
5. optionally run `qmllint` on first-party QML (excluding `Dependencies`).

## 10. Repository hygiene

Do not commit:

- `PluginBuilderNextGenApp-Debug/`, `build/`, `*-Release/`;
- `CMakeFiles/`, `CMakeCache.txt`, `Makefile`, `build.ninja`, `.ninja_*`;
- `.qt/`, `.rcc/`, `meta_types/`, `qmltypes/`;
- `qds.cmake`, generated `.qrc`, generated plugin `.cpp`;
- `.qtds` Qt Design Studio session files.

These patterns are enforced by `.gitignore`.
