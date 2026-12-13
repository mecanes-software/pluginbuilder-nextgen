# FAQ and troubleshooting

## Where is the queue stored?

`%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` on Windows, or the equivalent
`QStandardPaths::AppDataLocation` on other platforms. Writes are atomic; a job
left in `building` by a crash is reset to `queued` on the next start.

## Where are the logs?

`<AppData>/logs/<JobName>_<yyyyMMdd-HHmmss>_<jobId8>.log`. Each run of a job
gets its own file; every task of that job appends to it. The live panel follows
the selected job. Settings → Logs can open the folder, move it, or clear old
files.

## Auto detection finds no engine

Check that:

1. the engine is installed and contains
   `Engine/Build/BatchFiles/RunUAT.bat`;
2. the Epic Launcher manifest exists at
   `%ProgramData%\Epic\UnrealEngineLauncher\LauncherInstalled.dat`, or the
   installation registered itself under
   `HKLM\SOFTWARE\EpicGames\Unreal Engine`;
3. the engine sits under a conventional folder: `%ProgramFiles%\Epic Games`,
   `%ProgramFiles(x86)%\Epic Games`, or `<drive>/Epic Games` /
   `<drive>/Program Files/Epic Games` on a local drive.

Detection now scans those folders as a fallback, which is what finds UE 5.8
when Epic's registry stops at 5.7 and the Launcher manifest is absent. A custom
installation outside these sources must be added manually with **Browse** on
Settings → Unreal Engine.

## `No engine configured for UE x.y`

The job references a version that is not present in the registry. Open
**Tools → Unreal Engine**, add or detect the installation, then save and run the
job again.

## Why is UAT used instead of UBT?

`BuildPlugin` is an AutomationTool command and lives in
`Engine/Build/BatchFiles/RunUAT.bat`. Pointing at `RunUBT.bat` produces an
unknown-command failure. `UatCommandBuilder` is unit-tested to keep this
invariant.

## Can several builds run in parallel?

The backend supports up to 8 concurrent **plugins** (`general/maxParallelJobs`),
and the scheduler never runs two Engine versions of the same plugin at once.
The current UI locks the setting to 1 with an explanation: measured builds on a
single Windows account gained nothing from concurrency. AutomationTool
serialises same-engine builds on a mutex, and different-engine builds compete
for UnrealBuildTool's shared rules file. The limit is kept for future hardware
and can be raised through the setting.

## Is “Prepare for FAB” a real Fab export?

It is a shortcut that ticks:

- Generate ZIP export;
- Delete Intermediate folder;
- Delete Binaries folder.

Each of the three remains individually editable afterwards, and the packaging
pipeline reads the flags as-is. It does not create a Fab marketplace listing or
upload anything.

## A job stays queued or building

- Read its log: validation, missing engine, platform and process errors are
  reported there.
- Check that the plugin file and output folder exist.
- Check that the selected Engine versions are configured.
- A build can take a long time; there is no watchdog, so use **Cancel** if UAT
  is stuck.
- Cancelling reports the job as `cancelled`, not `failed`.

## Why did my project stop building after I moved it?

CMake build trees store absolute paths. Delete the build directory and configure
again. This is the cause of the `CMakeCache.txt directory … is different` and
`source directory … does not exist` errors.

## Why does the compiler test fail with no message?

The MinGW `bin` directory is missing from `PATH`. Add
`C:\Qt\Tools\mingw1310_64\bin` and delete the partial build.

## How do I reset settings without losing my jobs?

Settings → Save/Reset clears QSettings and re-runs engine detection; it does not
touch `jobs.json`. The Reset queue action clears the queue separately. Logs can
be cleared from Settings → Logs without affecting the queue.

## How do I add a target platform?

Add it to the QML chip model and make sure `PlatformSupport` does not reject it
on the host. Unknown platform names are passed to UAT. Platform names are
token-like values, not arbitrary strings.

## How does the update check work?

At startup, when enabled, `UpdateChecker` performs an unauthenticated GET on the
public GitHub releases API and compares the latest tag with the running version
(`PB_APP_VERSION`). It never downloads or installs anything; **Check Update**
only reveals a link. Offline or rate-limited failures are silent.

## How do I run the tests?

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

There are 11 suites; `-R <suite>` runs one of them.

## How do I contribute?

See [contributing.md](contributing.md). The short version: focused change,
bilingual comments, tests, build + ctest, no generated files.
