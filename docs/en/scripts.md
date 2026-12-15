# Release and installer scripts

The `scripts/` folder contains two helpers:

| Script | Purpose |
|---|---|
| `make-release.ps1` / `make-release.cmd` | Creates `dist/portable`, reserves `dist/installer` and optionally creates the release ZIP |
| `make-installer.ps1` / `make-installer.cmd` | Rebuilds `dist/portable` and compiles the Inno Setup installer into `dist/installer` |
| `bump-version.ps1` | Updates `PB_VERSION`, `MyAppVersion` and versioned documentation examples; used by the GitHub Actions release workflow |

The `.cmd` files are thin wrappers around the `.ps1` files. They call PowerShell
with the execution policy bypassed and pause at the end only when started
without arguments, which is convenient for a double-click. They never push,
upload or sign anything.

## Common prerequisites

1. Build a **Release** kit in Qt Creator.
2. Know the Qt kit directory, for example `C:\Qt\6.11.1\mingw_64`. It must
   contain `bin\windeployqt.exe`.
3. For the installer, install **Inno Setup 6 or 7**.
4. Run the commands from the repository root or through the `.cmd` wrappers.
   Paths may be relative to the repository root or absolute.

## `make-release`

### What it does

1. Validates the Qt kit and locates `bin\windeployqt.exe`.
2. Resolves the Release executable. If `-ExePath` is omitted, it searches the
   repository and its parent for Release build directories containing
   `PluginBuilderNextGenApp.exe`, then keeps the most recently modified one.
3. Removes any previous `dist/` and recreates both `dist/portable` and
   `dist/installer`.
4. Copies only the executable into `dist\portable\PluginBuilderNextGenApp.exe`.
5. Runs `winddeployqt` from inside `dist\portable` with:
   - `--release`
   - `--compiler-runtime`
   - `--qmldir <repository>\PluginBuilderNextGen\PluginBuilderNextGenContent`
6. Copies `LICENSE`, `README.md`, `README_FR.md` and `docs/images/` into
   `dist\portable`. The images keep the README screenshots working inside the
   package.
7. Writes `dist\README.md` pointing to the portable executable and the expected
   installer path.
8. With `-Zip`, reads `PB_VERSION` from `PluginBuilderNextGen\CMakeLists.txt`
   and creates `release\PluginBuilderNextGen-<version>-win64.zip` from the
   contents of `dist\portable`, so the executable stays at the ZIP root.

### Parameters

| Parameter | Default | Effect |
|---|---|---|
| `-ExePath` | auto-detect | Path to `PluginBuilderNextGenApp.exe` or its Release build directory |
| `-QtDir` | `C:\Qt\6.11.1\mingw_64` | Qt kit containing `bin\windeployqt.exe` |
| `-DistDir` | `dist` | Distribution folder name; creates `<name>\portable` and `<name>\installer` |
| `-Zip` | off | Also creates the versioned ZIP under `release/` |

### Examples

```powershell
# Explicitly point to the Release executable
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"

# Point to the build directory and also create the ZIP
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>" -Zip

# Let the script find a Release build under the repository or its parent
.\scripts\make-release.cmd

# Use another Qt kit and a custom distribution folder
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>" -QtDir "<Qt-kit-dir>" -DistDir "dist-test"

# PowerShell directly
.\scripts\make-release.ps1 -ExePath "<Qt-Creator-build-dir>" -Zip
```

### Output

```text
dist\
  README.md
  portable\
    PluginBuilderNextGenApp.exe
    Qt6*.dll
    platforms\
    qml\
    ...
    LICENSE
    README.md
    README_FR.md
    docs\images\
  installer\
    PluginBuilderNextGen-<version>-win64-setup.exe   (after make-installer)

release\PluginBuilderNextGen-<version>-win64.zip   (with -Zip)
```

## `make-installer`

### What it does

1. Locates `ISCC.exe` from Inno Setup 6 or 7. It checks `PATH`, the uninstall
   registry entries, standard `Program Files` locations and `LocalAppData`.
2. Unless `-UseExistingDist` is passed, runs `make-release.ps1` first so
   `dist/portable` and optionally the ZIP are fresh.
3. Checks that `PB_VERSION` in `PluginBuilderNextGen\CMakeLists.txt` matches
   `MyAppVersion` in `installer\PluginBuilderNextGen.iss`. A mismatch stops the
   build with a clear error.
4. Compiles `installer\PluginBuilderNextGen.iss` with Inno Setup. The installer
   reads its files from `dist\portable`.
5. Copies the setup from `release\` into `dist\installer\` and verifies it.

### Parameters

| Parameter | Default | Effect |
|---|---|---|
| `-ExePath` | auto-detect | Forwarded to `make-release.ps1` |
| `-QtDir` | `C:\Qt\6.11.1\mingw_64` | Forwarded to `make-release.ps1` |
| `-Iscc` | auto-detect | Explicit path to `ISCC.exe` |
| `-UseExistingDist` | off | Skip `make-release.ps1` and use the current `dist/portable` |
| `-Zip` | off | Also create the portable ZIP through `make-release.ps1` |

### Examples

```powershell
# Rebuild dist/portable, create the ZIP and compile the installer
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip

# Compile only the installer from an existing dist/portable
.\scripts\make-installer.cmd -UseExistingDist

# Use a non-standard Inno Setup installation
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Iscc "D:\Tools\Inno Setup 7\ISCC.exe"

# PowerShell directly
.\scripts\make-installer.ps1 -ExePath "<Qt-Creator-build-dir>" -Zip
```

### Output

```text
release\PluginBuilderNextGen-<version>-win64-setup.exe
dist\installer\PluginBuilderNextGen-<version>-win64-setup.exe
```

## `bump-version` and GitHub Actions

`bump-version.ps1` updates:

- `PB_VERSION` in `PluginBuilderNextGen\CMakeLists.txt`;
- `MyAppVersion` in `installer\PluginBuilderNextGen.iss`;
- versioned release file names in `README.md`, `README_FR.md`,
  `docs/en/build-and-test.md` and `docs/fr/build-and-test.md`.

It only edits files. It never commits, tags or pushes.

```powershell
.\scripts\bump-version.ps1 -Version 1.0.1
```

When a commit on `main` changes `PluginBuilderNextGen\CMakeLists.txt` or
`installer\PluginBuilderNextGen.iss`, `.github/workflows/release.yml` reads
`PB_VERSION`, verifies `MyAppVersion`, builds Release, runs the tests, creates
the tag `vX.Y.Z` and publishes the GitHub Release. If the release already
exists, it skips the build. Prepare a new version locally with
`bump-version.ps1`, commit and push `main`.

The workflow can also be started manually through **Actions → Release → Run
workflow**. Leave the version empty to use the current `PB_VERSION`, or enter a
new version to let the workflow update and commit the version files first.
Pushing a tag `vX.Y.Z` runs the same build and release steps.

Each release requires two release note files:

```text
.github\release-notes\<version>.en.md
.github\release-notes\<version>.fr.md
```

The English file contains the version sections such as `### News`,
`### Changes and improvements` and `### Fixes and reliability`; the French file
is its translation. `.github/release-notes-template.md` wraps them in the
download, requirements and notes sections. The workflow fails before building
if either file is missing or empty.

The numbered workflow and the exact commands to publish a new version are in
[Build & test §7.5](build-and-test.md#75-github-actions-release).

## Installer script

`installer\PluginBuilderNextGen.iss` configures:

- per-user installation without UAC (`PrivilegesRequired=lowest`);
- installation under `%LOCALAPPDATA%\Programs\Plugin Builder Next Gen`;
- English and French languages, including localized shortcut and launch text;
- publisher `Mecanes`, site `https://mecanes.fr`, GitHub releases link;
- application icon and license page;
- Start Menu shortcut and optional desktop shortcut;
- stable `AppId`, uninstaller and optional post-install launch.

Its source files come from `dist\portable`. To install for all users in
`Program Files`, change:

```ini
PrivilegesRequired=admin
DefaultDirName={autopf}\{#MyAppName}
```

Then rebuild the installer.

## Signing

The scripts produce an unsigned executable and installer by default. For a free
option on an eligible OSI open-source project, apply to
[SignPath Foundation](https://signpath.org/apply). The certificate is issued to
the foundation and signing runs in CI with an HSM. Certum Open Source is a paid
individual certificate (from about EUR 49 per year); Azure Trusted Signing is a
paid subscription; a self-signed certificate is only for local tests.

## Common errors

| Message | Fix |
|---|---|
| `windeployqt.exe not found under ...` | Pass `-QtDir "<Qt-kit-dir>"` or correct the default |
| `No Release build found` | Pass `-ExePath "<Qt-Creator-build-dir>"` |
| `Expected PluginBuilderNextGenApp.exe` | Point `-ExePath` at `PluginBuilderNextGenApp.exe` or its directory |
| `ISCC.exe not found` | Install Inno Setup 6/7 or pass `-Iscc "<path-to-ISCC.exe>"` |
| `Version mismatch` | Update `MyAppVersion` in `installer\PluginBuilderNextGen.iss` to match `PB_VERSION` |
| `dist\portable\PluginBuilderNextGenApp.exe is missing` | Run `make-release.cmd` first or omit `-UseExistingDist` |
