# Build et tests

## 1. Toolchain de référence

| Outil | Valeur de référence |
|---|---|
| Qt | 6.11.1 MinGW 64-bit |
| Qt minimum | 6.8 |
| CMake | 3.30.5 (minimum 3.21.1) |
| Compilateur | MinGW GCC 13.1.0 |
| Générateur | `MinGW Makefiles` (kit Qt Creator) |
| Standard C++ | C++17 |

D'autres kits Qt 6.8+ devraient fonctionner. Le QML utilise
`ThemedComboBox`, `Overlay.modal`, `FileDialog`, `FolderDialog`,
`BusyIndicator`, `reuseItems` et les propriétés `required` des délégués, tous
disponibles dans les versions Qt 6 supportées.

## 2. Configuration

```powershell
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;$env:PATH"

cmake -S .\PluginBuilderNextGen `
      -B .\PluginBuilderNextGenApp-Debug `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64 `
      -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
      -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
```

Le dossier `bin` de MinGW doit être dans le `PATH` pendant la configuration et
le build : `cc1plus.exe` charge ses DLL depuis ce dossier. Sans lui, GCC sort
avec le code 1 sans message utile.

## 3. Compilation

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
```

Cibles :

| Cible | Rôle |
|---|---|
| `PluginBuilderNextGenApp` | l'application |
| `PluginBuilderNextGen` | module QML singleton |
| `PluginBuilderNextGenContent` | module QML écrans/composants |
| `Dependencies` / plugins générés | composants Qt Quick Studio |
| `pbng_tests` | exécutable Qt Test |

### Build propre

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ...
cmake --build .\PluginBuilderNextGenApp-Debug --parallel
```

Un build propre est la façon attendue de vérifier qu'aucun artefact généré ne
manque dans le dépôt.

## 4. Lancer

```powershell
.\PluginBuilderNextGenApp-Debug\PluginBuilderNextGenApp.exe
```

Le build Debug utilise le sous-système console pour voir `qWarning`/messages Qt.
Les builds Release utilisent `WIN32_EXECUTABLE`.

## 5. Tests

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target pbng_tests
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

La suite utilise `QTEST_GUILESS_MAIN` et le mode test de `QStandardPaths`.

| Test | Vérification |
|---|---|
| `buildJobRoundTrip` | aller-retour JSON, assainissement des listes, clamp, statuts |
| `fabPresetEnablesPackagingOptions` | FAB force ZIP + clean Intermediate/Binaries |
| `buildRunnerValidation` | validation plateforme/version, arguments, chemins |
| `jobStorageRoundTrip` | sauvegarde atomique + `.bak` |
| `jobStorageKeepsQueueOnCorruptFile` | quarantaine, modèle conservé |
| `jobStorageRejectsInvalidImport` | import invalide ne remplace pas le modèle |
| `logModelFilteringAndTrimming` | invariants insert/remove filtrés + clamp |
| `buildJobModelClampsProgress` | rôles du modèle et borne 0–100 |
| `settingsExposeSupportedVersions` | liste des versions supportées |
| `buildRunnerRunsFakeUbt` | vrai QProcess + `.bat` + un seul signal terminal |
| `buildRunnerCapturesStderr` | canaux fusionnés + détection d'erreur |
| `buildQueueCompletesAllTasks` | job multi-cibles non terminé après la première tâche ; ZIP par cible |
| `zipHelperCreatesArchive` | création ZIP et signature `PK` |

### Ajouter un test

1. Ajouter un slot privé à `CoreTests` dans `tests/tst_core.cpp`.
2. Utiliser `QTemporaryDir` pour les fichiers et `QSignalSpy::wait()` pour
   l'asynchrone.
3. Ne jamais toucher aux données réelles ; le mode test redirige
   `QStandardPaths`.
4. Ajouter la source à `tests/CMakeLists.txt` si c'est un nouveau `.cpp`.

## 6. Installation et déploiement

```powershell
cmake --install .\PluginBuilderNextGenApp-Debug --prefix .\dist
```

`qt_generate_deploy_qml_app_script()` déploie Qt, les plugins QML et le runtime
MinGW. Vérifier l'application installée sans Qt dans le `PATH` :

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\dist\bin\PluginBuilderNextGenApp.exe
```

## 7. Dépannage

### `CMakeCache.txt directory ... is different`

L'arbre de build a été déplacé avec le dépôt. Les caches CMake ne sont pas
relogeables. Supprimer le dossier de build et reconfigurer.

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
```

### `The CXX compiler identification is unknown` / test compilateur en échec

`C:\Qt\Tools\mingw1310_64\bin` n'est pas dans le `PATH`. `cc1plus.exe` ne trouve
pas ses DLL. Ajouter le dossier au `PATH` et supprimer le build partiel.

### Warnings de shaders Qt lors d'un build propre

Qt essaie de cross-compiler les shaders QDS en SPIR-V/HLSL et signale
`spirv-opt`/`fxc` absents. Ces warnings ne sont pas fatals ; le build réussit.
Ils viennent des composants Qt Quick Studio générés.

### `qds.cmake` absent

Il n'est volontairement plus suivi ni inclus. Le `CMakeLists.txt` racine déclare
explicitement les sous-dossiers QML. Qt Design Studio peut le régénérer ; il est
ignoré par Git et n'est pas utilisé par le build.

### Module QML introuvable au runtime

Lancer l'application depuis l'arbre de build ou depuis le dossier `dist/`
installé. L'application ajoute `applicationDirPath()/qml` et `:/` aux chemins
d'import.

### Qt Creator utilise un autre dossier de build

Vérifier la configuration du projet : le dossier attendu est
`../PluginBuilderNextGenApp-Debug` relativement au projet. Supprimer toute
ancienne configuration pointant vers un disque déplacé.

## 8. Idées de CI

Un job CI minimal :

1. installer Qt 6.8+ avec MinGW ;
2. configurer avec `-DBUILD_TESTING=ON` ;
3. compiler `all` ;
4. exécuter `ctest --output-on-failure` ;
5. éventuellement lancer `qmllint` sur le QML first-party (hors
   `Dependencies`).

## 9. Hygiène du dépôt

Ne pas committer :

- `PluginBuilderNextGenApp-Debug/`, `build/`, `*-Release/` ;
- `CMakeFiles/`, `CMakeCache.txt`, `Makefile`, `build.ninja`, `.ninja_*` ;
- `.qt/`, `.rcc/`, `meta_types/`, `qmltypes/` ;
- `qds.cmake`, `.qrc` générés, `.cpp` de plugin générés ;
- les fichiers de session `.qtds` de Qt Design Studio.

Ces motifs sont appliqués par `.gitignore`.
