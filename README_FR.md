# Plugin Builder Next Gen

![Qt](https://img.shields.io/badge/Qt-6.8%2B-green.svg) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg) ![License](https://img.shields.io/badge/License-MIT-yellow.svg)

> Compilez, packagez et exportez vos plugins Unreal Engine pour [FAB](https://www.fab.com/sellers/Mecanes) — plusieurs à la fois, depuis un seul écran.

🇬🇧 [English version](README.md)

---

## Sommaire

- [Ce que fait l'outil](#ce-que-fait-loutil)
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

L'ordonnanceur exécute jusqu'à *N* tâches simultanément (2 par défaut,
réglable jusqu'à 8). Dès qu'une se termine, la tâche suivante prend
l'emplacement libéré :

```
emplacement 1   EOSAuth 5.4  ████████████░░░░  →  EOSAuth 5.6  ████░░░░░░░░
emplacement 2   ASA 5.5      ██████████████░░  →  ASA 5.6      ██░░░░░░░░░░
en attente      EOSAuth 5.6, ASA 5.6
```

**Un seul build à la fois par version d'engine.** AutomationTool se protège par
un mutex dérivé du chemin de son propre `AutomationTool.dll` : deux exécutions
d'UAT lancées depuis la *même* installation entrent en collision, et la seconde
s'interrompt sur « A conflicting instance of AutomationTool is already
running ». Ce mutex est par installation, pas global — c'est précisément
pourquoi des builds sur des versions d'engine *différentes* tournent réellement
côte à côte.

L'ordonnanceur applique cette règle : une tâche dont l'engine est occupé est
enjambée plutôt que de bloquer la file, si bien qu'un job sur une autre version
démarre immédiatement. UAT reçoit également `-WaitForUATMutex`, de sorte qu'un
build lancé hors de cette application — depuis l'éditeur, par exemple — le fait
attendre au lieu d'échouer.

Deux builds par défaut, et c'est délibéré : UAT sature déjà plusieurs cœurs, et
au-delà de deux ou trois builds simultanés le gain s'effondre sous la
contention disque et mémoire.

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

> **Note Windows.** Compilez dans un chemin court, du type `C:\pbng-build`. Un
> répertoire de build profond pousse les chemins des fichiers générés au-delà
> de la limite de 260 caractères, et MSVC échoue avec
> `C1041: cannot open program database` — une erreur qui ressemble à un
> problème de code sans en être un.

---

## Lancer les tests

```bash
ctest --test-dir build --output-on-failure
```

Dix suites, environ 160 cas, à peu près deux secondes. Elles ne demandent ni
réseau ni installation d'Unreal Engine : les tests de l'ordonnanceur pilotent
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
