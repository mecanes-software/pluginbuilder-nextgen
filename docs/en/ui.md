# QML UI

## 1. Modules and files

The UI is split into two QML modules:

| Module | URI | Role |
|---|---|---|
| `PluginBuilderNextGen` | `PluginBuilderNextGen` | singleton/constants and QDS event helpers |
| `PluginBuilderNextGenContent` | `PluginBuilderNextGenContent` | application window, screens and components |

Main files:

```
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
│        ├─ SettingsUbtRow.qml
│        ├─ ThemedComboBox.qml
│        └─ UEVersionsChips.qml
└─ ...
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
    APP --> DLG[Settings / Unreal Engine / Reset / About / Import]
```

## 3. Theme

The palette is defined twice on purpose:

- `App.qml` owns the window/menu/dialog palette;
- `MainScreenForm.ui.qml` owns the form palette so QDS preview can render it
  without the backend context.

Both use the same dark values (`bg #0d1017`, `panel #181f2b`, `accent #5aa9ff`,
`green #39d08f`, `amber #ffbe55`, `red #ff6d7a`). When adding a colour, keep both
palettes aligned.

`ThemedComboBox.qml` receives the palette through explicit properties
(`colorBg`, `colorPanel`, `colorAccent`, …) so its popup is styled consistently
and does not fall back to Material's light default.

## 4. Main screen

### Sidebar

- `BuildJobModel` is exposed as `buildQueue.model`.
- The `ListView` uses `Layout.fillHeight: true`; an empty-state item is shown
  when `pluginsInfo.count === 0`.
- A card displays status, progress, name, UE versions/platforms and a context
  menu (Delete).
- The sidebar pills (building/queued/done/failed/partial) call
  `buildQueue.count*`.

### Form

| Section | Purpose |
|---|---|
| Top bar | title, app badges, compact sidebar toggle |
| Queue / Targets / Packaging | selected job summary |
| PATHS | `.uplugin` and output folder, with Browse |
| PLUGIN METADATA | name, version, build profile, priority |
| UNREAL ENGINE VERSIONS | dynamic chips from configured engines |
| TARGET PLATFORMS | Win64 / Linux / Mac / Android / iOS |
| PACKAGING OPTIONS | FAB preset, ZIP, clean Intermediate/Binaries, validation |
| Action center | Add/Save and Build now |
| Build log | live output for the selected job |

### Dynamic UE chips

`MainScreen.qml::syncEngineVersions()` rebuilds the `ueVersions` `ListModel` from
`settingsManager.configuredVersions`:

- versions removed in Tools → Unreal Engine disappear;
- new versions (e.g. 5.9) are appended automatically;
- existing checked states are preserved.

The `.ui.qml` model starts empty; it is populated at runtime. QDS preview will
therefore show no chips, which is expected.

### FAB preset

`Prepare for FAB` is a shortcut:

- checking it sets `optZIP`, `optCleanInter` and `optCleanBin` to `true`;
- the C++ `BuildJob::setOptFAB()` enforces the same rule;
- unchecking FAB leaves the individual options untouched.

The three options remain individually editable after the preset is applied; a
subsequent save with FAB still checked re-applies the preset.

### Validation

`Run validation before build` is a real option: it parses the `.uplugin` JSON and
checks `FileVersion`. A successful check appears in the log as
`Plugin validation passed`.

## 5. Dialogs and menus

### Tools → Unreal Engine

- Lists **only configured versions** (`settingsManager.configuredVersions`).
- Browse / Delete per row.
- Auto complete:
  - shows `Detecting…` and a `BusyIndicator`;
  - keeps the loading state for at least 2 seconds (QML `Timer`);
  - calls `settingsManager.detectedEngines()` and `autoCompleteUbtPaths()`;
  - reports detected/added counts.
- Save persists explicitly; Close closes.
- The dialog height is derived from the number of configured versions.

### Settings

General preferences only:

- default output folder (`browseDefaultDistPath()`);
- Open logs folder;
- Reset settings;
- application version.

Engine paths live in the Unreal Engine dialog to avoid duplication.

### Other dialogs

| Dialog | Purpose |
|---|---|
| Reset queue | confirmation before `clearAll()` |
| Import queue | confirmation before replacing the queue |
| About | version and short description |

All modal dialogs use a dark scrim: `Overlay.modal: Rectangle { color: "#aa000000" }`.

## 6. Log panel

`BuildLogPanel.qml` uses a virtualised `ListView` (not a `Repeater`) so thousands
of lines do not create thousands of delegates. It shows timestamp, level badge
and message; the filter is controlled by `LogModel::setFilter(jobId)`.
`positionViewAtEnd()` follows new lines. The elapsed badge is driven by
`buildQueue.elapsedText`.

## 7. Themed combo boxes

`ThemedComboBox.qml` overrides:

- background/border/content/indicator;
- the popup background, radius and border;
- the delegate (dark row, blue highlight, `Consolas`);
- the popup `ListView` model (`control.delegateModel`).

It is used by the Build profile and Priority selectors.

## 8. Accessibility

The main custom controls expose `Accessible.role`, `Accessible.name` and
`Accessible.onPressAction`. The combobox/chips expose checkbox roles. When
adding a new custom button, add the same properties.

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

1. Create the component under `UI/Components/`.
2. Add it to `PluginBuilderNextGenContent/CMakeLists.txt` `QML_FILES`.
3. Use theme properties instead of hard-coded colours.
4. Add bilingual comments for each property/function.
5. Prefer `Connections` over imperative handlers in `.ui.qml`.
6. Check with `qmllint`: no `FunctionsNotSupportedInQmlUi` or
   `layout-positioning` warnings.
