# Documentation développeur (français)

Cette documentation explique **ce que fait** Plugin Builder Next Gen,
**comment** le code est organisé et **pourquoi** les principales décisions
techniques ont été prises.

## À qui s'adresse-t-elle ?

- aux contributeurs qui veulent corriger un bug ou ajouter une fonctionnalité ;
- aux mainteneurs qui doivent comprendre l'ordonnancement et le pipeline de
  packaging ;
- aux relecteurs qui vérifient la sécurité et la persistance ;
- aux utilisateurs avancés qui veulent scripter ou diagnostiquer un build.

## Ordre de lecture

1. [Architecture](architecture.md) : couches, modèle job/tâche, ordonnancement,
   flux de données.
2. [Backend](backend.md) : classes PbCore, adaptateurs QML, persistance, logs.
3. [Interface QML](ui.md) : écrans, composants, thème, bindings et dialogues.
4. [Build & tests](build-and-test.md) : chaîne d'outils, CMake, tests,
   déploiement.
5. [Scripts](scripts.md) : helpers de release et d'installateur, paramètres et
   erreurs.
6. [Configuration](configuration.md) : clés QSettings, détection UE, schéma JSON.
7. [Sécurité & limites](security.md) : frontières de confiance et non-objectifs.
8. [FAQ](faq.md) : questions courantes et dépannage.
9. [Contribuer](contributing.md) : style, commentaires, tests et relecture.

## En bref

| Élément | Valeur |
|---|---|
| Langage | C++17 / QML (Qt 6.8+) |
| Interface | Qt Quick Controls 2, thème sombre Material |
| Build | CMake 3.21.1+, kit de référence MinGW 13.1 |
| Qt de référence | 6.11.1 MinGW 64 bits |
| Persistance | JSON (`jobs.json`) + `QSettings` |
| Tests | Qt Test / CTest : 11 suites |
| Licence | MIT |

## Captures d'écran

![Écran principal avec un job en file sélectionné](../images/main-screen.png)

Voir [Interface QML](ui.md#captures-décran) pour les pages de réglages.

## La version en 30 secondes

Le code a **deux couches**.

**PbCore** (`App/core/`) est la logique métier, en Qt Core uniquement. Elle ne
connaît pas QML : elle définit une `BuildTask`, agrège les tâches dans une
`JobExecution`, les ordonnance avec `TaskScheduler`, lance UAT via
`ProcessTaskRunner`, construit la ligne de commande dans `UatCommandBuilder` et
package la sortie avec `PostBuildPipeline`.

Les **adaptateurs** (`App/*.h/.cpp`) exposent cette logique au QML. `BuildQueue`
est l'unique façade utilisée par l'interface ; `BuildJob` et `BuildJobModel`
portent la file, `JobStorage` la persiste, `SettingsManager` gère les
préférences et le registre Unreal Engine, `LogModel`/`DiagnosticModel` portent la
sortie en direct, et `UpdateChecker` effectue la vérification facultative des
releases GitHub.

Un **job** décrit un plugin et ses cibles. Il se développe en une **tâche par
version d'Unreal Engine** ; toutes les plateformes sélectionnées sont passées
dans un seul appel UAT par version. `TaskScheduler` fait tourner jusqu'à
`maxParallelJobs` plugins à la fois, mais jamais deux versions du même plugin
simultanément. Un job n'est marqué `done` que lorsque toutes ses tâches ont
réussi.

## Arborescence

```text
PluginBuilderNextGen/
├─ App/
│  ├─ core/                  PbCore : logique métier, Qt Core uniquement
│  │  ├─ model/              types job/tâche, agrégation des statuts
│  │  ├─ exec/               ordonnanceur, runner, commande UAT, parseur
│  │  ├─ config/             registre et détection Unreal Engine
│  │  ├─ io/                 journal par job
│  │  └─ post/               pipeline de packaging et archivage
│  ├─ *.cpp                  adaptateurs pour le QML (modèles, contrôleurs)
│  └─ main.cpp               graphe d'objets et propriétés de contexte QML
├─ PluginBuilderNextGen/     module singleton QML
├─ PluginBuilderNextGenContent/  écrans et composants QML
├─ Dependencies/             composants Qt Quick Studio générés
├─ tests/                    suites Qt Test
└─ i18n/                     traductions
libs/QApi/                   bibliothèque HTTP (sous-module), vérification de mise à jour
```

`PbCore` dépend volontairement de Qt Core seul : pas de Quick, pas de Widgets,
pas de QML. C'est ce qui permet aux tests de la lier directement et d'exercer
l'ordonnanceur sans lancer d'interface graphique.

## Miroirs de documentation

Chaque page de ce dossier a une contrepartie anglaise dans
[`docs/en/`](../en/README.md).
