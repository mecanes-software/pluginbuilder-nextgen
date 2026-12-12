# Sécurité et limites

## 1. Modèle de menace

Plugin Builder Next Gen est une application desktop locale mono-utilisateur. Elle
n'expose aucun service réseau. Les frontières de confiance pertinentes sont :

| Frontière | Niveau de confiance | Exemples |
|---|---|---|
| QML → invokables C++ | UI fiable, valeurs non fiables | chemins, listes de cibles, noms |
| Fichier de file importé | **non fiable** | `queue.json` reçu d'une autre machine |
| `jobs.json` sur disque | non fiable après édition externe | fichier modifié/corrompu |
| Réglages (`QSettings`) | utilisateur local / autres apps | chemins des moteurs, défauts |
| Installation Unreal | toolchain locale fiable | `RunUBT.bat`, `UnrealBuildTool.exe` |
| Source du plugin | fiable pour le développeur, mais son `Build.cs` s'exécute | logique C# arbitraire |

## 2. Injection de ligne de commande

UBT est lancé soit avec :

- `RunUBT.bat`, exécuté par Windows via `cmd.exe` ; soit
- `UnrealBuildTool.exe` directement.

Un `.bat` ajoute une couche shell : les valeurs ne doivent pas pouvoir sortir de
l'argument. `BuildRunner` applique :

- version UE : `^\d{1,2}\.\d{1,2}$` ;
- plateforme : `^[A-Za-z][A-Za-z0-9_]{0,31}$` ;
- chemins plugin/sortie : non vides, sans `& | < > ^ % ! "` ni CR/LF ;
- `.uplugin` existant et bonne extension ;
- chemin UBT existant.

Les arguments sont passés en `QStringList` à `QProcess::setArguments()` ; aucun
`system()` ni concaténation shell manuelle. Le nom du dossier de package contient
le nom de base du plugin, la version UE, la plateforme et un id court de job, et
est créé sous le dossier de sortie validé.

> Si vous ajoutez un champ de ligne de commande, étendez
> `isSafeCommandValue()` et le validateur de tâche avant de l'utiliser.

## 3. JSON non fiable

`JobStorage::importFromFile()` et `load()` :

- limitent le fichier à 16 Mio ;
- parsent dans une liste temporaire ;
- valident la racine objet/tableau et le tableau `jobs` ;
- bornent le nombre de jobs à 5 000 ;
- normalisent les UUID (régénération des invalides/dupliqués) ;
- bornent la progression 0–100 ;
- normalisent les statuts inconnus en `queued` ;
- assainissent les listes (dédoublonnage, vides, max 32) ;
- ne remplacent jamais le modèle courant sur une erreur de parsing ;
- déplacent les fichiers corrompus en `jobs.corrupt-<timestamp>` au lieu de les
  supprimer.

La file est écrite avec `QSaveFile` (fichier temporaire + commit atomique) et
conserve une copie `.bak`.

## 4. Gestion des ZIP

L'application **crée** des archives ZIP ; elle n'en extrait pas, donc Zip Slip
n'est pas applicable au code actuel. La création est durcie :

- le dossier source doit exister ;
- la destination doit être hors du dossier source ;
- la destination est écrite en `<output>.tmp.zip` puis renommée après
  vérification ;
- l'archive doit exister, être non vide et commencer par la signature `PK` ;
- l'outil est choisi parmi `zipper.exe`, `tar` Windows ou `zip` Unix ;
- les outils sont cherchés dans le dossier de l'application et le `PATH` ;
  installer l'application dans un dossier inscriptible par l'utilisateur reste
  un risque local d'exécution de code, commun aux applications desktop.

Si une extraction est ajoutée plus tard, elle devra valider chaque entrée :

- rejeter les chemins absolus, lettres de lecteur, `..`, ADS (`:`), noms
  réservés Windows ;
- canonicaliser la cible et exiger qu'elle reste sous la racine d'extraction ;
- rejeter les symlinks/jonctions sauf support explicite ;
- imposer des limites de taille et de nombre d'entrées.

## 5. Contrôle des processus

- `QProcess` est asynchrone ; l'UI n'attend jamais UBT.
- Sous Windows, l'annulation utilise `taskkill /PID <pid> /T /F` pour tuer
  l'arbre, puis `QProcess::kill()`.
- Un watchdog de 2 heures évite un build bloqué indéfiniment.
- L'entrée standard est redirigée vers le périphérique nul pour qu'un outil ne
  puisse pas attendre le clavier.
- `stdout`/`stderr` sont fusionnés pour ne pas perdre les erreurs et éviter un
  buffer stderr non borné.

## 6. Données locales

- L'instance unique est garantie par un `QLockFile` dans AppData (stale 30 s).
- Les logs contiennent les chemins des plugins, des moteurs et la sortie de
  build ; les traiter comme des données développeur lors d'un partage de bug.
- `QSettings` peut contenir des chemins locaux ; aucun secret ni token.
- L'application ne collecte pas de télémétrie.

## 7. Non-objectifs

- **Pas un sandbox.** Builder un plugin Unreal exécute son `Build.cs` ; un plugin
  malveillant peut exécuter du code avec les privilèges de l'utilisateur. Ne
  builder que des plugins de confiance.
- **Pas un service multi-utilisateur.** Aucune authentification, autorisation ou
  API distante.
- **Pas un gestionnaire de paquets général.** Il orchestre UBT et un export ZIP
  optionnel.

## 8. Signaler une vulnérabilité

Merci de ne pas ouvrir d'issue publique pour un problème de sécurité. Contacter
les mainteneurs en privé (profil du dépôt) avec :

- version/commit affecté ;
- étapes de reproduction ;
- évaluation de l'impact ;
- correction suggérée si possible.

## 9. Checklist contributeur

- [ ] Toute nouvelle valeur externe est validée avant usage en ligne de commande.
- [ ] Aucun `system()` / concaténation shell.
- [ ] Les changements JSON restent compatibles ou incrémentent `schemaVersion`.
- [ ] La persistance utilise toujours `QSaveFile` et conserve backup/quarantaine.
- [ ] Les nouvelles opérations fichiers vérifient les erreurs et les chemins.
- [ ] Les tests couvrent le chemin d'échec, pas seulement le succès.
