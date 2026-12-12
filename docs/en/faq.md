# FAQ and troubleshooting

## Where is the queue stored?

`%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` on Windows, or the equivalent
`QStandardPaths::AppDataLocation` on other platforms. A `.bak` copy and
`jobs.corrupt-*` quarantine files can live next to it.

## Where are the logs?

`<AppData>/logs/<JobName>_<jobId8>.log`. Each job has its own file; all tasks of
that job append to it. The live panel follows the selected job.

## Auto complete finds no engine

Check that:

1. the engine is installed and contains either
   `Engine/Build/BatchFiles/RunUBT.bat` or
   `Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`;
2. the Epic registry keys or launcher manifests exist;
3. the installation is under one of the scanned common folders (or use Browse).

A custom installation outside the scanned locations must be added manually.

## `UBT not configured for UE x.y`

The job references a version whose path is empty or no longer exists. Open
Tools → Unreal Engine, run Auto complete or Browse the correct launcher, then
Save.

## Why is `UnrealBuildTool.exe` used instead of `RunUBT.bat`?

Some engine installations do not ship `RunUBT.bat`. Detection falls back to the
UBT executable, which accepts the same `BuildPlugin -Plugin=… -Package=…`
arguments. Both are valid launch strategies.

## A job stays queued/building

- Read its log: validation, missing UBT path and process errors are reported
  there.
- Check that the plugin file and output folder exist.
- A build can take a long time; the watchdog is 2 hours.
- Cancel the job to return it to `queued`.

## Can several builds run in parallel?

No. The runner is intentionally sequential. Running several UBT processes would
compete for CPU and intermediate files. Parallelism is a future extension point.

## Is “Prepare for FAB” a real Fab export?

No. It is a shortcut that enables:

- Generate ZIP export;
- Delete Intermediate folder;
- Delete Binaries folder.

It does not create a Fab marketplace structure yet.

## Why did my project stop building after I moved it?

CMake build trees store absolute paths. Delete the build directory and configure
again. This is the cause of the `CMakeCache.txt directory … is different` and
`source directory … does not exist` errors.

## Why does the compiler test fail with no message?

The MinGW `bin` directory is missing from `PATH`. Add
`C:\Qt\Tools\mingw1310_64\bin` and delete the partial build.

## How do I reset settings without losing my jobs?

Settings → Reset settings clears QSettings only. Queue → Reset clears the queue.
The two actions are separate.

## How do I add a target platform?

Add it to the QML chip model and make sure `BuildRunner::isSafePlatform()` and
the validation rules accept it. Platform names are token-like values, not
arbitrary strings.

## How do I contribute?

See [contributing.md](contributing.md). The short version: focused change,
bilingual comments, tests, build + ctest, no generated files.
