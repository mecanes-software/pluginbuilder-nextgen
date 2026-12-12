# Security and limitations

## 1. Threat model

Plugin Builder Next Gen is a local, single-user desktop application. It does not
expose a network service. The relevant trust boundaries are:

| Boundary | Trust level | Examples |
|---|---|---|
| QML → C++ invokables | trusted UI, untrusted values | paths, target lists, names |
| Imported queue file | **untrusted** | `queue.json` received from another machine |
| `jobs.json` on disk | untrusted after external edits | manually edited or corrupted file |
| Settings (`QSettings`) | local user / other apps | engine paths, defaults |
| Unreal Engine install | trusted local toolchain | `RunUBT.bat`, `UnrealBuildTool.exe` |
| Plugin source | trusted by the developer, but its `Build.cs` executes during build | arbitrary C# build logic |

## 2. Command-line injection

UBT is launched either with:

- `RunUBT.bat`, which Windows runs through `cmd.exe`; or
- `UnrealBuildTool.exe` directly.

A `.bat` adds a shell layer, so values must not be able to break out of an
argument. `BuildRunner` applies:

- UE version: `^\d{1,2}\.\d{1,2}$`;
- platform: `^[A-Za-z][A-Za-z0-9_]{0,31}$`;
- plugin/output path: non-empty, no `& | < > ^ % ! "` and no CR/LF;
- `.uplugin` must exist and have the right extension;
- UBT path must be an existing file.

Arguments are passed as a `QStringList` to `QProcess::setArguments()`; no
`system()` call and no manual shell concatenation. The package folder name
contains the plugin base name, UE version, platform and a short job id, and is
created under the validated output folder.

> If you add a new command-line field, extend `isSafeCommandValue()` and the
> task validator before using it.

## 3. Untrusted JSON

`JobStorage::importFromFile()` and `load()`:

- limit the file to 16 MiB;
- parse into a temporary list;
- validate the root object/array and the `jobs` array;
- cap the number of jobs at 5,000;
- normalise UUIDs (regenerate invalid/duplicate ids);
- clamp progress to 0–100;
- normalise unknown statuses to `queued`;
- sanitise lists (deduplicate, empty removal, max 32);
- never replace the current model on a parse error;
- move corrupt files to `jobs.corrupt-<timestamp>` instead of deleting them.

The queue is written with `QSaveFile` (temporary file + atomic commit) and keeps
one `.bak` copy.

## 4. ZIP handling

The application **creates** ZIP archives; it does not extract them, so Zip Slip
is not applicable to the current code. Creation is still hardened:

- source directory must exist;
- destination must be outside the source directory;
- destination is written as `<output>.tmp.zip` and renamed after verification;
- the archive must exist, be non-empty and start with the `PK` signature;
- the tool is selected from `zipper.exe`, Windows `tar`, or Unix `zip`;
- tools are looked up in the application directory and `PATH`; installing the
  application in a user-writable directory remains a local code-execution risk
  common to desktop apps.

If extraction is added later, it must validate every entry:

- reject absolute paths, drive letters, `..`, ADS (`:`), and reserved Windows
  names;
- canonicalise the target and require it to stay under the extraction root;
- reject symlinks/junctions unless explicitly supported;
- enforce size and entry-count limits.

## 5. Process control

- `QProcess` runs asynchronously; the UI is never blocked waiting for UBT.
- On Windows, cancellation uses `taskkill /PID <pid> /T /F` to kill the process
  tree, followed by `QProcess::kill()`.
- A 2-hour watchdog prevents an indefinitely stuck build.
- Standard input is redirected to the null device so a tool cannot wait for
  keyboard input.
- `stdout`/`stderr` are merged to avoid losing errors and unbounded stderr
  buffering.

## 6. Local data

- Single instance is enforced with a `QLockFile` in the application data folder
  (30 s stale timeout).
- Logs contain plugin paths, engine paths and build output; treat them as
  developer data when sharing bug reports.
- `QSettings` may contain local paths; it contains no secrets or tokens.
- The application does not collect telemetry.

## 7. Non-goals

- **Not a sandbox.** Building an Unreal plugin executes the plugin's `Build.cs`;
  a malicious plugin can run arbitrary code with the user's privileges. Only
  build plugins you trust.
- **Not a multi-user service.** There is no authentication, authorization or
  remote API.
- **Not a general-purpose package manager.** It orchestrates UBT and optional
  ZIP export.

## 8. Reporting a vulnerability

Please do not open a public issue for a security problem. Contact the
maintainers privately (see the repository profile) with:

- affected version/commit;
- reproduction steps;
- impact assessment;
- a suggested fix if available.

## 9. Contributor checklist

- [ ] Every new external value is validated before use in a command line.
- [ ] No `system()` / shell concatenation.
- [ ] JSON changes keep backward compatibility or bump `schemaVersion`.
- [ ] Persistence still uses `QSaveFile` and preserves the backup/quarantine
  behaviour.
- [ ] New filesystem operations check errors and paths.
- [ ] Tests cover the failure path, not only the happy path.
