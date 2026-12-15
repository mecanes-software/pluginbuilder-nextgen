# Plugin Builder Next Gen

![Qt](https://img.shields.io/badge/Qt-6.8%2B-green.svg) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg) ![License](https://img.shields.io/badge/License-MIT-yellow.svg)

> Compilez, packagez et exportez vos plugins Unreal Engine pour [FAB](https://www.fab.com/sellers/Mecanes) — plusieurs à la fois, depuis un seul écran.

🇬🇧 [English version](README.md)

---

## Sommaire

- [Ce que fait l'outil](#ce-que-fait-loutil)
- [Captures d'écran](#captures-décran)
- [Compiler plusieurs plugins à la fois](#compiler-plusieurs-plugins-à-la-fois)
- [Prérequis](#prérequis)
- [Compilation depuis les sources](#compilation-depuis-les-sources)
- [Lancer les tests](#lancer-les-tests)
- [Déroulement d'un build](#déroulement-dun-build)
- [Structure du projet](#structure-du-projet)
- [Traductions](#traductions)
- [Licence](#licence)
- [Contact](#contact)

---

## Ce que fait l'outil

Vous lui indiquez un fichier `.uplugin`, cochez les versions d'engine et les
plateformes visées, et il produit un package distribuable pour chaque version —
nettoyé, zippé et nommé comme FAB l'attend.

| | |
|---|---|
| **Builds parallèles** | Plusieurs plugins compilent côte à côte au lieu de s'enchaîner. |
| **File de jobs** | Ajoutez des jobs, ordonnez-les par priorité, lancez-les tous ou un par un. |
| **Journaux par job** | Chaque build a son journal, filtré par job, avec les sévérités extraites de la sortie UAT. |
| **Annulation individuelle** | Arrêtez un build sans toucher aux autres. |
| **Détection des engines** | Les versions d'Unreal Engine installées sont trouvées au premier lancement ; toute version peut être ajoutée à la main. |
| **Packaging FAB** | Supprime `Intermediate/` et `Binaries/`, archive le package et le nomme `Plugin_UE5.4_v1.0.zip`. |
| **Validation préalable** | Le `.uplugin` est vérifié avant le lancement : une faute de frappe coûte une seconde au lieu de dix minutes. |
| **Reprise après plantage** | Un build interrompu revient en file d'attente, prêt à être relancé. |

---

## Captures d'écran

![Écran principal avec un job en file sélectionné](docs/images/main-screen.png)

**Settings — Unreal Engine**

![Réglages Unreal Engine](docs/images/settings-unreal-engine.png)

**Settings — Build**

![Réglages Build](docs/images/settings-build.png)

---

## Compiler plusieurs plugins à la fois

C'est ce qui change le plus par rapport à la génération précédente.

Un **job**, c'est un plugin. Une **tâche**, c'est ce plugin compilé pour une
version d'engine, avec toutes les plateformes sélectionnées packagées ensemble
dans un seul appel UAT — plus rapide qu'un appel par plateforme, et c'est aussi
la structure que FAB attend.

Un job visant UE 5.4 et 5.5, sur Win64 et Android, devient donc deux tâches :

```
EOSAuth · UE 5.4 · Win64+Android
EOSAuth · UE 5.5 · Win64+Android
```

Un emplacement tient un **plugin**, pas une tâche. Chaque agent prend un
plugin, en construit les versions d'engine dans l'ordre de la file, et ne prend
le plugin suivant qu'une fois le sien terminé :

```
agent 1      EOSAuth 5.4  ██████  →  EOSAuth 5.5  ██████  →  EOSAuth 5.6  ███
en attente   ASA 5.4, ASA 5.5, ASA 5.6
```

**Le nombre d'agents vaut 1 par défaut**, parce que sur un seul compte Windows
construire deux plugins à la fois ne rapporte rien. Les deux moitiés de cette
affirmation ont été mesurées sur une vraie file de deux plugins :

- *Même version d'engine.* AutomationTool se protège par un mutex dérivé du
  chemin de son propre `AutomationTool.dll`. Nous passons `-WaitForUATMutex` :
  la seconde exécution **attend** au lieu de s'interrompre — 2 min 15 s
  d'attente pendant que son emplacement ne faisait rien, pour un temps total
  identique à une simple mise en file.
- *Versions d'engine différentes.* Là, les builds tournent réellement côte à
  côte — et se disputent l'assembly de règles d'UnrealBuildTool. Pour un engine
  installé, elle est compilée dans
  `%LOCALAPPDATA%\UnrealEngine\Intermediate\Build\BuildRules`, un chemin qui
  ne porte ni la version de l'engine ni d'identifiant de build : tous les builds
  simultanés du compte le partagent. Cinq tâches y sont mortes en une seule
  passe ; quatre ont été rattrapées par un rejeu, pas la cinquième.

Augmenter la limite coûte donc de la fiabilité sans faire gagner de temps. Elle
reste réglable, pour les machines où ce constat ne s'applique pas.

Un build qui perd cette course est rejoué plutôt que rapporté comme cassé :
l'échec est reconnu à son message et la tâche est relancée, jusqu'à trois
tentatives. `-WaitForUATMutex` fait par ailleurs qu'un build lancé hors de
cette application — depuis l'éditeur, par exemple — fait patienter le nôtre au
lieu de le faire échouer.

Un job n'est marqué **terminé** que lorsque *toutes* ses tâches le sont. Si UE
5.4 compile et UE 5.5 échoue, le job est signalé *partiellement en échec* —
parce que ni « terminé » ni « échoué » ne serait honnête.

Annuler un job arrête ses tâches, retire celles en attente, et laisse tous les
autres builds tourner. Un build annulé est rapporté comme **annulé**, jamais
comme en échec : vous distinguez « je l'ai arrêté » de « c'est cassé ».

---

## Prérequis

| Outil | Version |
|---|---|
| Qt | 6.8 ou plus récent |
| CMake | 3.21.1+ |
| Compilateur | C++17 — MSVC 2022 et MinGW 13 sont tous deux testés |
| Unreal Engine | Toute version disposant de `Engine/Build/BatchFiles/RunUAT.bat` |

Windows 10 (1803) ou plus récent pour l'archivage, qui s'appuie sur le support
ZIP déjà présent dans le système. Aucune bibliothèque tierce, pas de Python,
rien à livrer à côté de l'exécutable.

---

## Compilation depuis les sources

```bash
git clone --recurse-submodules https://github.com/Mecanes-Org/pluginBuilder-nextgen.git
cd pluginBuilder-nextgen
```

Si vous avez déjà cloné sans l'option :

```bash
git submodule update --init
```

Puis configurez et compilez :

```bash
cmake -S PluginBuilderNextGen -B build -G Ninja -DCMAKE_PREFIX_PATH=/chemin/vers/Qt/6.11.1/mingw_64
cmake --build build
```

> **Note Windows.** Compilez dans un chemin court, du type `<short-build-path>`. Un
> répertoire de build profond pousse les chemins des fichiers générés au-delà
> de la limite de 260 caractères, et MSVC échoue avec
> `C1041: cannot open program database` — une erreur qui ressemble à un
> problème de code sans en être un.

---

## Construire une release Windows portable

### Depuis Qt Creator (recommandé)

Cette méthode part du principe que Qt Creator compile déjà le projet.

#### 1. Compiler en Release

1. Ouvrir `PluginBuilderNextGen/CMakeLists.txt` dans Qt Creator.
2. En bas à gauche, cliquer sur le kit sélectionné et choisir un kit **Release**
   (par exemple `Desktop Qt 6.11.1 MinGW 64-bit`). Ne pas rester en Debug.
3. Cliquer sur le marteau **Build** et attendre la fin de la compilation.

#### 2. Trouver l'exécutable

1. Ouvrir le panneau **Compile Output** dans Qt Creator.
2. Repérer le dossier de build affiché au début de la compilation. Il ressemble
   à `build-PluginBuilderNextGenApp-Desktop_Qt_6_11_1_MinGW_64_bit-Release`.
3. Ouvrir ce dossier dans l'Explorateur Windows.
4. Chercher `PluginBuilderNextGenApp.exe` :
   - avec MinGW ou Ninja, il est généralement à la racine du dossier ;
   - avec MSVC, il peut être dans un sous-dossier `Release\`.
5. Ne copier **que l'exécutable**, pas tout le dossier de build.

#### 3. Créer `dist` et copier l'exécutable

1. À la racine du dépôt (le dossier qui contient `README.md`), créer un dossier
   vide nommé `dist`.
2. Copier `PluginBuilderNextGenApp.exe` dans `dist`.
3. Vérifier que le chemin est bien `dist\PluginBuilderNextGenApp.exe`.

#### 4. Ouvrir PowerShell dans `dist`

1. Ouvrir le dossier `dist` dans l'Explorateur Windows.
2. Cliquer dans la **barre d'adresse** (celle qui affiche le chemin, pas la barre
   de recherche).
3. Effacer le chemin, taper `powershell`, puis appuyer sur **Entrée**.
4. Une fenêtre PowerShell s'ouvre, déjà positionnée dans `dist`.
5. Vérifier :

   ```powershell
   Get-Location
   Get-ChildItem
   ```

   `Get-Location` doit afficher le dossier `dist`, et `Get-ChildItem` doit
   lister `PluginBuilderNextGenApp.exe`.

#### 5. Déployer Qt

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
     --qmldir "..\PluginBuilderNextGen\PluginBuilderNextGenContent" `
     ".\PluginBuilderNextGenApp.exe"
   ```

   `--qmldir` indique le dossier QML source ; ici, on suppose que `dist` est à
   la racine du dépôt. `--compiler-runtime` ajoute les DLL MinGW.

4. Attendre la fin. Le dossier `dist` doit maintenant contenir `Qt6Core.dll`,
   `Qt6Gui.dll`, `Qt6Qml.dll`, un dossier `platforms`, un dossier `qml`, etc.

#### 6. Copier la licence et les README

Toujours dans PowerShell, depuis `dist` :

```powershell
Copy-Item ..\LICENSE, ..\README.md, ..\README_FR.md .
```

#### 7. Tester le paquet

Toujours dans `dist` :

```powershell
$env:PATH = "C:\Windows\System32;C:\Windows"
.\PluginBuilderNextGenApp.exe
```

L'application doit s'ouvrir. Si elle démarre alors que Qt n'est pas dans le
`PATH`, le paquet est autonome.

#### 8. Créer le ZIP

Toujours dans `dist` :

```powershell
Compress-Archive -Path * `
  -DestinationPath ..\PluginBuilderNextGen-0.3.0-win64.zip
```

Le résultat est un dossier et un ZIP portables, pas un installateur signé.

La même procédure, plus détaillée, avec l'alternative en ligne de commande pour
la CI, est dans [docs/fr/build-and-test.md](docs/fr/build-and-test.md).

---

## Lancer les tests

```bash
ctest --test-dir build --output-on-failure
```

Onze suites, 188 fonctions de test, environ quatre secondes. Elles ne demandent
ni réseau ni installation d'Unreal Engine : les tests de l'ordonnanceur pilotent
un runner factice qui se termine sur un timer au lieu de lancer UAT, ce qui est
précisément ce qui rend le parallélisme et l'annulation vérifiables.

| Suite | Couvre |
|---|---|
| `tst_taskscheduler` | Limites de parallélisme, ordre de priorité, annulation par job |
| `tst_jobexecution` | Agrégation des résultats de tâches en statut de job |
| `tst_uatcommandbuilder` | La ligne de commande UAT générée, figée par des tests golden |
| `tst_outputparser` | Progression et sévérité extraites de la sortie UAT |
| `tst_archiver` | Aller-retour compression/relecture réel, sur de vrais fichiers |
| `tst_unrealregistry` | Découverte, tri et persistance des engines |
| `tst_logmodel` | Contrat du modèle de journal, plafonnement et filtrage |
| `tst_joblogwriter` | Journaux par job, plafonnement, sûreté des chemins |
| `tst_diagnosticmodel` | Diagnostics compilateur, filtrage par job |
| `tst_platformsupport` | Règles de plateforme hôte et rejet préalable |
| `tst_updatechecker` | Ordre des versions |

---

## Déroulement d'un build

```
Job  ──►  planTasks()  ──►  une BuildTask par version d'engine
                                    │
                            TaskScheduler (N à la fois)
                                    │
                            ProcessTaskRunner
                                    ├── RunUAT.bat BuildPlugin …
                                    ├── sortie analysée → progression + journal
                                    └── PostBuildPipeline
                                            ├── suppression de Intermediate/
                                            ├── suppression de Binaries/
                                            └── archivage, puis retrait du dossier
```

Le dossier du package n'est supprimé qu'une fois son archive écrite : une
compression ratée ne peut donc jamais vous coûter un build réussi.

---

## Structure du projet

```
PluginBuilderNextGen/
├─ App/
│  ├─ core/                 PbCore — logique métier, Qt Core uniquement
│  │   ├─ model/            types job et tâche, agrégation des statuts
│  │   ├─ exec/             ordonnanceur, runner, commande UAT, analyse de sortie
│  │   ├─ config/           registre et détection des Unreal Engine
│  │   └─ post/             pipeline de packaging et archivage
│  └─ *.cpp                 adaptateurs pour le QML (modèles, contrôleurs)
├─ PluginBuilderNextGenContent/   QML — interface utilisateur uniquement
├─ tests/                   suites Qt Test
└─ i18n/                    traductions
libs/QApi/                  bibliothèque HTTP (submodule), pour la vérification de mise à jour
```

`PbCore` ne dépend volontairement que de Qt Core — ni Quick, ni Widgets, ni
QML. C'est ce qui permet aux tests de le lier directement et d'exercer
l'ordonnanceur sans jamais démarrer d'interface graphique.

---

## Traductions

L'interface est écrite en anglais ; le français est fourni en traduction.

Pour rafraîchir le catalogue après avoir modifié des textes d'interface :

```bash
cmake --build build --target update_translations
```

Éditez ensuite `i18n/PluginBuilderNextGen_fr_FR.ts` avec Qt Linguist. Les
entrées non traduites retombent sur l'anglais plutôt que d'afficher un vide.

---

## Licence

MIT — voir [LICENSE](LICENSE).

---

## Contact

- FAB — [fab.com/sellers/Mecanes](https://www.fab.com/sellers/Mecanes)
- Discord — [rejoindre le serveur](https://discord.com/invite/xb78rVQ7F2)
