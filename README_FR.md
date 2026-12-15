# Plugin Builder Next Gen

![Qt](https://img.shields.io/badge/Qt-6.8%2B-green.svg) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg) ![License](https://img.shields.io/badge/License-MIT-yellow.svg)

> Compilez, packagez et exportez vos plugins Unreal Engine pour [FAB](https://www.fab.com/sellers/Mecanes). Plusieurs à la fois, depuis un seul écran.

🇬🇧 [English version](README.md)

---

## Ce que fait l'outil

Indiquez un fichier `.uplugin`, choisissez les versions d'Unreal Engine et les
plateformes, et obtenez un package propre et nommé pour chaque version d'Engine,
prêt pour FAB.

- **File de jobs** : plusieurs plugins, ordre par priorité, lancement de tout ou
  d'un seul job.
- **Une tâche par version d'Engine** : toutes les plateformes sélectionnées
  passent dans un seul appel UAT.
- **Registre des engines** : les installations sont détectées automatiquement
  (validé jusqu'à UE 5.8) ; toute version peut être ajoutée à la main.
- **Journaux et diagnostics** : un fichier de journal par job et une vue filtrée
  des erreurs de compilation.
- **Validation avant build** : le descripteur `.uplugin` est vérifié avant le
  lancement d'UAT.
- **Packaging FAB** : suppression de `Intermediate/` et `Binaries/`, création du
  ZIP, suppression du dossier de staging uniquement si l'archivage a réussi.
- **Reprise après arrêt brutal** : un job resté en `building` repasse en
  `queued` au démarrage suivant.
- **Builds parallèles** : l'ordonnanceur gère plusieurs plugins à la fois.
  L'interface en garde actuellement un à la fois ; voir la documentation
  d'architecture.

## Captures d'écran

![Écran principal avec un job en file sélectionné](docs/images/main-screen.png)

| Settings / Unreal Engine | Settings / Build |
|---|---|
| ![Réglages Unreal Engine](docs/images/settings-unreal-engine.png) | ![Réglages Build](docs/images/settings-build.png) |

## Prérequis

| Outil | Version |
|---|---|
| Qt | 6.8 ou plus récent (référence : 6.11.1 MinGW 64 bits) |
| CMake | 3.21.1+ |
| Compilateur | C++17 (kit de référence : MinGW GCC 13.1) |
| Unreal Engine | Toute version avec `Engine/Build/BatchFiles/RunUAT.bat` |
| OS | Windows 10 1803+ / Windows 11 x64 |

Pas de Python ni d'archiveur externe : la prise en charge ZIP vient du système.
Linux et macOS ne sont pas validés pour la distribution binaire.

## Compilation

```bash
git clone --recurse-submodules https://github.com/Mecanes-Org/pluginBuilder-nextgen.git
cd pluginBuilder-nextgen

# uniquement si vous avez cloné sans --recurse-submodules
git submodule update --init

cmake -S PluginBuilderNextGen -B build -G Ninja -DCMAKE_PREFIX_PATH=/chemin/vers/Qt/6.11.1/mingw_64
cmake --build build
```

Sous Windows, utilisez un chemin de build court : des chemins trop profonds
peuvent dépasser la limite de 260 caractères et casser les fichiers générés.

### Release Windows portable

Créez un kit **Release** dans Qt Creator, puis lancez le helper depuis la racine
du dépôt :

```powershell
.\scripts\make-release.cmd -ExePath "<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe"
```

Il recrée `dist/portable/` et `dist/installer/`, copie l'exécutable dans
`dist/portable/`, lance `windeployqt`, puis copie la licence, les README et
`docs/images`. Ajoutez `-Zip` pour créer aussi
`release\PluginBuilderNextGen-1.0.0-win64.zip` à partir de `dist/portable/`.
Utilisez `-QtDir "<Qt-kit-dir>"` si Qt n'est pas à l'emplacement par défaut.

Pour compiler aussi l'installateur Inno Setup, avec Inno Setup 6 ou 7 installé :

```powershell
.\scripts\make-installer.cmd -ExePath "<Qt-Creator-build-dir>" -Zip
```

Cela produit `release\PluginBuilderNextGen-1.0.0-win64-setup.exe` et le copie
dans `dist\installer\PluginBuilderNextGen-1.0.0-win64-setup.exe` en plus du ZIP.
L'installateur reste non signé tant que la signature n'est pas configurée ; une
signature gratuite pour les projets open source éligibles est proposée par
SignPath Foundation (voir [docs/fr/build-and-test.md](docs/fr/build-and-test.md)).

Les étapes manuelles équivalentes sont dans
[docs/fr/build-and-test.md](docs/fr/build-and-test.md). La référence complète
des scripts, avec chaque paramètre et les erreurs courantes, est dans
[docs/fr/scripts.md](docs/fr/scripts.md).

GitHub Actions gère toute la release. Pousser sur `main` un commit qui modifie
`PB_VERSION` et `MyAppVersion` (par exemple avec
`scripts/bump-version.ps1 -Version X.Y.Z`) lance les tests, construit le ZIP et
l'installateur, crée le tag `vX.Y.Z` et publie la release avec les notes
bilingues. Pousser un tag `vX.Y.Z` ou utiliser **Actions → Release → Run
workflow** reste également possible.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

11 suites, 188 fonctions de test, sans réseau ni installation d'Unreal Engine.
Le détail des suites est dans
[docs/fr/build-and-test.md](docs/fr/build-and-test.md).

## Architecture

```text
Job (plugin)
 └─ une BuildTask par version d'Engine
      └─ TaskScheduler → ProcessTaskRunner → RunUAT.bat BuildPlugin
                             └─ PostBuildPipeline (nettoyage, archive, vérification)
```

`PbCore` (`App/core/`) dépend uniquement de Qt Core. Le QML et les adaptateurs
vivent en dehors. Voir [docs/fr/architecture.md](docs/fr/architecture.md) pour
le modèle complet.

## Structure du projet

```text
PluginBuilderNextGen/
├─ App/
│  ├─ core/                 PbCore : model, exec, config, io, post (Qt Core uniquement)
│  └─ *.cpp                 adaptateurs pour le QML
├─ PluginBuilderNextGen/    module singleton QML
├─ PluginBuilderNextGenContent/  écrans et composants QML
├─ tests/                   suites Qt Test
└─ i18n/                    traductions
libs/QApi/                  sous-module HTTP pour la vérification de mise à jour
```

## Documentation

- **English:** [docs/en/README.md](docs/en/README.md)
- **Français :** [docs/fr/README.md](docs/fr/README.md)

## Traductions

L'interface est écrite en anglais ; le français est fourni en traduction. Pour
rafraîchir le catalogue après modification des textes :

```bash
cmake --build build --target update_translations
```

Éditez ensuite `i18n/PluginBuilderNextGen_fr_FR.ts` avec Qt Linguist.

## Licence

MIT. Voir [LICENSE](LICENSE).

## Contact

- FAB : [fab.com/sellers/Mecanes](https://www.fab.com/sellers/Mecanes)
- Discord : [rejoindre le serveur](https://discord.com/invite/xb78rVQ7F2)
