# Scripts de release et d'installateur

Le dossier `scripts/` contient deux helpers :

| Script | Rôle |
|---|---|
| `make-release.ps1` / `make-release.cmd` | Crée `dist/portable`, réserve `dist/installer` et optionnellement le ZIP de release |
| `make-installer.ps1` / `make-installer.cmd` | Reconstruit `dist/portable` et compile l'installateur Inno Setup dans `dist/installer` |
| `bump-version.ps1` | Met à jour `PB_VERSION`, `MyAppVersion` et les exemples versionnés de la documentation ; utilisé par la release GitHub Actions |

Les fichiers `.cmd` sont de fines enveloppes autour des fichiers `.ps1`. Ils
appellent PowerShell avec l'execution policy contournée et mettent en pause à la
fin uniquement lorsqu'ils sont lancés sans argument, ce qui est pratique par
double-clic. Ils ne poussent, ne téléversent et ne signent rien.

## Prérequis communs

1. Compiler un kit **Release** dans Qt Creator.
2. Connaître le dossier du kit Qt, par exemple `C:\Qt\6.11.1\mingw_64`. Il doit
   contenir `bin\windeployqt.exe`.
3. Pour l'installateur, installer **Inno Setup 6 ou 7**.
4. Lancer les commandes depuis la racine du dépôt ou via les enveloppes `.cmd`.
   Les chemins peuvent être relatifs à la racine du dépôt ou absolus.

## `make-release`

### Ce qu'il fait

1. Valide le kit Qt et localise `bin\windeployqt.exe`.
2. Résout l'exécutable Release. Si `-ExePath` est omis, il cherche dans le dépôt
   et son dossier parent les dossiers de build Release contenant
   `PluginBuilderNextGenApp.exe`, puis garde le plus récemment modifié.
3. Supprime le `dist/` précédent et recrée `dist/portable` et `dist/installer`.
4. Copie uniquement l'exécutable dans `dist\portable\PluginBuilderNextGenApp.exe`.
5. Lance `windeployqt` depuis `dist\portable` avec :
   - `--release`
   - `--compiler-runtime`
   - `--qmldir <depot>\PluginBuilderNextGen\PluginBuilderNextGenContent`
6. Copie `LICENSE`, `README.md`, `README_FR.md` et `docs/images/` dans
   `dist\portable`. Les images permettent aux captures des README de fonctionner
   dans le paquet.
7. Écrit `dist\README.md` indiquant l'exécutable portable et le chemin attendu
   de l'installateur.
8. Avec `-Zip`, lit `PB_VERSION` dans
   `PluginBuilderNextGen\CMakeLists.txt` et crée
   `release\PluginBuilderNextGen-<version>-win64.zip` à partir du contenu de
   `dist\portable`, pour que l'exécutable reste à la racine du ZIP.

### Paramètres

| Paramètre | Défaut | Effet |
|---|---|---|
| `-ExePath` | auto-détection | Chemin de `PluginBuilderNextGenApp.exe` ou de son dossier de build Release |
| `-QtDir` | `C:\Qt\6.11.1\mingw_64` | Kit Qt contenant `bin\windeployqt.exe` |
| `-DistDir` | `dist` | Nom du dossier de distribution ; crée `<nom>\portable` et `<nom>\installer` |
| `-Zip` | désactivé | Crée aussi le ZIP versionné dans `release/` |

### Exemples

```powershell
# Indiquer explicitement l'exécutable Release
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"

# Indiquer le dossier de build et créer aussi le ZIP
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>" -Zip

# Laisser le script trouver un build Release dans le dépôt ou son parent
.\scripts\make-release.cmd

# Utiliser un autre kit Qt et un dossier de distribution personnalisé
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>" -QtDir "<Qt-kit-dir>" -DistDir "dist-test"

# PowerShell directement
.\scripts\make-release.ps1 -ExePath "<Qt-Creator-build-dir>" -Zip
```

### Sortie

```text
dist\
  README.md
  portable\
    PluginBuilderNextGenApp.exe
    Qt6*.dll
    platforms\
    qml\
    ...
    LICENSE
    README.md
    README_FR.md
    docs\images\
  installer\
    PluginBuilderNextGen-<version>-win64-setup.exe   (après make-installer)

release\PluginBuilderNextGen-<version>-win64.zip   (avec -Zip)
```

## `make-installer`

### Ce qu'il fait

1. Localise `ISCC.exe` d'Inno Setup 6 ou 7. Il vérifie `PATH`, les entrées de
   désinstallation du registre, les emplacements standards de `Program Files` et
   `LocalAppData`.
2. Sauf si `-UseExistingDist` est passé, lance d'abord `make-release.ps1` pour
   que `dist/portable` et éventuellement le ZIP soient à jour.
3. Vérifie que `PB_VERSION` dans `PluginBuilderNextGen\CMakeLists.txt` correspond
   à `MyAppVersion` dans `installer\PluginBuilderNextGen.iss`. Un écart arrête la
   compilation avec un message clair.
4. Compile `installer\PluginBuilderNextGen.iss` avec Inno Setup. L'installateur
   lit ses fichiers dans `dist\portable`.
5. Copie le setup de `release\` vers `dist\installer\` et le vérifie.

### Paramètres

| Paramètre | Défaut | Effet |
|---|---|---|
| `-ExePath` | auto-détection | Transmis à `make-release.ps1` |
| `-QtDir` | `C:\Qt\6.11.1\mingw_64` | Transmis à `make-release.ps1` |
| `-Iscc` | auto-détection | Chemin explicite de `ISCC.exe` |
| `-UseExistingDist` | désactivé | Ignore `make-release.ps1` et utilise le `dist/portable` courant |
| `-Zip` | désactivé | Crée aussi le ZIP portable via `make-release.ps1` |

### Exemples

```powershell
# Reconstruire dist\portable, créer le ZIP et compiler l'installateur
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip

# Compiler uniquement l'installateur depuis un dist\portable existant
.\scripts\make-installer.cmd -UseExistingDist

# Utiliser une installation Inno Setup non standard
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Iscc "D:\Tools\Inno Setup 7\ISCC.exe"

# PowerShell directement
.\scripts\make-installer.ps1 -ExePath "<Qt-Creator-build-dir>" -Zip
```

### Sortie

```text
release\PluginBuilderNextGen-<version>-win64-setup.exe
dist\installer\PluginBuilderNextGen-<version>-win64-setup.exe
```

## `bump-version` et GitHub Actions

`bump-version.ps1` met à jour :

- `PB_VERSION` dans `PluginBuilderNextGen\CMakeLists.txt` ;
- `MyAppVersion` dans `installer\PluginBuilderNextGen.iss` ;
- les noms de fichiers de release dans `README.md`, `README_FR.md`,
  `docs/en/build-and-test.md` et `docs/fr/build-and-test.md`.

Il modifie uniquement les fichiers. Il ne committe, ne tague et ne pousse rien.

```powershell
.\scripts\bump-version.ps1 -Version 1.0.1
```

Quand un commit sur `main` modifie `PluginBuilderNextGen\CMakeLists.txt` ou
`installer\PluginBuilderNextGen.iss`, `.github/workflows/release.yml` lit
`PB_VERSION`, vérifie `MyAppVersion`, compile en Release, lance les tests, crée
le tag `vX.Y.Z` et publie la GitHub Release. Si la release existe déjà, il
ignore le build. Préparer une nouvelle version en local avec
`bump-version.ps1`, committer et pousser `main`.

Le workflow peut aussi être lancé manuellement via **Actions → Release → Run
workflow**. Laisser la version vide pour utiliser le `PB_VERSION` courant, ou
saisir une nouvelle version pour que le workflow mette à jour et committe
d'abord les fichiers de version. Pousser un tag `vX.Y.Z` lance les mêmes étapes.

Chaque release exige deux fichiers de notes de version :

```text
.github\release-notes\<version>.en.md
.github\release-notes\<version>.fr.md
```

Le fichier anglais contient les sections de cette version, par exemple
`### Nouveautés`, `### Modifications et améliorations` et
`### Corrections et fiabilité` ; le fichier français est sa traduction.
`.github/release-notes-template.md` les insère dans les sections téléchargements,
prérequis et remarques. Le workflow échoue avant le build si l'un des deux
fichiers manque ou est vide.

Le déroulement numéroté et les commandes exactes pour publier une nouvelle
version sont dans [Build & tests §7.5](build-and-test.md#75-release-github-actions).

## Script d'installation

`installer\PluginBuilderNextGen.iss` configure :

- installation pour l'utilisateur courant sans UAC (`PrivilegesRequired=lowest`) ;
- installation sous `%LOCALAPPDATA%\Programs\Plugin Builder Next Gen` ;
- langues anglaise et française, avec textes de raccourci et de lancement
  localisés ;
- éditeur `Mecanes`, site `https://mecanes.fr`, lien vers les releases GitHub ;
- icône de l'application et page de licence ;
- raccourci dans le menu Démarrer et raccourci Bureau optionnel ;
- `AppId` stable, désinstalleur et lancement après installation optionnel.

Ses fichiers sources viennent de `dist\portable`. Pour installer pour tous les
utilisateurs dans `Program Files`, modifier :

```ini
PrivilegesRequired=admin
DefaultDirName={autopf}\{#MyAppName}
```

Puis recompiler l'installateur.

## Signature

Les scripts produisent un exécutable et un installateur non signés par défaut.
Pour une option gratuite sur un projet open source éligible à une licence OSI,
postuler à [SignPath Foundation](https://signpath.org/apply). Le certificat est
délivré à la fondation et la signature s'effectue en CI avec un HSM. Certum Open
Source est un certificat individuel payant (à partir d'environ 49 EUR par an) ;
Azure Trusted Signing est un abonnement payant ; un certificat auto-signé ne
sert qu'aux tests locaux.

## Erreurs courantes

| Message | Correction |
|---|---|
| `windeployqt.exe not found under ...` | Passer `-QtDir "<Qt-kit-dir>"` ou corriger le défaut |
| `No Release build found` | Passer `-ExePath "<Qt-Creator-build-dir>"` |
| `Expected PluginBuilderNextGenApp.exe` | Pointer `-ExePath` vers `PluginBuilderNextGenApp.exe` ou son dossier |
| `ISCC.exe not found` | Installer Inno Setup 6/7 ou passer `-Iscc "<chemin-vers-ISCC.exe>"` |
| `Version mismatch` | Mettre `MyAppVersion` dans `installer\PluginBuilderNextGen.iss` à jour avec `PB_VERSION` |
| `dist\portable\PluginBuilderNextGenApp.exe is missing` | Lancer `make-release.cmd` d'abord ou retirer `-UseExistingDist` |
