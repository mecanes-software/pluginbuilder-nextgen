# Build et tests

## 1. Chaîne d'outils de référence

| Outil | Valeur de référence |
|---|---|
| Qt | 6.11.1 MinGW 64 bits |
| Qt minimum | 6.8 |
| CMake | 3.30.5 (minimum 3.21.1) |
| Compilateur | MinGW GCC 13.1.0 |
| Générateur | `MinGW Makefiles` (kit Qt Creator) |
| Standard C++ | C++17 |

D'autres kits Qt 6.8+ devraient fonctionner. Le QML utilise `FileDialog`,
`FolderDialog`, `BusyIndicator`, `reuseItems`, les propriétés de délégué
`required` et `Overlay.modal`, disponibles dans les versions Qt 6 prises en
charge.

## 2. Récupérer les sources

`libs/QApi` est un sous-module Git utilisé par la vérification de mise à jour.
Un clone simple le laisse vide et CMake s'arrête avec un message explicite :

```powershell
git clone --recurse-submodules https://github.com/mecanes-software/pluginbuilder-nextgen.git
# ou, dans un clone existant :
git submodule update --init --recursive
```

## 3. Configurer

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

Le dossier `bin` de MinGW doit être dans `PATH` pendant la configuration et le
build : `cc1plus.exe` charge ses DLL depuis ce dossier. Sans lui, GCC sort avec
le code 1 et aucun message utile.

### Options CMake

| Option | Défaut | Signification |
|---|---|---|
| `BUILD_PB_TESTS` | `ON` | Construit les 11 suites Qt Test et les enregistre dans CTest |
| `BUILD_QDS_COMPONENTS` | `OFF` | Construit les composants Qt Quick Studio générés |
| `LINK_INSIGHT` | `ON` | Lie le tracker Qt Insight facultatif |

Désactiver les tests pour un build applicatif pur :

```powershell
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ... -DBUILD_PB_TESTS=OFF
```

## 4. Compiler

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
```

Cibles :

| Cible | Rôle |
|---|---|
| `PluginBuilderNextGenApp` | l'application |
| `PbCore` | bibliothèque statique de logique métier (Qt Core uniquement) |
| `PluginBuilderNextGen` | module singleton QML |
| `PluginBuilderNextGenContent` | module QML des écrans/composants |
| `QApi` | bibliothèque HTTP compilée depuis le sous-module |
| `Dependencies` / plugins générés | composants Qt Quick Studio, si activés |
| `tst_*` | un exécutable par suite de tests |

### Build propre

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
cmake -S .\PluginBuilderNextGen -B .\PluginBuilderNextGenApp-Debug ...
cmake --build .\PluginBuilderNextGenApp-Debug --parallel
```

Un build propre est la manière attendue de vérifier qu'aucun artefact généré ne
manque au dépôt.

## 5. Lancer

```powershell
.\PluginBuilderNextGenApp-Debug\PluginBuilderNextGenApp.exe
```

Les builds Debug conservent le sous-système console pour que les messages
`qWarning`/Qt soient visibles. Les builds Release utilisent `WIN32_EXECUTABLE`.

## 6. Tests

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

Chaque suite utilise `QTEST_GUILESS_MAIN` quand c'est possible et un mode
`QStandardPaths` spécifique aux tests : les vraies données utilisateur ne sont
jamais touchées.

| Suite | Ce qu'elle vérifie |
|---|---|
| `tst_taskscheduler` | Comptabilité des emplacements, ordre des priorités, pause, annulation, nouveaux essais, une version à la fois par plugin, émission de `idle` |
| `tst_uatcommandbuilder` | RunUAT (pas RunUBT), guillemets, jointure des plateformes, profils, unicité du staging, `-WaitForUATMutex`, clés de ressource |
| `tst_outputparser` | Extraction de progression, classification de sévérité, diagnostics MSVC/Clang, détection de contention BuildRules |
| `tst_jobexecution` | Agrégation multi-tâches, résultats partiels/annulés, progression moyenne qui ne recule pas |
| `tst_archiver` | Compression/lecture réelle, structure des entrées, nettoyage du pipeline, un ZIP raté ne supprime jamais le package, refus d'un package vide |
| `tst_joblogwriter` | Un fichier par job, historique complet, jobs concurrents, fichiers de réexécution, noms sûrs, élagage, sûreté de `clearLogs` |
| `tst_logmodel` | Plafond FIFO, filtrage, copie, nettoyage par job, exposition des rôles |
| `tst_diagnosticmodel` | Seuls les vrais diagnostics sont gardés, affichage fichier/ligne, filtrage par job, plafond |
| `tst_unrealregistry` | Identité par version, ajout/mise à jour/suppression, ordre naturel, règles obsolète/utilisable, aller-retour JSON, fusion détecté/manuel |
| `tst_platformsupport` | Plateforme hôte toujours autorisée, Apple rejeté hors macOS, vérifications NDK, plateformes inconnues laissées à UAT |
| `tst_updatechecker` | Ordre numérique des versions, préfixe `v`, suffixes de pré-release, aucun update sur un checker neuf |

Les suites contiennent actuellement 188 fonctions de test (187 cas plus
`initTestCase`) réparties en 11 entrées CTest. Lancer une seule suite est aussi possible :

```powershell
ctest --test-dir .\PluginBuilderNextGenApp-Debug -R tst_taskscheduler --output-on-failure
```

### Ajouter un test

1. Créer `tests/tst_<zone>.cpp` avec `QTEST_GUILESS_MAIN` (n'utiliser
   `QTEST_MAIN` que si des types GUI sont réellement nécessaires).
2. Ajouter le nom à `PB_TESTS` dans `tests/CMakeLists.txt`.
3. Lier `PbCore` plus seulement les modules Qt nécessaires. Pour les modèles
   adaptateurs, voir le motif `EXTRA_SOURCES`/`EXTRA_LIBS` déjà utilisé par
   `tst_logmodel` et `tst_updatechecker`.
4. Utiliser `QTemporaryDir` pour les fichiers et `QSignalSpy::wait()` pour les
   chemins asynchrones.
5. Couvrir les chemins d'échec et d'annulation, pas seulement le cas nominal.

## 7. Installation, déploiement et paquet de release

### 7.1 Release Windows portable (recommandé)

Le dépôt fournit un script qui effectue tout le build de release :

```powershell
.\scripts\build-release.ps1
```

Il configure un build Release dans `build-release/`, compile
`PluginBuilderNextGenApp`, l'installe dans `dist/`, déploie le runtime Qt et les
modules QML avec `windeployqt`, copie la licence et les README, vérifie que
l'exécutable déployé démarre, puis produit :

```text
dist\bin\PluginBuilderNextGenApp.exe   application portable et ses DLL
release\PluginBuilderNextGen-<version>-win64.zip
```

Surcharger les chemins du kit s'ils diffèrent :

```powershell
.\scripts\build-release.ps1 `
  -QtDir C:\Qt\6.9.3\mingw_64 `
  -MinGwDir C:\Qt\Tools\mingw1310_64
```

Utiliser `-SkipZip` pour conserver le dossier déployé sans créer l'archive. Le
résultat est un dossier et un ZIP portables, pas un installateur signé : la
signature de code et la création d'un installateur ne font pas partie du script.

### 7.2 Déploiement manuel

Pour exécuter les étapes soi-même :

```powershell
cmake -S .\PluginBuilderNextGen -B .\build-release `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64 `
      -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
      -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe `
      -DBUILD_PB_TESTS=OFF

cmake --build .\build-release --target PluginBuilderNextGenApp --parallel
cmake --install .\build-release --prefix .\dist

C:\Qt\6.11.1\mingw_64\bin\windeployqt.exe `
  --release --compiler-runtime `
  --qmldir .\PluginBuilderNextGen\PluginBuilderNextGenContent `
  .\dist\bin\PluginBuilderNextGenApp.exe
```

`--qmldir` est indispensable : sans lui, `windeployqt` ne sait pas quels modules
Qt Quick l'application importe et le build déployé échoue au démarrage.
`--compiler-runtime` ajoute les DLL MinGW.

Vérifier le résultat sans Qt dans `PATH` :

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\dist\bin\PluginBuilderNextGenApp.exe
```

Un paquet portable complet contient aussi `LICENSE`, `README.md` et
`README_FR.md` ; le script de release les copie.

## 8. Dépannage

### `CMakeCache.txt directory ... is different`

Le dossier de build a été déplacé avec le dépôt. Les dossiers de build CMake ne
sont pas relocalisables. Supprimer le dossier et reconfigurer.

```powershell
Remove-Item -Recurse -Force .\PluginBuilderNextGenApp-Debug
```

### `The CXX compiler identification is unknown` / le test compilateur échoue

`C:\Qt\Tools\mingw1310_64\bin` n'est pas dans `PATH`. `cc1plus.exe` ne trouve pas
ses DLL. Ajouter le dossier `bin` de MinGW au `PATH` et supprimer le build
partiel.

### `The QApi submodule is missing`

Lancer `git submodule update --init --recursive`, puis reconfigurer.

### Avertissements de shaders Qt pendant un build propre

Qt tente de cross-compiler les shaders QDS vers SPIR-V/HLSL et signale
`spirv-opt`/`fxc` manquants. Ces avertissements ne sont pas fatals ; le build
réussit quand même.

### `qds.cmake` est absent

Il n'est volontairement ni suivi ni inclus. Le `CMakeLists.txt` racine déclare
explicitement les sous-dossiers QML. Qt Design Studio peut régénérer
`qds.cmake` ; il est ignoré par Git et n'est pas utilisé par le build.

### Module QML introuvable à l'exécution

Lancer l'application depuis l'arborescence de build ou déployer les modules QML
à côté. L'application ajoute `applicationDirPath()/qml` et `:/` comme chemins
d'import.

### Qt Creator utilise un autre dossier de build

Vérifier la configuration du projet : le dossier attendu est
`../PluginBuilderNextGenApp-Debug` relativement au projet. Supprimer toute
ancienne configuration pointant vers un disque déplacé.

## 9. Idées d'intégration continue

Un job CI minimal ferait :

1. installer Qt 6.8+ avec MinGW et initialiser le sous-module ;
2. configurer avec `-DBUILD_PB_TESTS=ON` ;
3. compiler `all` ;
4. lancer `ctest --output-on-failure` ;
5. éventuellement lancer `qmllint` sur le QML first-party (hors
   `Dependencies`).

## 10. Hygiène du dépôt

Ne pas committer :

- `PluginBuilderNextGenApp-Debug/`, `build/`, `*-Release/` ;
- `CMakeFiles/`, `CMakeCache.txt`, `Makefile`, `build.ninja`, `.ninja_*` ;
- `.qt/`, `.rcc/`, `meta_types/`, `qmltypes/` ;
- `qds.cmake`, les `.qrc` générés, les `.cpp` de plugins générés ;
- les fichiers de session Qt Design Studio `.qtds`.

Ces motifs sont appliqués par `.gitignore`.
