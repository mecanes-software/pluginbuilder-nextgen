# Configuration

## 1. Where settings are stored

The application uses `QSettings` with organisation `Mecanes` and application
`PluginBuilderNextGen`.

| Platform | Location |
|---|---|
| Windows | `HKEY_CURRENT_USER\Software\Mecanes\PluginBuilderNextGen` |
| Linux | `~/.config/Mecanes/PluginBuilderNextGen.conf` |
| macOS | `~/Library/Preferences/com.Mecanes.PluginBuilderNextGen.plist` |

The queue is stored separately:

| Platform | File |
|---|---|
| Windows | `%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` |
| Linux | `~/.local/share/Mecanes/PluginBuilderNextGen/jobs.json` |
| macOS | `~/Library/Application Support/Mecanes/PluginBuilderNextGen/jobs.json` |

## 2. Keys

| Key | Type | Default | Meaning |
|---|---|---|---|
| `general/defaultDistPath` | string | empty | pre-filled output folder for new jobs |
| `general/logsPath` | string | empty | custom log folder; empty means the default |
| `general/maxParallelJobs` | int | 1 | how many plugins may build at once (clamped 1–8) |
| `general/parallelIsPerPlugin` | bool | — | one-time migration marker for the meaning of `maxParallelJobs` |
| `general/checkUpdatesOnStartup` | bool | true | check GitHub releases at startup |
| `unreal/installs` | string (JSON) | empty | the Engine registry |

### Engine registry

`unreal/installs` is a compact JSON document:

```json
{
  "installs": [
    {
      "version": "5.4",
      "displayName": "UE 5.4",
      "enginePath": "C:/Program Files/Epic Games/UE_5.4",
      "obsolete": false,
      "autoDetected": true
    }
  ]
}
```

- `version` is the identity: adding the same version twice updates the entry.
- `enginePath` is the Engine root — the directory containing `Engine/`.
- `obsolete` keeps old installations available for old jobs but hides them from
  new builds.
- `autoDetected` records whether the entry came from discovery or was typed in.

Paths may also point directly at `RunUAT.bat` or at the `BatchFiles` directory;
`UatCommandBuilder::runUatPath()` normalises all three forms.

### Migration from the old layout

Older builds stored one setting per hard-coded version:

```text
ubt/path51 = C:/.../Engine/Build/BatchFiles/RunUAT.bat
ubt/path53 = ...
```

When `unreal/installs` is absent, `SettingsManager::load()` reads these keys,
derives the Engine root from the stored path, and populates the registry. Users
do not have to re-enter their engines. The `ubtPath51`…`ubtPath55` properties
still exist as deprecated shims for older QML.

### Parallelism migration

`general/parallelIsPerPlugin` exists because `maxParallelJobs` used to count
concurrent *tasks* (plugin × Engine version) and now counts concurrent
*plugins*. A stored value was chosen against a different meaning, so it is
lowered to 1 once, on the first load of the new version. Raising it afterwards
is respected.

## 3. Engine detection

`UnrealDetector::detectAll()` consults three sources on Windows:

1. **Epic Launcher manifest**
   `%ProgramData%/Epic/UnrealEngineLauncher/LauncherInstalled.dat` — entries of
   `InstallationList` whose `AppName` or `InstallLocation` carries a version.
2. **Epic registry**
   `HKLM\SOFTWARE\EpicGames\Unreal Engine\<version>\InstalledDirectory` — where
   source builds and non-Launcher installs register themselves.
3. **Conventional install folders**
   `%ProgramFiles%/Epic Games`, `%ProgramFiles(x86)%/Epic Games`, and
   `<drive>/Epic Games` / `<drive>/Program Files/Epic Games` on every ready,
   writable local volume. This is the fallback that finds an engine Epic's
   metadata no longer lists — for example UE 5.8 when the registry stops at 5.7
   and `LauncherInstalled.dat` is absent.

A candidate is accepted only when `RunUAT.bat` actually exists under its
`enginePath`. Duplicate versions keep the first valid candidate.

`SettingsManager::mergeDetected()` never overwrites a hand-set path: detection
only fills versions that are missing.

### Async detection

`detectUnrealInstallsAsync()` sets `detecting`, lets the interface paint, runs
the detection, then holds the busy state briefly so a five-millisecond detection
does not flash and look like a glitch. The synchronous `detectUnrealInstalls()`
is still available for tests and non-UI callers.

## 4. Queue file (`jobs.json`)

### Top-level schema

```json
{
  "jobs": []
}
```

There is no schema-version field in the current format. Readers supply defaults
for missing keys.

### Job object

| Field | Type | Default | Notes |
|---|---|---|---|
| `id` | string | generated UUID | identity |
| `name` | string | empty | plugin name |
| `version` | string | `1.0` | plugin version |
| `pluginPath` | string | empty | path to `.uplugin` |
| `distPath` | string | empty | output folder |
| `ueVersions` | string[] | empty | one task per entry |
| `platforms` | string[] | empty | one UAT call per task |
| `buildProfile` | string | `Production` | `Production` or `Debug` |
| `priority` | string | `Normal` | `Normal`, `High`, `Urgent` |
| `optFAB` | bool | true | UI preset: ticks ZIP + clean Intermediate/Binaries |
| `optZIP` | bool | true | archive the package |
| `optCleanInter` | bool | true | remove `Intermediate/` |
| `optCleanBin` | bool | false | remove `Binaries/` |
| `optValidation` | bool | true | validate `.uplugin` before UAT |
| `status` | string | `queued` | queued/building/done/failed/partial/cancelled |
| `progress` | int | 0 | 0–100 |
| `message` | string | `Waiting for worker` | short status text |
| `lastOutputPath` | string | empty | package folder or archive from the last success |

### Example

```json
{
  "jobs": [
    {
      "id": "5b4b8e2b-2e16-4b1a-a5ee-5e5c9f3c9a9e",
      "name": "MyPlugin",
      "version": "1.0",
      "pluginPath": "C:/Projects/MyPlugin/MyPlugin.uplugin",
      "distPath": "C:/Builds/MyPlugin",
      "ueVersions": ["5.4", "5.5"],
      "platforms": ["Win64"],
      "buildProfile": "Production",
      "priority": "Normal",
      "optFAB": false,
      "optZIP": true,
      "optCleanInter": true,
      "optCleanBin": false,
      "optValidation": true,
      "status": "queued",
      "progress": 0,
      "message": "Waiting for worker",
      "lastOutputPath": ""
    }
  ]
}
```

### Writes and recovery

- Writes are debounced by 300 ms and use `QSaveFile` (temporary file + atomic
  commit). A crash mid-write leaves the previous file intact.
- On load, a job left in `building` is reset to `queued` with
  `Interrupted, ready to build again`.
- Import replaces the queue only when at least one job was parsed; an empty or
  corrupt file leaves the current queue untouched.

## 5. Logs

Default location:

```text
<AppData>/logs/
```

Custom location: `general/logsPath`. `SettingsManager::effectiveLogsPath()`
resolves the default when the key is empty. Keeping the key empty rather than
writing an absolute path means the default keeps following the platform.

File name:

```text
<sanitisedJobName>_<yyyyMMdd-HHmmss>_<jobId8>.log
```

- each run starts a new file;
- the first line is a header with the job name and start time;
- each line is `[hh:mm:ss] [LEVEL] message`;
- `LEVEL` is `INFO`, `WARN`, `ERROR` or `SUCCESS`;
- files older than 30 days are pruned at startup;
- `clearLogs()` deletes files but keeps one a running build still holds open.

## 6. Reset

`SettingsManager::reset()` clears the QSettings tree, the Engine registry, the
general preferences and re-runs detection. It does **not** delete `jobs.json` or
log files. The Reset queue action in the UI clears the queue separately.
