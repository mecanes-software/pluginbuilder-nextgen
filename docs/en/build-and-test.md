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

### 7.1 Portable Windows release (recommended)

The repository ships a script that performs the whole release build:

```powershell
.\scripts\build-release.ps1
```

It configures a Release build in `build-release/`, compiles
`PluginBuilderNextGenApp`, installs it into `dist/`, deploys the Qt runtime and
QML modules with `windeployqt`, copies the licence and README files, verifies
that the deployed executable starts, and creates:

```text
dist\bin\PluginBuilderNextGenApp.exe   portable application and its DLLs
release\PluginBuilderNextGen-<version>-win64.zip
```

Override the kit paths when they differ:

```powershell
.\scripts\build-release.ps1 `
  -QtDir C:\Qt\6.9.3\mingw_64 `
  -MinGwDir C:\Qt\Tools\mingw1310_64
```

Use `-SkipZip` to keep the deployed folder without creating the archive. The
result is a portable folder and ZIP, not a signed installer; code signing and
installer creation are not part of the script.

### 7.2 Manual deployment

If you prefer to run the steps yourself:

```powershell
cmake -S .\PluginBuilderNextGen -B .\build-release `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64 `
      -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
      -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe `
      -DBUILD_PB_TESTS=OFF

cmake --build .\build-release --target PluginBuilderNextGenApp --parallel
cmake --install .\build-release --prefix .\dist

C:\Qt\6.11.1\mingw_64\bin\windeployqt.exe `
  --release --compiler-runtime `
  --qmldir .\PluginBuilderNextGen\PluginBuilderNextGenContent `
  .\dist\bin\PluginBuilderNextGenApp.exe
```

`--qmldir` is required: without it, `windeployqt` does not know which Qt Quick
modules the application imports and the deployed build fails at startup.
`--compiler-runtime` adds the MinGW DLLs.

Verify the result without Qt in `PATH`:

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\dist\bin\PluginBuilderNextGenApp.exe
```

A complete portable package also contains `LICENSE`, `README.md` and
`README_FR.md`; the release script copies them for you.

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
