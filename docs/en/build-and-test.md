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

Other Qt 6.8+ kits should work. The QML uses `ThemedComboBox`, `Overlay.modal`,
`FileDialog`, `FolderDialog`, `BusyIndicator`, `reuseItems` and `required`
delegate properties, which are available in supported Qt 6 versions.

## 2. Configure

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

## 3. Build

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
```

Targets:

| Target | Purpose |
|---|---|
| `PluginBuilderNextGenApp` | the application |
| `PluginBuilderNextGen` | QML singleton module |
| `PluginBuilderNextGenContent` | QML screens/components module |
| `Dependencies` / generated plugins | Qt Quick Studio components |
| `pbng_tests` | Qt Test executable |

### Clean build from scratch

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ...
cmake --build .\PluginBuilderNextGenApp-Debug --parallel
```

A clean build is the expected way to validate that no generated source artefact
is missing from the repository.

## 4. Run

```powershell
.\PluginBuilderNextGenApp-Debug\PluginBuilderNextGenApp.exe
```

The Debug build uses the console subsystem so `qWarning`/Qt messages are
visible. Release builds use `WIN32_EXECUTABLE`.

## 5. Tests

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target pbng_tests
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

The suite uses `QTEST_GUILESS_MAIN` and a test-specific `QStandardPaths` mode.

| Test | What it verifies |
|---|---|
| `buildJobRoundTrip` | JSON round-trip, list sanitising, progress clamp, status normalising |
| `fabPresetEnablesPackagingOptions` | FAB forces ZIP + clean Intermediate/Binaries |
| `buildRunnerValidation` | platform/version validation, argument construction, path checks |
| `jobStorageRoundTrip` | atomic save + `.bak` |
| `jobStorageKeepsQueueOnCorruptFile` | corrupt file quarantine, model preserved |
| `jobStorageRejectsInvalidImport` | import error does not replace the model |
| `logModelFilteringAndTrimming` | filtered insert/remove invariants + clamping |
| `buildJobModelClampsProgress` | model roles and 0–100 clamp |
| `settingsExposeSupportedVersions` | supported versions list |
| `buildRunnerRunsFakeUbt` | real QProcess + `.bat` execution + single terminal signal |
| `buildRunnerCapturesStderr` | merged channels + error detection |
| `buildQueueCompletesAllTasks` | multi-target job not marked done after the first task; ZIP per target |
| `zipHelperCreatesArchive` | ZIP creation and `PK` signature |

### Adding a test

1. Add a private slot to `CoreTests` in `tests/tst_core.cpp`.
2. Use `QTemporaryDir` for files and `QSignalSpy::wait()` for async paths.
3. Avoid touching the real user data; the test mode redirects
   `QStandardPaths`.
4. Add the test source to `tests/CMakeLists.txt` if it is a new `.cpp`.

## 6. Installation and deployment

```powershell
cmake --install .\PluginBuilderNextGenApp-Debug --prefix .\dist
```

`qt_generate_deploy_qml_app_script()` deploys Qt libraries, QML plugins and the
MinGW runtime. Verify the installed application without Qt in `PATH`:

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\dist\bin\PluginBuilderNextGenApp.exe
```

## 7. Troubleshooting

### `CMakeCache.txt directory ... is different`

The build tree was moved with the repository. CMake build trees are not
relocatable. Delete the build directory and configure again.

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
```

### `The CXX compiler identification is unknown` / compiler test fails

`C:\Qt\Tools\mingw1310_64\bin` is not in `PATH`. `cc1plus.exe` cannot find its
DLLs. Add the MinGW `bin` directory to `PATH` and delete the partial build.

### Qt shader warnings during a clean build

Qt tries to cross-compile QDS shaders to SPIR-V/HLSL and reports missing
`spirv-opt`/`fxc`. These warnings are non-fatal; the build still succeeds. They
come from the generated Qt Quick Studio components.

### `qds.cmake` is missing

It is intentionally not tracked or included anymore. The root `CMakeLists.txt`
declares the QML subdirectories explicitly. Qt Design Studio may regenerate
`qds.cmake`; it is ignored by Git and not used by the build.

### QML module not found at runtime

Make sure the build is run from the build directory tree or use the installed
`dist/` folder. The application adds `applicationDirPath()/qml` and `:/` as
import paths.

### Qt Creator uses another build directory

Check the project's build configuration: the expected directory is
`../PluginBuilderNextGenApp-Debug` relative to the project. Remove any old
configuration pointing to a moved drive.

## 8. Continuous integration ideas

A minimal CI job would:

1. install Qt 6.8+ with MinGW;
2. configure with `-DBUILD_TESTING=ON`;
3. build `all`;
4. run `ctest --output-on-failure`;
5. optionally run `qmllint` on first-party QML (excluding `Dependencies`).

## 9. Repository hygiene

Do not commit:

- `PluginBuilderNextGenApp-Debug/`, `build/`, `*-Release/`;
- `CMakeFiles/`, `CMakeCache.txt`, `Makefile`, `build.ninja`, `.ninja_*`;
- `.qt/`, `.rcc/`, `meta_types/`, `qmltypes/`;
- `qds.cmake`, generated `.qrc`, generated plugin `.cpp`;
- `.qtds` Qt Design Studio session files.

These patterns are enforced by `.gitignore`.
