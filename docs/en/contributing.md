# Contributing

Thank you for considering a contribution. This project is an open-source Qt 6
desktop application; clarity and maintainability matter as much as features.

## 1. Before you start

- Read [Architecture](architecture.md) and [Backend](backend.md).
- Check the existing tests and the [Build & test](build-and-test.md) page.
- For a large change, open an issue first to discuss the design.

## 2. Workflow

1. Fork the repository and create a focused branch.
2. Make the smallest coherent change.
3. Add or update tests.
4. Add/update documentation in **both** `docs/en` and `docs/fr`.
5. Run the full build and test suite.
6. Open a pull request with a clear description and screenshots for UI changes.

Do not commit build directories, generated QDS artefacts, `.qtds` files or IDE
state. See the repository `.gitignore`.

## 3. C++ style

- C++17, Qt 6 conventions.
- Prefer `QString`, `QDir`, `QFileInfo`, `QSaveFile` over `std::filesystem` for
  consistency with the rest of the code.
- Keep the UI thread free of blocking work. Long work belongs in `QProcess`;
  do not add worker threads without a measured reason.
- Use `Q_OBJECT`, `Q_PROPERTY` and signals for QML-exposed classes.
- Validate data at the boundary (queues, settings, files) and fail with a clear
  message.
- Do not use `system()`. Pass argument lists to `QProcess`.
- Preserve the atomic persistence pattern (`QSaveFile` + `cancelWriting()` on a
  short write).
- Keep `PbCore` free of Qt Quick, Widgets and QML. That is what makes it
  testable without a GUI.

### Bilingual comments

Every class, struct, enum, function, signal, slot, property and member variable
must have a bilingual comment. French-only or English-only blocks are not
accepted.

Header example:

```cpp
/**
 * @brief EN: Validates a build task before starting UAT.
 *        FR: Valide une tâche de build avant de lancer UAT.
 *
 * @param task  EN: Task to validate. / FR: Tâche à valider.
 * @param error EN: Optional error message. / FR: Message d'erreur optionnel.
 * @return EN: true when the task is safe to run. / FR: true si la tâche peut être lancée.
 */
static bool validateTask(const BuildTask &task, QString *error = nullptr);
```

Member example:

```cpp
QQueue<BuildTask> m_queue; ///< EN: Pending tasks. / FR: Tâches en attente.
```

Implementation example:

```cpp
// EN: A crash emits errorOccurred() then finished(); only FailedToStart
//     must conclude here, otherwise the task would be finished twice.
// FR: Un crash émet errorOccurred() puis finished() ; seul FailedToStart
//     doit conclure ici, sinon la tâche serait terminée deux fois.
```

Keep `Q_PROPERTY` declarations on one line with compact spacing:

```cpp
Q_PROPERTY(QString version READ version WRITE setVersion NOTIFY versionChanged)
```

## 4. QML style

- Use the shared dark palette; avoid literal colours when a palette property is
  available.
- Prefer `Layout.fillWidth`, `Layout.preferredHeight` in layout-managed items.
- `.ui.qml` files must not contain imperative JavaScript outside `Connections`.
- Add `Accessible.role` / `Accessible.name` to custom interactive controls.
- Keep `MainScreenForm.ui.qml` visual; put behaviour in `MainScreen.qml`.
- Add new QML files to `PluginBuilderNextGenContent/CMakeLists.txt`.
- Comments should explain sections, properties and non-obvious bindings, in
  English and French.

## 5. Tests

- Add a Qt Test for every backend behaviour change.
- Link `PbCore` directly for logic tests; use `FakeTaskRunner` for scheduler
  tests instead of launching real UAT.
- Use `QTemporaryDir` and test-mode paths; never touch the real user data.
- Use `QSignalSpy` for asynchronous `QProcess`/packaging flows.
- A bug fix should include a regression test that fails before the fix.
- Run:

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

## 6. Documentation

Every user-visible or architectural change should update:

- `README.md` for the feature overview;
- `docs/en/*` and `docs/fr/*` for the details;
- the comment blocks in the affected source files.

The French and English pages should stay in sync. If you are not fluent in one
language, say so in the PR and a maintainer can help.

## 7. Architecture rules

- QML must not create `QProcess` objects or parse queue files itself. Use
  `BuildQueue`.
- `BuildQueue` is the only owner of job/task accounting and the only object QML
  calls for queue actions.
- `TaskScheduler` owns concurrency, priority, retries and cancellation.
- `ProcessTaskRunner` owns one process and one packaging pipeline.
- `UatCommandBuilder` is the only place that builds UAT arguments.
- `JobExecution` is the only place that derives a job status from its tasks.
- `JobStorage` is the only writer of `jobs.json`.
- `SettingsManager` is the only owner of `QSettings` and the engine registry.
- `JobLogWriter` is the only writer of per-job log files.
- `PostBuildPipeline` is the only place that deletes package subfolders or
  archives a package.
- New statuses must be added to `pb::JobStatus` / `pb::TaskStatus` and handled
  by `JobExecution` and `BuildQueue`.

## 8. Security checklist

Before submitting:

- [ ] New command-line values are validated.
- [ ] Imported JSON cannot erase the queue on a parse error.
- [ ] File writes use `QSaveFile` where appropriate.
- [ ] Error paths emit a user-visible message/log.
- [ ] A failed archive does not delete a successful build.
- [ ] No secrets or personal paths are committed.
- [ ] Logs/docs do not contain real user data.

## 9. Commit messages

Use a short imperative subject and a body explaining the why and the impact:

```text
fix(queue): keep multi-target jobs building until the last task

A job was marked done after the first task because taskFinished was
handled per task. Track the aggregate in JobExecution and only finalize
when every task has finished, so a two-version job no longer reports
success while the second version is still compiling.
```

## 10. Review checklist

- Does the change preserve the single-terminal-result invariant?
- Does it preserve one-version-at-a-time per plugin?
- Does it keep the queue atomic and recoverable?
- Is the UI still usable with zero/one/many engines and jobs?
- Do tests cover failure, cancellation and retry paths?
- Are EN/FR docs and comments updated?

## 11. License

By contributing, you agree that your contribution is licensed under the MIT
License (see `LICENSE`).
