# Documentation développeur (Français)

Cette documentation explique **ce que fait** Plugin Builder Next Gen, **comment**
le code est organisé et **pourquoi** les principales décisions techniques ont
été prises.

## À qui s'adresse-t-elle ?

- aux contributeurs qui veulent corriger un bug ou ajouter une fonctionnalité ;
- aux mainteneurs qui doivent comprendre la machine à états de la file et du
  runner ;
- aux relecteurs qui vérifient la persistance et la sécurité ;
- aux utilisateurs avancés qui veulent scripter ou diagnostiquer les builds.

## Ordre de lecture

1. [Architecture](architecture.md) — composants, modèle job/tâche, flux de données.
2. [Backend](backend.md) — classes C++, signaux, persistance, runner.
3. [Interface QML](ui.md) — écrans, composants, thème, bindings et dialogues.
4. [Build & tests](build-and-test.md) — toolchain, CMake, tests, déploiement.
5. [Configuration](configuration.md) — clés QSettings, détection UE, schéma JSON.
6. [Sécurité & limites](security.md) — frontières de confiance et non-objectifs.
7. [FAQ](faq.md) — questions courantes et dépannage.
8. [Contribuer](contributing.md) — style, commentaires, tests et checklist.

## Aide-mémoire

| Élément | Valeur |
|---|---|
| Langage | C++17 / QML (Qt 6.8+) |
| UI | Qt Quick Controls 2, thème Material sombre |
| Build | CMake 3.21.1+, kit de référence MinGW 13.1 |
| Qt de référence | 6.11.1 MinGW 64-bit |
| Persistance | JSON (`jobs.json`) + `QSettings` |
| Tests | Qt Test / CTest (15 tests) |
| Licence | MIT |

## Version en 30 secondes

`BuildQueue` est l'orchestrateur exposé au QML. Il possède un `BuildJobModel`
(liste des jobs), un `JobStorage` (persistance JSON atomique), un `BuildRunner`
(pilote QProcess) et un `LogModel`.

Un **job** décrit un plugin et ses cibles. `BuildQueue` le transforme en une
**tâche** par couple `(version UE, plateforme)`. `BuildRunner` exécute les tâches
séquentiellement avec `RunUBT.bat` ou `UnrealBuildTool.exe`, transmet la sortie à
`BuildQueue`, qui met à jour le statut, le log live et le fichier de log du job.
En cas de succès, le nettoyage et l'export ZIP éventuels terminent la tâche avant
la suivante.

`SettingsManager` gère les chemins des moteurs et les préférences générales. Sa
méthode `autoCompleteUbtPaths()` détecte les installations Epic depuis le
registre, les manifests du launcher et les dossiers courants.

## Arborescence

```
PluginBuilderNextGen/
├─ App/                          backend C++
│  ├─ buildjob.*                 données d'un job + JSON + preset FAB
│  ├─ buildjobmodel.*            QAbstractListModel exposé au QML
│  ├─ buildqueue.*               orchestrateur / API QML
│  ├─ buildrunner.*              cycle QProcess + UBT/ZIP/nettoyage
│  ├─ jobstorage.*               persistance JSON atomique
│  ├─ logmodel.*                 modèle de log filtré
│  ├─ settingsmanager.*          QSettings + détection UE
│  ├─ ziphelper.*                création ZIP avec fallbacks
│  └─ main.cpp                   graphe d'objets + instance unique
├─ PluginBuilderNextGen/         module QML singleton
├─ PluginBuilderNextGenContent/  écrans et composants QML
├─ Dependencies/                 composants Qt Quick Studio générés
├─ tests/                        suite Qt Test
└─ cmake/                        helpers de déploiement
```

## Miroir de documentation

Chaque page de ce dossier a une version anglaise dans
[`docs/en/`](../en/README.md).
