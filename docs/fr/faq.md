# FAQ et dépannage

## Où est stockée la file ?

`%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` sous Windows, ou l'équivalent
`QStandardPaths::AppDataLocation` sur les autres plateformes. Les écritures sont
atomiques ; un job laissé en `building` par un crash est remis à `queued` au
prochain démarrage.

## Où sont les logs ?

`<AppData>/logs/<JobName>_<yyyyMMdd-HHmmss>_<jobId8>.log`. Chaque exécution d'un
job a son propre fichier ; toutes les tâches de ce job y écrivent. Le panneau en
direct suit le job sélectionné. Settings → Logs permet d'ouvrir le dossier, de
le déplacer ou de supprimer les anciens fichiers.

## La détection automatique ne trouve aucun engine

Vérifier que :

1. l'engine est installé et contient
   `Engine/Build/BatchFiles/RunUAT.bat` ;
2. le manifeste Epic Launcher existe à
   `%ProgramData%\Epic\UnrealEngineLauncher\LauncherInstalled.dat`, ou
   l'installation s'est enregistrée sous
   `HKLM\SOFTWARE\EpicGames\Unreal Engine` ;
3. l'engine se trouve sous un dossier conventionnel : `%ProgramFiles%\Epic Games`,
   `%ProgramFiles(x86)%\Epic Games`, ou `<lecteur>/Epic Games` /
   `<lecteur>/Program Files/Epic Games` sur un disque local.

La détection balaie désormais ces dossiers en repli, ce qui trouve UE 5.8 quand
le registre Epic s'arrête à 5.7 et que le manifeste du Launcher est absent. Une
installation personnalisée hors de ces sources doit être ajoutée à la main avec
**Browse** dans Settings → Unreal Engine.

## `No engine configured for UE x.y`

Le job référence une version absente du registre. Ouvrir
**Tools → Unreal Engine**, ajouter ou détecter l'installation, puis enregistrer
et relancer le job.

## Pourquoi UAT plutôt qu'UBT ?

`BuildPlugin` est une commande d'AutomationTool et vit dans
`Engine/Build/BatchFiles/RunUAT.bat`. Viser `RunUBT.bat` produit une erreur de
commande inconnue. `UatCommandBuilder` est testé unitairement pour verrouiller
cette invariante.

## Plusieurs builds peuvent-ils tourner en parallèle ?

Le backend accepte jusqu'à 8 **plugins** concurrents
(`general/maxParallelJobs`), et l'ordonnanceur ne lance jamais deux versions
d'Engine du même plugin à la fois. L'interface actuelle verrouille le réglage à 1
avec une explication : les builds mesurés sur un seul compte Windows ne gagnaient
rien à la concurrence. AutomationTool sérialise les builds d'une même version
d'Engine sur un mutex, et les builds de versions différentes se disputent le
fichier de règles partagé d'UnrealBuildTool. La limite reste présente pour le
matériel futur et peut être augmentée via le réglage.

## « Prepare for FAB » est-il un vrai export Fab ?

C'est un raccourci qui coche :

- Generate ZIP export ;
- Delete Intermediate folder ;
- Delete Binaries folder.

Chacune des trois reste éditable ensuite, et le pipeline lit les drapeaux tels
quels. Cela ne crée ni ne téléverse aucune fiche sur la marketplace Fab.

## Un job reste en queued ou building

- Lire son journal : validation, engine manquant, plateforme et erreurs de
  processus y sont signalés.
- Vérifier que le fichier plugin et le dossier de sortie existent.
- Vérifier que les versions d'Engine sélectionnées sont configurées.
- Un build peut être long ; il n'y a pas de watchdog, utiliser **Cancel** si UAT
  est bloqué.
- Une annulation rapporte le job comme `cancelled`, pas `failed`.

## Pourquoi mon projet ne build plus après un déplacement ?

Les dossiers de build CMake stockent des chemins absolus. Supprimer le dossier
de build et reconfigurer. C'est la cause des erreurs
`CMakeCache.txt directory … is different` et `source directory … does not exist`.

## Pourquoi le test compilateur échoue sans message ?

Le dossier `bin` de MinGW manque dans `PATH`. Ajouter
`C:\Qt\Tools\mingw1310_64\bin` et supprimer le build partiel.

## Comment réinitialiser les réglages sans perdre mes jobs ?

Settings → Save/Reset efface QSettings et relance la détection des engines ; il
ne touche pas à `jobs.json`. L'action Reset queue vide la file séparément. Les
logs peuvent être vidés depuis Settings → Logs sans affecter la file.

## Comment ajouter une plateforme cible ?

L'ajouter au modèle de chips QML et vérifier que `PlatformSupport` ne la rejette
pas sur l'hôte. Les noms inconnus sont passés à UAT. Les noms de plateformes
sont des valeurs de type jeton, pas des chaînes arbitraires.

## Comment fonctionne la vérification de mise à jour ?

Au démarrage, si l'option est active, `UpdateChecker` effectue un GET non
authentifié sur l'API publique des releases GitHub et compare le dernier tag à la
version en cours (`PB_APP_VERSION`). Il ne télécharge ni n'installe rien ;
**Check Update** ne fait qu'afficher un lien. Les échecs hors ligne ou de quota
sont silencieux.

## Comment lancer les tests ?

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

Il y a 11 suites ; `-R <suite>` en lance une seule.

## Comment contribuer ?

Voir [contributing.md](contributing.md). En bref : changement ciblé,
commentaires bilingues, tests, build + ctest, aucun fichier généré.
