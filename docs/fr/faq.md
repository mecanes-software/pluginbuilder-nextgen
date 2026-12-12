# FAQ et dépannage

## Où est stockée la file ?

`%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` sous Windows, ou l'équivalent
`QStandardPaths::AppDataLocation` sur les autres plateformes. Une copie `.bak` et
des fichiers `jobs.corrupt-*` peuvent se trouver à côté.

## Où sont les logs ?

`<AppData>/logs/<NomJob>_<jobId8>.log`. Chaque job a son propre fichier ; toutes
les tâches de ce job y ajoutent leurs lignes. Le panneau live suit le job
sélectionné.

## L'auto-complete ne trouve aucun moteur

Vérifier que :

1. le moteur est installé et contient soit
   `Engine/Build/BatchFiles/RunUBT.bat`, soit
   `Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe` ;
2. les clés de registre Epic ou les manifests du launcher existent ;
3. l'installation est dans un des dossiers courants scannés (sinon utiliser
   Browse).

Une installation personnalisée hors des emplacements scannés doit être ajoutée
manuellement.

## `UBT not configured for UE x.y`

Le job référence une version dont le chemin est vide ou n'existe plus. Ouvrir
Tools → Unreal Engine, lancer Auto complete ou Browse le bon lanceur, puis Save.

## Pourquoi `UnrealBuildTool.exe` au lieu de `RunUBT.bat` ?

Certaines installations ne fournissent pas `RunUBT.bat`. La détection retombe sur
l'exécutable UBT, qui accepte les mêmes arguments
`BuildPlugin -Plugin=… -Package=…`. Les deux stratégies sont valides.

## Un job reste queued/building

- Lire son log : validation, chemin UBT manquant et erreurs process y sont
  signalés.
- Vérifier que le fichier plugin et le dossier de sortie existent.
- Un build peut être long ; le watchdog est de 2 heures.
- Annuler le job pour le remettre à `queued`.

## Peut-on lancer plusieurs builds en parallèle ?

Non. Le runner est volontairement séquentiel. Plusieurs processus UBT se
disputeraient le CPU et les fichiers intermédiaires. Le parallélisme est un point
d'extension futur.

## « Prepare for FAB » est-il un vrai export Fab ?

Non. C'est un raccourci qui active :

- Generate ZIP export ;
- Delete Intermediate folder ;
- Delete Binaries folder.

Il ne crée pas encore de structure marketplace Fab.

## Pourquoi le projet ne build plus après un déplacement ?

Les arbres de build CMake contiennent des chemins absolus. Supprimer le dossier
de build et reconfigurer. C'est la cause des erreurs
`CMakeCache.txt directory … is different` et
`source directory … does not exist`.

## Pourquoi le test compilateur échoue sans message ?

Le dossier `bin` de MinGW n'est pas dans le `PATH`. Ajouter
`C:\Qt\Tools\mingw1310_64\bin` et supprimer le build partiel.

## Comment réinitialiser sans perdre les jobs ?

Settings → Reset settings vide seulement QSettings. Queue → Reset vide la file.
Les deux actions sont séparées.

## Comment ajouter une plateforme cible ?

L'ajouter au modèle de chips QML et vérifier que
`BuildRunner::isSafePlatform()` et les règles de validation l'acceptent. Les noms
de plateformes sont des tokens, pas des chaînes arbitraires.

## Comment contribuer ?

Voir [contributing.md](contributing.md). Version courte : changement ciblé,
commentaires bilingues, tests, build + ctest, pas de fichiers générés.
