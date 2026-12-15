# Plugin Builder Next Gen

![Qt](https://img.shields.io/badge/Qt-6.8%2B-green.svg) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg) ![License](https://img.shields.io/badge/License-MIT-yellow.svg)

> Build, package and export Unreal Engine plugins for [FAB](https://www.fab.com/sellers/Mecanes). Several at a time, from one screen.

🇫🇷 [Version française](README_FR.md)

---

## What it does

Point it at a `.uplugin` file, choose the Unreal Engine versions and platforms,
and get one clean, named package per Engine version, ready for FAB.

- **Queue**: multiple plugin jobs, priority ordering, build all or one at a time.
- **One task per Engine version**: all selected platforms go into a single UAT call.
- **Engine registry**: installed engines are detected automatically (validated
  through UE 5.8); any version can be added manually.
- **Logs and diagnostics**: one log file per job, plus a filtered view of
  compiler errors.
- **Validation before build**: the `.uplugin` descriptor is checked before UAT starts.
- **FAB packaging**: removes `Intermediate/` and `Binaries/`, writes the ZIP, and
  deletes the staging folder only after archiving succeeded.
- **Crash recovery**: a job left in `building` returns to `queued` on the next start.
- **Parallel builds**: the scheduler supports several plugins at once. The UI
  currently keeps one plugin at a time; see the architecture docs.

## Screenshots

![Main screen with a queued job selected](docs/images/main-screen.png)

| Settings / Unreal Engine | Settings / Build |
|---|---|
| ![Unreal Engine settings](docs/images/settings-unreal-engine.png) | ![Build settings](docs/images/settings-build.png) |

## Requirements

| Tool | Version |
|---|---|
| Qt | 6.8 or newer (reference: 6.11.1 MinGW 64-bit) |
| CMake | 3.21.1+ |
| Compiler | C++17 (reference kit: MinGW GCC 13.1) |
| Unreal Engine | Any version with `Engine/Build/BatchFiles/RunUAT.bat` |
| OS | Windows 10 1803+ / Windows 11 x64 |

No Python and no external archiver: ZIP support comes from the operating
system. Linux and macOS are not validated for binary distribution.

## Build

```bash
git clone --recurse-submodules https://github.com/Mecanes-Org/pluginBuilder-nextgen.git
cd pluginBuilder-nextgen

# only if you cloned without --recurse-submodules
git submodule update --init

cmake -S PluginBuilderNextGen -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.11.1/mingw_64
cmake --build build
```

On Windows, use a short build path: deep paths can exceed the 260-character
limit and break generated files.

### Portable Windows release

Build a **Release** kit in Qt Creator, then run the helper from the repository
root:

```powershell
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"
```

It recreates `dist/portable/` and `dist/installer/`, copies the executable into
`dist/portable/`, runs `windeployqt`, and copies the licence, README files and
`docs/images`. Add `-Zip` to also create
`release\PluginBuilderNextGen-1.0.0-win64.zip` from `dist/portable/`. Pass
`-QtDir "<Qt-kit-dir>"` if Qt is not in the default location.

To also compile the Inno Setup installer, with Inno Setup 6 or 7 installed:

```powershell
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip
```

This produces `release\PluginBuilderNextGen-1.0.0-win64-setup.exe` and copies it
to `dist\installer\PluginBuilderNextGen-1.0.0-win64-setup.exe` alongside the
ZIP. The installer is unsigned until code signing is configured; free signing
for eligible open-source projects is available through SignPath Foundation (see
[docs/en/build-and-test.md](docs/en/build-and-test.md)).

The equivalent manual steps are documented in
[docs/en/build-and-test.md](docs/en/build-and-test.md). The full script
reference, with every parameter and common error, is in
[docs/en/scripts.md](docs/en/scripts.md).

GitHub Actions handles the full release. Push a commit to `main` that changes
`PB_VERSION` and `MyAppVersion` (for example with
`scripts/bump-version.ps1 -Version X.Y.Z`) and the workflow runs the tests,
builds the ZIP and installer, creates the tag `vX.Y.Z` and publishes the release
with bilingual notes. Pushing a `vX.Y.Z` tag or running **Actions → Release →
Run workflow** is also supported.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

11 suites, 188 test functions, no network and no Unreal Engine installation
required. Suite details are in
[docs/en/build-and-test.md](docs/en/build-and-test.md).

## Architecture

```text
Job (plugin)
 └─ one BuildTask per Engine version
      └─ TaskScheduler → ProcessTaskRunner → RunUAT.bat BuildPlugin
                             └─ PostBuildPipeline (clean, archive, verify)
```

`PbCore` (`App/core/`) depends on Qt Core only. QML and adapters live outside it.
See [docs/en/architecture.md](docs/en/architecture.md) for the full model.

## Project layout

```text
PluginBuilderNextGen/
├─ App/
│  ├─ core/                 PbCore: model, exec, config, io, post (Qt Core only)
│  └─ *.cpp                 adapters for QML
├─ PluginBuilderNextGen/    QML singleton module
├─ PluginBuilderNextGenContent/  QML screens and components
├─ tests/                   Qt Test suites
└─ i18n/                    translations
libs/QApi/                  HTTP submodule used by the update check
```

## Documentation

- **English:** [docs/en/README.md](docs/en/README.md)
- **Français :** [docs/fr/README.md](docs/fr/README.md)

## Translations

The interface is written in English; French is supplied as a translation. To
refresh the catalogue after changing UI strings:

```bash
cmake --build build --target update_translations
```

Then edit `i18n/PluginBuilderNextGen_fr_FR.ts` with Qt Linguist.

## License

MIT. See [LICENSE](LICENSE).

## Contact

- FAB: [fab.com/sellers/Mecanes](https://www.fab.com/sellers/Mecanes)
- Discord: [join the server](https://discord.com/invite/xb78rVQ7F2)
