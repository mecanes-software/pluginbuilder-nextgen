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

Une release Windows portable est un build **Release** accompagné du runtime Qt,
des modules QML et des DLL MinGW, tous placés à côté de l'exécutable.

### 7.1 Depuis Qt Creator (recommandé)

Cette méthode part du principe que Qt Creator compile déjà le projet.

#### Étape 1 — Compiler en Release

1. Ouvrir `PluginBuilderNextGen/CMakeLists.txt` dans Qt Creator.
2. En bas à gauche, cliquer sur le kit sélectionné et choisir un kit **Release**
   (par exemple `Desktop Qt 6.11.1 MinGW 64-bit`). Ne pas rester en Debug.
3. Cliquer sur le marteau **Build** et attendre la fin de la compilation.

#### Étape 2 — Trouver l'exécutable

1. Dans Qt Creator, ouvrir le panneau **Compile Output**.
2. Repérer le dossier de build affiché au début de la compilation. Il ressemble
   à `build-PluginBuilderNextGenApp-Desktop_Qt_6_11_1_MinGW_64_bit-Release`.
3. Ouvrir ce dossier dans l'Explorateur Windows.
4. Chercher `PluginBuilderNextGenApp.exe` :
   - avec MinGW ou Ninja, il est généralement à la racine du dossier ;
   - avec MSVC, il peut être dans un sous-dossier `Release\`.
5. Ne copier **que l'exécutable**, pas tout le dossier de build.

#### Étape 3 — Créer `dist\portable` et copier l'exécutable

1. À la racine du dépôt (le dossier qui contient `README.md`), créer un dossier
   nommé `dist`, puis à l'intérieur un dossier nommé `portable`.
2. Copier `PluginBuilderNextGenApp.exe` dans `dist\portable`.
3. Vérifier que le chemin est bien `dist\portable\PluginBuilderNextGenApp.exe`.

#### Étape 4 — Ouvrir PowerShell dans `dist\portable`

1. Ouvrir le dossier `dist\portable` dans l'Explorateur Windows.
2. Cliquer dans la **barre d'adresse** (celle qui affiche le chemin, pas la barre
   de recherche).
3. Effacer le chemin, taper `powershell`, puis appuyer sur **Entrée**.
4. Une fenêtre PowerShell s'ouvre, déjà positionnée dans `dist\portable`.
5. Vérifier :

   ```powershell
   Get-Location
   Get-ChildItem
   ```

   `Get-Location` doit afficher le dossier `dist\portable`, et `Get-ChildItem`
   doit lister `PluginBuilderNextGenApp.exe`.

#### Étape 5 — Déployer Qt

1. Indiquer le dossier du kit Qt utilisé pour compiler :

   ```powershell
   $QtDir = "C:\Qt\6.11.1\mingw_64"
   ```

   Remplacer cette valeur par le chemin de **votre** kit Qt. Ce dossier doit
   contenir `bin\windeployqt.exe`.

2. Vérifier que le programme existe :

   ```powershell
   Test-Path "$QtDir\bin\windeployqt.exe"
   ```

   Le résultat doit être `True`. Si c'est `False`, corriger `$QtDir`.

3. Lancer le déploiement :

   ```powershell
   & "$QtDir\bin\windeployqt.exe" `
     --release --compiler-runtime `
     --qmldir "..\..\PluginBuilderNextGen\PluginBuilderNextGenContent" `
     ".\PluginBuilderNextGenApp.exe"
   ```

   - `&` exécute un programme dont le chemin est entre guillemets ;
   - `--release` déploie les DLL Qt Release ;
   - `--compiler-runtime` ajoute les DLL MinGW ;
   - `--qmldir` indique le dossier QML source. Ici, `dist\portable` est deux
     niveaux sous la racine du dépôt, donc `..\..\PluginBuilderNextGen\...` est
     correct ;
   - le dernier argument est l'exécutable à déployer.

4. Attendre la fin. Le dossier `dist\portable` doit maintenant contenir
   `Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Qml.dll`, un dossier `platforms`, un dossier
   `qml`, etc.

#### Étape 6 — Copier la licence et les README

Toujours dans PowerShell, depuis `dist\portable` :

```powershell
Copy-Item ..\..\LICENSE, ..\..\README.md, ..\..\README_FR.md .
```

Pour que les captures des README fonctionnent dans le paquet :

```powershell
New-Item -ItemType Directory -Force .\docs | Out-Null
Copy-Item ..\..\docs\images .\docs -Recurse -Force
```

#### Étape 7 — Tester le paquet

Toujours dans `dist\portable` :

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\PluginBuilderNextGenApp.exe
```

L'application doit s'ouvrir. Si elle démarre alors que Qt n'est pas dans le
`PATH`, le paquet est autonome. Fermer l'application.

#### Étape 8 — Créer le ZIP

Toujours dans `dist\portable` :

```powershell
Compress-Archive -Path * `
  -DestinationPath ..\..\PluginBuilderNextGen-1.0.0-win64.zip
```

Ou : sélectionner tout le contenu de `dist\portable`, clic droit → **Envoyer
vers** → **Dossier compressé**.

#### Étape 9 — Tester sur une autre machine

Copier le ZIP sur une machine sans Qt, l'extraire, puis lancer
`PluginBuilderNextGenApp.exe`. Si l'application démarre, la distribution est
prête.

Le résultat est un dossier et un ZIP portables, pas un installateur signé. La
signature de code et la création d'un installateur sont des étapes séparées.

### 7.2 Helper de packaging automatique

Après le build Release, le helper effectue les étapes 3 à 6 en une commande :

```powershell
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"
```

Il recrée `dist/portable/` et un dossier vide `dist/installer/`, copie
`PluginBuilderNextGenApp.exe`, lance `windeployqt` avec
`--release --compiler-runtime --qmldir`, copie `LICENSE`, `README.md`,
`README_FR.md` et `docs/images/` dans `dist/portable`, et écrit un résumé dans
`dist/README.md`.

Arguments :

- `-ExePath` accepte l'exécutable ou son dossier de build. S'il est omis, le
  script cherche un dossier de build Release sous le dépôt ou son parent.
- `-QtDir` remplace le défaut `C:\Qt\6.11.1\mingw_64`.
- `-Zip` crée aussi `release\PluginBuilderNextGen-<version>-win64.zip` à partir
  du contenu de `dist\portable`.
- `-DistDir` change le nom du dossier de distribution. Défaut : `dist`. La
  structure devient `<nom>\portable` et `<nom>\installer`.

Le script PowerShell est `scripts\make-release.ps1` ; l'enveloppe `.cmd` se
contente de l'appeler avec l'execution policy contournée. Pour lancer le `.ps1`
directement :

```powershell
.\scripts\make-release.ps1 -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe" -Zip
```

La page [Scripts](scripts.md) détaille toutes les options et les erreurs
courantes des deux helpers.

### 7.3 Installateur Inno Setup et signature

Le dépôt contient `installer\PluginBuilderNextGen.iss` : installation pour
l'utilisateur courant, anglais et français, éditeur Mecanes, site `mecanes.fr`,
icône de l'application et page de licence. Avec Inno Setup 6 ou 7 installé,
compiler l'installateur avec :

```powershell
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip
```

Le helper reconstruit `dist/portable` et le ZIP via `make-release.ps1`, vérifie
que `MyAppVersion` dans le `.iss` correspond à `PB_VERSION`, compile
l'installateur, puis copie le setup dans `dist/installer` :

```text
release\PluginBuilderNextGen-<version>-win64-setup.exe
dist\installer\PluginBuilderNextGen-<version>-win64-setup.exe
```

Options :

- `-UseExistingDist` compile depuis le `dist/portable` courant sans relancer
  `windeployqt`.
- `-Iscc "<chemin-vers-ISCC.exe>"` remplace la détection automatique d'Inno
  Setup.
- `-Zip` reconstruit aussi le ZIP portable.

L'installateur reste non signé tant qu'aucun certificat n'est configuré. Pour
une option gratuite sur un projet open source éligible à une licence OSI,
postuler à [SignPath Foundation](https://signpath.org/apply) : le certificat est
délivré à la fondation et la signature s'effectue en CI (GitHub Actions) avec
un HSM. Certum Open Source est un certificat individuel moins cher mais payant
(à partir d'environ 49 EUR par an) ; Azure Trusted Signing est un abonnement
payant. Un certificat auto-signé ne sert qu'aux tests locaux et ne supprime pas
l'avertissement Windows sur l'éditeur inconnu.

### 7.4 Alternative en ligne de commande (CI)

Pour un build reproductible sans Qt Creator :

```powershell
$QtDir    = "<Qt-kit-dir>"        # ex. C:\Qt\6.11.1\mingw_64
$MinGwDir = "<MinGW-toolchain>"   # ex. C:\Qt\Tools\mingw1310_64
$env:PATH = "$MinGwDir\bin;$env:PATH"

cmake -S .\PluginBuilderNextGen -B .\build-release `
      -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH="$QtDir" `
      -DCMAKE_C_COMPILER="$MinGwDir/bin/gcc.exe" `
      -DCMAKE_CXX_COMPILER="$MinGwDir/bin/g++.exe" `
      -DBUILD_PB_TESTS=OFF

cmake --build .\build-release --target PluginBuilderNextGenApp --parallel
New-Item -ItemType Directory -Force .\dist\portable | Out-Null
Copy-Item .\build-release\PluginBuilderNextGenApp.exe .\dist\portable

& "$QtDir\bin\windeployqt.exe" `
  --release --compiler-runtime `
  --qmldir .\PluginBuilderNextGen\PluginBuilderNextGenContent `
  .\dist\portable\PluginBuilderNextGenApp.exe
```

Ce flux produit `dist\portable` comme le flux Qt Creator.

### 7.5 Release GitHub Actions

`.github/workflows/release.yml` automatise la version, le tag, le build, les
tests, le ZIP, l'installateur et la publication de la GitHub Release.

Quand un push sur `main` modifie `PluginBuilderNextGen/CMakeLists.txt` ou
`installer/PluginBuilderNextGen.iss`, le workflow s'exécute :

1. Lecture de `PB_VERSION`.
2. Vérification que `MyAppVersion` correspond.
3. Si la release `v<version>` existe déjà, le workflow s'arrête sans reconstruire.
4. Sinon, installation de Qt 6.8.3 MinGW (la version minimale supportée) et
   Inno Setup.
5. Build Release et tests CTest.
6. Création du ZIP portable et de l'installateur.
7. Création et push du tag `v<version>` seulement si le build et les tests réussissent.
8. Publication de la GitHub Release avec le ZIP, l'installateur, les fichiers de
   notes obligatoires pour cette version et les notes EN/FR.

Chaque release doit avoir deux fichiers de notes de version :

```text
.github\release-notes\<version>.en.md
.github\release-notes\<version>.fr.md
```

Le fichier français est la traduction du fichier anglais. Chaque fichier peut
contenir plusieurs sections, par exemple `### Nouveautés`,
`### Modifications et améliorations` et `### Corrections et fiabilité`. Le
workflow échoue avant le build si l'un des deux fichiers manque ou est vide.

Pour publier une nouvelle version, créer d'abord les deux fichiers de notes pour
cette version, puis :

```powershell
.\scripts\bump-version.ps1 -Version 1.0.1

git add PluginBuilderNextGen/CMakeLists.txt installer/PluginBuilderNextGen.iss README.md README_FR.md docs/en/build-and-test.md docs/fr/build-and-test.md .github/release-notes/1.0.1.en.md .github/release-notes/1.0.1.fr.md
git commit -m "chore(release): prepare version 1.0.1"
git push origin main
```

Le workflow fait le reste, sans clic dans GitHub. Remplacer `1.0.1` par la
version à publier.

Pour la version courante `1.0.0`, pousser le tag `v1.0.0` ou lancer le workflow
manuellement avec une version vide, puisque les fichiers de version contiennent
déjà `1.0.0`.

Autres déclencheurs :

- **Push sur `main` modifiant les fichiers de version :** flux automatique
  décrit ci-dessus.
- **Push de tag :** pousser un tag `vX.Y.Z` dont le commit contient déjà les
  `PB_VERSION` et `MyAppVersion` correspondants recompile et publie ou met à
  jour la release.
- **Manuel :** ouvrir **Actions → Release → Run workflow**. Laisser la version
  vide pour utiliser le `PB_VERSION` courant, ou saisir `X.Y.Z` pour mettre à
  jour et committer d'abord les fichiers de version sur `main`. La case
  pré-release est optionnelle.

Le job s'exécute sur `windows-latest`, installe Qt 6.8.3 MinGW et Inno Setup,
compile en Release, lance les suites CTest, appelle
`scripts/make-installer.ps1 -Zip`, puis publie une GitHub Release avec :

```text
PluginBuilderNextGen-<version>-win64.zip
PluginBuilderNextGen-<version>-win64-setup.exe
```

La description de la release vient de `.github/release-notes-template.md` et
des fichiers de notes obligatoires `.github/release-notes/<version>.en.md` et
`.github/release-notes/<version>.fr.md` : une
courte section en anglais suivie de sa traduction française. Le workflow a
besoin de la permission `contents: write` ; le déclenchement manuel pousse le
commit de version et le tag sur `main`. Les binaires restent non signés tant
qu'un fournisseur de signature comme SignPath Foundation n'est pas configuré
séparément.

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
