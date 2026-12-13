# Configuration

## 1. Où sont stockés les réglages

L'application utilise `QSettings` avec l'organisation `Mecanes` et l'application
`PluginBuilderNextGen`.

| Plateforme | Emplacement |
|---|---|
| Windows | `HKEY_CURRENT_USER\Software\Mecanes\PluginBuilderNextGen` |
| Linux | `~/.config/Mecanes/PluginBuilderNextGen.conf` |
| macOS | `~/Library/Preferences/com.Mecanes.PluginBuilderNextGen.plist` |

La file est stockée séparément :

| Plateforme | Fichier |
|---|---|
| Windows | `%APPDATA%\Mecanes\PluginBuilderNextGen\jobs.json` |
| Linux | `~/.local/share/Mecanes/PluginBuilderNextGen/jobs.json` |
| macOS | `~/Library/Application Support/Mecanes/PluginBuilderNextGen/jobs.json` |

## 2. Clés

| Clé | Type | Défaut | Signification |
|---|---|---|---|
| `general/defaultDistPath` | string | vide | dossier de sortie pré-rempli pour les nouveaux jobs |
| `general/logsPath` | string | vide | dossier de logs personnalisé ; vide = défaut |
| `general/maxParallelJobs` | int | 1 | nombre de plugins pouvant builder à la fois (borné 1–8) |
| `general/parallelIsPerPlugin` | bool | — | marqueur de migration du sens de `maxParallelJobs` |
| `general/checkUpdatesOnStartup` | bool | true | vérifier les releases GitHub au démarrage |
| `unreal/installs` | string (JSON) | vide | registre des installations Engine |

### Registre Engine

`unreal/installs` est un document JSON compact :

```json
{
  "installs": [
    {
      "version": "5.4",
      "displayName": "UE 5.4",
      "enginePath": "C:/Program Files/Epic Games/UE_5.4",
      "obsolete": false,
      "autoDetected": true
    }
  ]
}
```

- `version` est l'identité : ajouter la même version deux fois met à jour
  l'entrée.
- `enginePath` est la racine de l'Engine — le dossier contenant `Engine/`.
- `obsolete` garde les anciennes installations disponibles pour les anciens
  jobs, mais les masque des nouveaux builds.
- `autoDetected` indique si l'entrée vient de la découverte ou d'une saisie.

Les chemins peuvent aussi pointer directement sur `RunUAT.bat` ou sur le dossier
`BatchFiles` ; `UatCommandBuilder::runUatPath()` normalise les trois formes.

### Migration depuis l'ancien format

D'anciens builds stockaient un réglage par version codée en dur :

```text
ubt/path51 = C:/.../Engine/Build/BatchFiles/RunUAT.bat
ubt/path53 = ...
```

Quand `unreal/installs` est absent, `SettingsManager::load()` lit ces clés,
dérive la racine Engine du chemin stocké et remplit le registre. L'utilisateur
n'a pas à ressaisir ses engines. Les propriétés `ubtPath51`…`ubtPath55`
subsistent comme shims dépréciés pour l'ancien QML.

### Migration du parallélisme

`general/parallelIsPerPlugin` existe parce que `maxParallelJobs` comptait
auparavant des *tâches* concurrentes (plugin × version d'Engine) et compte
désormais des *plugins* concurrents. Une valeur stockée avait été choisie pour
un autre sens : elle est ramenée à 1 une seule fois, au premier chargement de la
nouvelle version. L'augmenter ensuite est respecté.

## 3. Détection des engines

`UnrealDetector::detectAll()` consulte trois sources sous Windows :

1. **Manifeste Epic Launcher**
   `%ProgramData%/Epic/UnrealEngineLauncher/LauncherInstalled.dat` — entrées de
   `InstallationList` dont `AppName` ou `InstallLocation` porte une version.
2. **Registre Epic**
   `HKLM\SOFTWARE\EpicGames\Unreal Engine\<version>\InstalledDirectory` — où les
   builds source et les installations hors Launcher s'enregistrent.
3. **Dossiers d'installation conventionnels**
   `%ProgramFiles%/Epic Games`, `%ProgramFiles(x86)%/Epic Games`, et
   `<lecteur>/Epic Games` / `<lecteur>/Program Files/Epic Games` sur chaque
   volume local prêt et inscriptible. C'est le repli qui trouve un engine que
   les métadonnées d'Epic ne listent plus — par exemple UE 5.8 quand le registre
   s'arrête à 5.7 et que `LauncherInstalled.dat` est absent.

Un candidat n'est accepté que si `RunUAT.bat` existe réellement sous son
`enginePath`. Les versions en double gardent le premier candidat valide.

`SettingsManager::mergeDetected()` n'écrase jamais un chemin saisi à la main : la
détection ne remplit que les versions manquantes.

### Détection asynchrone

`detectUnrealInstallsAsync()` lève `detecting`, laisse l'interface se peindre,
effectue la détection, puis maintient brièvement l'état occupé pour qu'une
détection de cinq millisecondes ne clignote pas et ne passe pas pour un raté. La
version synchrone `detectUnrealInstalls()` reste disponible pour les tests et
les appelants hors interface.

## 4. Fichier de file (`jobs.json`)

### Schéma racine

```json
{
  "jobs": []
}
```

Il n'y a pas de champ de version de schéma dans le format actuel. Les lecteurs
fournissent des valeurs par défaut pour les clés absentes.

### Objet job

| Champ | Type | Défaut | Notes |
|---|---|---|---|
| `id` | string | UUID généré | identité |
| `name` | string | vide | nom du plugin |
| `version` | string | `1.0` | version du plugin |
| `pluginPath` | string | vide | chemin du `.uplugin` |
| `distPath` | string | vide | dossier de sortie |
| `ueVersions` | string[] | vide | une tâche par entrée |
| `platforms` | string[] | vide | un appel UAT par tâche |
| `buildProfile` | string | `Production` | `Production` ou `Debug` |
| `priority` | string | `Normal` | `Normal`, `High`, `Urgent` |
| `optFAB` | bool | true | preset UI : coche ZIP + clean Intermediate/Binaries |
| `optZIP` | bool | true | archiver le package |
| `optCleanInter` | bool | true | supprimer `Intermediate/` |
| `optCleanBin` | bool | false | supprimer `Binaries/` |
| `optValidation` | bool | true | valider le `.uplugin` avant UAT |
| `status` | string | `queued` | queued/building/done/failed/partial/cancelled |
| `progress` | int | 0 | 0–100 |
| `message` | string | `Waiting for worker` | texte de statut court |
| `lastOutputPath` | string | vide | dossier ou archive du dernier succès |

### Exemple

```json
{
  "jobs": [
    {
      "id": "5b4b8e2b-2e16-4b1a-a5ee-5e5c9f3c9a9e",
      "name": "MyPlugin",
      "version": "1.0",
      "pluginPath": "C:/Projects/MyPlugin/MyPlugin.uplugin",
      "distPath": "C:/Builds/MyPlugin",
      "ueVersions": ["5.4", "5.5"],
      "platforms": ["Win64"],
      "buildProfile": "Production",
      "priority": "Normal",
      "optFAB": false,
      "optZIP": true,
      "optCleanInter": true,
      "optCleanBin": false,
      "optValidation": true,
      "status": "queued",
      "progress": 0,
      "message": "Waiting for worker",
      "lastOutputPath": ""
    }
  ]
}
```

### Écritures et récupération

- Les écritures sont regroupées sur 300 ms et utilisent `QSaveFile` (fichier
  temporaire + commit atomique). Un crash en cours d'écriture laisse le fichier
  précédent intact.
- Au chargement, un job resté en `building` est remis à `queued` avec
  `Interrupted, ready to build again`.
- L'import ne remplace la file que si au moins un job a été parsé ; un fichier
  vide ou corrompu laisse la file actuelle intacte.

## 5. Logs

Emplacement par défaut :

```text
<AppData>/logs/
```

Emplacement personnalisé : `general/logsPath`.
`SettingsManager::effectiveLogsPath()` résout le défaut quand la clé est vide.
Garder la clé vide plutôt qu'un chemin absolu permet au défaut de suivre la
plateforme.

Nom de fichier :

```text
<nomJobAssaini>_<yyyyMMdd-HHmmss>_<jobId8>.log
```

- chaque exécution démarre un nouveau fichier ;
- la première ligne est un en-tête avec le nom du job et l'heure de début ;
- chaque ligne est `[hh:mm:ss] [LEVEL] message` ;
- `LEVEL` vaut `INFO`, `WARN`, `ERROR` ou `SUCCESS` ;
- les fichiers de plus de 30 jours sont élagués au démarrage ;
- `clearLogs()` supprime les fichiers mais garde celui qu'un build en cours tient
  ouvert.

## 6. Réinitialisation

`SettingsManager::reset()` efface l'arbre QSettings, le registre Engine, les
préférences générales et relance la détection. Il ne supprime **pas**
`jobs.json` ni les fichiers de logs. L'action Reset queue de l'interface vide la
file séparément.
