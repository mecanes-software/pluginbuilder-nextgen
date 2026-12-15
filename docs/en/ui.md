# QML UI

## Screenshots

These captures use demo data (`C:/Demo/...`); no user path is shown.

### Main screen

![Main screen with a queued job selected](../images/main-screen.png)

### Settings — Unreal Engine

![Unreal Engine settings](../images/settings-unreal-engine.png)

### Settings — Build

![Build settings](../images/settings-build.png)

## 1. Modules and files

The UI is split into two QML modules:

| Module | URI | Role |
|---|---|---|
| `PluginBuilderNextGen` | `PluginBuilderNextGen` | singleton/constants and QDS event helpers |
| `PluginBuilderNextGenContent` | `PluginBuilderNextGenContent` | application window, screens and components |

Main files:

```text
PluginBuilderNextGenContent/
├─ App.qml                       ApplicationWindow, menus, dialogs
├─ MainScreen.qml                behaviour layer for MainScreenForm
├─ UI/
│  ├─ MainScreenForm.ui.qml      visual form (QDS-friendly)
│  └─ Components/
│     ├─ BuildJobCardForm.qml
│     └─ subcomponent/
│        ├─ ActionCenterButtons.qml
│        ├─ BuildLogPanel.qml
│        ├─ PlatformChips.qml
│        ├─ SettingsActionButton.qml
│        ├─ SettingsUbtRow.qml
│        └─ UEVersionsChips.qml
```

`MainScreenForm.ui.qml` is a `.ui.qml` file: it contains the visual tree and
simple bindings. Runtime behaviour that would require arbitrary functions is
kept in `MainScreen.qml` through `Connections` blocks. This keeps Qt Design
Studio's visual editor usable.

## 2. Component hierarchy

```mermaid
flowchart TD
    APP[App.qml ApplicationWindow] --> MENU[MenuBar]
    APP --> MS[MainScreen.qml]
    MS --> FORM[MainScreenForm.ui.qml]
    FORM --> SIDEBAR[Sidebar: job list + log]
    FORM --> MAIN[Main area]
    MAIN --> CARDS[Queue / Targets / Packaging cards]
    MAIN --> PATHS[Plugin source + output]
    MAIN --> META[Plugin metadata]
    MAIN --> CHIPS[UE versions + platforms]
    MAIN --> PACK[Packaging options]
    MAIN --> ACTION[Action center]
    MAIN --> LOG[BuildLogPanel]
    APP --> DLG[Settings / Reset / About / Import]
```

## 3. Theme

The palette is defined twice on purpose:

- `App.qml` owns the window/menu/dialog palette;
- `MainScreenForm.ui.qml` owns the form palette so QDS preview can render it
  without the backend context.

Both use the same dark values (`bg #0d1017`, `panel #181f2b`, `accent #5aa9ff`,
`green #39d08f`, `amber #ffbe55`, `red #ff6d7a`). When adding a colour, keep both
palettes aligned.

The Build profile and Priority selectors override `background`, `contentItem`,
`indicator`, the popup and the delegate so they match the dark theme instead of
falling back to Material's light default.

## 4. Main screen

### Sidebar

- `BuildJobModel` is exposed as `buildQueue.model`.
- The `ListView` uses `Layout.fillHeight: true`; an empty-state item is shown
  when the model is empty.
- A card displays status, progress, name, UE versions/platforms and a context
  menu (Delete).
- The sidebar pills (building/queued/done/failed/partial) call
  `buildQueue.count*`.

### Form

| Section | Purpose |
|---|---|
| Top bar | title, app badges, compact sidebar toggle |
| Queue / Targets / Packaging | selected job summary |
| PATHS | `.uplugin` and output folder, with Browse; two columns from 1200 px |
| PLUGIN METADATA | name, version, build profile, priority |
| UNREAL ENGINE VERSIONS | dynamic chips from the Engine registry |
| TARGET PLATFORMS | Win64 / Linux / Mac / Android / iOS |
| PACKAGING OPTIONS | FAB preset, ZIP, clean Intermediate/Binaries, validation |
| Action center | Add/Save and Build now |
| Build log | live output for the selected job |

The **Targets** card shows platform and profile information only; the Engine
version list lives in its dedicated section, so it is not duplicated.

### Dynamic UE chips

`MainScreen.qml::syncEngineVersions()` rebuilds the `ueVersions` `ListModel` from
`settingsManager.availableUeVersions` (with display names from
`availableUeDisplayNames()`):

- versions removed in Settings → Unreal Engine disappear;
- newly configured versions are appended automatically;
- existing checked states are preserved.

The `.ui.qml` model starts empty; it is populated at runtime. QDS preview will
therefore show no chips, which is expected.

### FAB preset

`Prepare for FAB` is a shortcut in `MainScreen.qml`: checking it sets `optZIP`,
`optCleanInter` and `optCleanBin` to `true`. Unticking any individual option
afterwards is respected; the C++ pipeline reads each flag as-is. There is no
hidden forcing in `BuildJob::setOptFAB()`.

### Validation

`Run validation before build` is a real option: it parses the `.uplugin` JSON
and checks its required fields before UAT starts. A successful check appears in
the log as `Plugin descriptor validated`.

`BuildQueue::validationProblems()` performs the same pre-flight from the form:
missing/invalid plugin, missing output folder, unconfigured Engine versions and
obviously unavailable platforms are all reported together.

### Elapsed time

`BuildLogPanel.qml` keeps a real elapsed counter for the active build. It
restarts at zero on each new build and is hidden while idle. It is not a fixed
placeholder.

## 5. Menus and dialogs

### File / Queue / Data

| Menu | Actions |
|---|---|
| File | Add job, Save, Quit |
| Queue | Start, Pause/Resume, Build now, Cancel, Reset |
| Data | Import queue, Export queue |
| Tools | Unreal Engine, Settings, Open logs, Clear logs, Check Update |
| Help | About Us |

### Tools → Unreal Engine

Opens the Settings dialog directly on its **Unreal Engine** page (`page = 0`).
The page lists every installation in the registry through `unrealInstalls`:

- version, display name, path and usability;
- **Browse** adds or updates an installation;
- **Remove** deletes it;
- **Auto detect** shows a busy indicator, then reports how many were added;
- obsolete installations can be kept for old jobs.

### Settings pages

| Page | Contents |
|---|---|
| Unreal Engine | registry rows, Browse, Auto detect |
| Build | concurrency setting (see below) |
| Logs | current folder, Open folder, Change location, Reset, Clear logs |

The concurrency spin box is intentionally **disabled** in the current UI and
explains why: measured builds on one Windows account do not gain from running
several plugins at once — AutomationTool serialises same-engine builds on a
mutex, and different-engine builds compete for UnrealBuildTool's shared rules
file. The backend supports 1–8 for experiments and future hardware.

`Clear logs` requires a second confirmation click. A log a running build still
holds open is kept, with an explanatory message.

### Other dialogs

| Dialog | Purpose |
|---|---|
| Reset queue | confirmation before `clearAll()` |
| Import queue | confirmation before replacing the queue |
| About | version, description and links |

All modal dialogs use a dark scrim:
`Overlay.modal: Rectangle { color: "#aa000000" }`.

## 6. Log panel

`BuildLogPanel.qml` uses a virtualised `ListView` (not a `Repeater`) so thousands
of lines do not create thousands of delegates. It shows timestamp, level badge
and message; the filter is controlled by `LogModel::setFilter(jobId)`.
`positionViewAtEnd()` follows new lines.

The panel offers:

- **All** and **Errors** views; the Errors view is backed by `DiagnosticModel`;
- copy all / copy line / clear;
- a live elapsed badge;
- a click on an error row reveals the offending source file.

The in-memory model is capped; the complete history is in the per-job file
(`buildQueue.openJobLogFile(id)`).

## 7. Combo boxes

The Build profile and Priority selectors are standard `ComboBox` controls with
explicit dark styling: background, border, content, indicator, popup background,
radius, delegate and popup list model. This replaced the temporary
`ThemedComboBox.qml` wrapper, which was removed after the merge because the
remote QML already styled its own combo boxes.

## 8. Accessibility

The main custom controls expose `Accessible.role`, `Accessible.name` and
`Accessible.onPressAction`. The chips expose checkbox roles. When adding a new
custom button, add the same properties.

## 9. Qt Design Studio constraints

- `.ui.qml` files must not contain arbitrary functions or imperative JavaScript
  outside `Connections`.
- Handlers such as option toggles, delete/close actions and sidebar toggles are
  implemented via `Connections` in `MainScreenForm.ui.qml` or `MainScreen.qml`.
- Layout-managed items use `Layout.preferredWidth/Height`, not raw
  `width`/`height`. Items inside a `Flow` (a positioner, not a layout) still use
  `width`/`height` intentionally.
- Generated QDS files (`Dependencies/Components`, `qds.cmake`, `.qrc`, `.qtds`)
  are not edited manually. `qds.cmake` is no longer included by the root
  `CMakeLists.txt`.

## 10. Adding UI

1. Create the component under `UI/Components/` or `subcomponent/`.
2. Add it to `PluginBuilderNextGenContent/CMakeLists.txt` `QML_FILES`.
3. Use theme properties instead of hard-coded colours.
4. Add bilingual comments for each property/function.
5. Prefer `Connections` over imperative handlers in `.ui.qml`.
6. Check with `qmllint`: no `FunctionsNotSupportedInQmlUi` or
   `layout-positioning` warnings.
