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
- Keep the UI thread free of blocking work. Long work belongs in `QProcess` or
  an explicitly designed worker.
- Use `Q_OBJECT`, `Q_PROPERTY` and signals for QML-exposed classes.
- Validate data at the boundary (queues, settings, files) and fail with a clear
  message.
- Do not use `system()`. Pass argument lists to `QProcess`.
- Preserve the atomic persistence pattern (`QSaveFile`, `.bak`, quarantine).

### Bilingual comments

Every class, struct, enum, function, signal, slot, property and member variable
must have a bilingual comment.

Header example:

```cpp
/**
 * @brief EN: Validates a build task before starting UBT.
 *        FR: Valide une tâche de build avant de lancer UBT.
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

## 4. QML style

- Use the shared dark palette; avoid literal colours when a palette property is
  available.
- Prefer `Layout.fillWidth`, `Layout.preferredHeight` in layout-managed items.
- `.ui.qml` files must not contain imperative JavaScript outside `Connections`.
- Add `Accessible.role` / `Accessible.name` to custom interactive controls.
- Keep `MainScreenForm.ui.qml` visual; put behaviour in `MainScreen.qml`.
- Add new QML files to `PluginBuilderNextGenContent/CMakeLists.txt`.
- Comments should explain sections, properties and non-obvious bindings.

## 5. Tests

- Add a Qt Test for every backend behaviour change.
- Use `QTemporaryDir` and test-mode paths; never touch the real user data.
- Use `QSignalSpy` for asynchronous `QProcess`/ZIP flows.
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
- `BuildQueue` is the only owner of job/task accounting.
- `BuildRunner` owns process lifecycle and single-shot task completion.
- `JobStorage` is the only writer of `jobs.json`.
- `SettingsManager` is the only owner of QSettings and UE detection.
- `ZipHelper` owns ZIP tool selection and archive verification.
- New statuses must be added to `JobStatus` and handled by `BuildQueue`.

## 8. Security checklist

Before submitting:

- [ ] New command-line values are validated.
- [ ] Imported JSON is bounded and validated.
- [ ] File writes use `QSaveFile` where appropriate.
- [ ] Error paths emit a user-visible message/log.
- [ ] No secrets or personal paths are committed.
- [ ] Logs/docs do not contain real user data.

## 9. Commit messages

Use a short imperative subject and a body explaining the why:

```text
fix(queue): keep multi-target jobs building until the last task

A job was marked done after the first task because taskFinished was
handled per task. Track remaining tasks per job and only finalize when
the counter reaches zero.
```

## 10. Review checklist

- Does the change preserve the single-terminal-signal invariant?
- Does it keep the queue atomic and recoverable?
- Is the UI still usable with zero/one/many engines and jobs?
- Are new values safe for a `.bat` via `cmd.exe`?
- Do tests cover failure and cancellation paths?
- Are EN/FR docs and comments updated?

## 11. License

By contributing, you agree that your contribution is licensed under the MIT
License (see `LICENSE`).
