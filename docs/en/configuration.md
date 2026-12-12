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

## 2. Unreal Engine paths

### Current format

```text
ubt/path51 = C:/.../Engine/Build/BatchFiles/RunUBT.bat
ubt/path53 = C:/.../Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe
ubt/path58 = ...
```

- The digits after `path` are the version without the dot: `path53` → `5.3`,
  `path510` → `5.10`.
- `configuredVersions` returns only entries with a non-empty value.
- The UI (Tools → Unreal Engine) lists configured versions only.

### Legacy format

Older builds stored a JSON array:

```json
{
  "unrealInstalls": [
    {
      "version": "5.8",
      "displayName": "UE 5.8",
      "enginePath": "C:/Program Files/Epic Games/UE_5.8",
      "autoDetected": true,
      "obsolete": false
    }
  ]
}
```

`SettingsManager::load()` reads this key and derives the UBT path from
`enginePath`:

1. `Engine/Build/BatchFiles/RunUBT.bat`
2. `Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`
3. `Engine/Binaries/DotNET/AutomationTool/UnrealBuildTool.exe`

Saving merges the current values into this legacy JSON so older builds can still
see the engines. Deleting a version removes it from both formats.

## 3. Engine detection

`detectedEngines()` collects candidates from:

1. **Registry**
   - `HKLM\SOFTWARE\EpicGames\Unreal Engine`
   - `HKLM\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine`
   - `HKCU\SOFTWARE\EpicGames\Unreal Engine`
   - `HKCU\SOFTWARE\Epic Games\Unreal Engine`
2. **Epic Games Launcher manifests**
   - `C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/*.item`
   - version from `AppName` (`UE_5.8`) or `DisplayName`.
3. **Common folders**
   - `C:/Program Files/Epic Games/UE_*`
   - `C:/Program Files (x86)/Epic Games/UE_*`
   - `C:/Epic Games/UE_*`
   - `D:/Epic Games/UE_*`, `D:/Program Files/Epic Games/UE_*`
   - `E:/Epic Games/UE_*`

A candidate is accepted only if a UBT launcher exists. Duplicate versions keep
the first valid candidate.

### Auto complete semantics

`autoCompleteUbtPaths()`:

- fills paths that are empty or point to a missing file;
- keeps an existing valid path;
- returns the number of **newly configured** paths;
- emits `revisionChanged` so QML refreshes.

## 4. General settings

| Key | Type | Default | Meaning |
|---|---|---|---|
| `general/defaultDistPath` | string | empty | pre-filled output folder for new jobs |
| `general/checkUpdatesOnStartup` | bool | true | reserved; no updater is currently implemented |

## 5. Queue file (`jobs.json`)

### Top-level schema

```json
{
  "schemaVersion": 1,
  "jobs": []
}
```

A legacy root-level array is also accepted on read.

### Job object

| Field | Type | Notes |
|---|---|---|
| `id` | string | UUID; regenerated if invalid or duplicated |
| `name` | string | trimmed, default `Untitled` |
| `version` | string | default `1.0` |
| `pluginPath` | string | absolute/cleaned path to `.uplugin` |
| `distPath` | string | output folder |
| `ueVersions` | string[] | deduplicated, max 32 |
| `platforms` | string[] | deduplicated, max 32 |
| `buildProfile` | string | `Production` or `Debug` |
| `priority` | string | `Normal`, `High`, `Urgent` |
| `optFAB` | bool | preset: forces the three options below |
| `optZIP` | bool | create `<package>.zip` |
| `optCleanInter` | bool | remove `<plugin>/Intermediate` after build |
| `optCleanBin` | bool | remove `<plugin>/Binaries` after build |
| `optValidation` | bool | validate `.uplugin` JSON + `FileVersion` |
| `status` | string | queued/building/done/failed/partial/cancelled |
| `progress` | int | 0–100 |
| `message` | string | short status text |

### Example

```json
{
  "schemaVersion": 1,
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
      "message": "Waiting for worker"
    }
  ]
}
```

### Recovery files

| File | Meaning |
|---|---|
| `jobs.json` | current queue |
| `jobs.json.bak` | previous successful write |
| `jobs.json.corrupt-YYYYMMDD-HHMMSS` | unreadable/oversized file moved aside |

Limits: 16 MiB, 5,000 jobs.

## 6. Logs

```text
<AppData>/logs/<sanitisedJobName>_<jobId8>.log
<AppData>/logs/global.log
```

The log line format is:

```text
[YYYY-MM-DD hh:mm:ss] [LEVEL] message
```

`LEVEL` is `INFO`, `WARN`, `ERROR` or `SUCCESS`. The live panel filter is
independent from the files.

## 7. Reset

`SettingsManager::reset()` clears the QSettings tree, the engine paths and the
general preferences. It does **not** delete `jobs.json` or log files. The Reset
queue action in the UI clears the queue separately.
