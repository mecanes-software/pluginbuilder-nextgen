# Configuration

## 1. Emplacement des réglages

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

## 2. Chemins Unreal Engine

### Format actuel

```text
ubt/path51 = C:/.../Engine/Build/BatchFiles/RunUBT.bat
ubt/path53 = C:/.../Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe
ubt/path58 = ...
```

- Les chiffres après `path` sont la version sans le point : `path53` → `5.3`,
  `path510` → `5.10`.
- `configuredVersions` ne retourne que les entrées avec une valeur non vide.
- L'UI (Tools → Unreal Engine) n'affiche que les versions configurées.

### Ancien format

Les anciens builds stockaient un tableau JSON :

```json
{
  "unrealInstalls": [
    {
      "version": "5.8",
      "displayName": "UE 5.8",
      "enginePath": "C:/Program Files/Epic Games/UE_5.8",
      "autoDetected": true,
      "obsolete": false
    }
  ]
}
```

`SettingsManager::load()` lit cette clé et dérive le chemin UBT depuis
`enginePath` :

1. `Engine/Build/BatchFiles/RunUBT.bat`
2. `Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`
3. `Engine/Binaries/DotNET/AutomationTool/UnrealBuildTool.exe`

La sauvegarde fusionne les valeurs courantes dans ce JSON legacy pour que les
anciens builds voient encore les moteurs. La suppression d'une version la retire
des deux formats.

## 3. Détection des moteurs

`detectedEngines()` collecte les candidats depuis :

1. **Registre**
   - `HKLM\SOFTWARE\EpicGames\Unreal Engine`
   - `HKLM\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine`
   - `HKCU\SOFTWARE\EpicGames\Unreal Engine`
   - `HKCU\SOFTWARE\Epic Games\Unreal Engine`
2. **Manifests du launcher Epic**
   - `C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/*.item`
   - version depuis `AppName` (`UE_5.8`) ou `DisplayName`.
3. **Dossiers courants**
   - `C:/Program Files/Epic Games/UE_*`
   - `C:/Program Files (x86)/Epic Games/UE_*`
   - `C:/Epic Games/UE_*`
   - `D:/Epic Games/UE_*`, `D:/Program Files/Epic Games/UE_*`
   - `E:/Epic Games/UE_*`

Un candidat n'est accepté que si un lanceur UBT existe. Les doublons de version
gardent le premier candidat valide.

### Sémantique de l'auto-complete

`autoCompleteUbtPaths()` :

- remplit les chemins vides ou pointant vers un fichier absent ;
- conserve un chemin valide existant ;
- retourne le nombre de chemins **nouvellement configurés** ;
- émet `revisionChanged` pour rafraîchir le QML.

## 4. Réglages généraux

| Clé | Type | Défaut | Rôle |
|---|---|---|---|
| `general/defaultDistPath` | string | vide | dossier de sortie prérempli |
| `general/checkUpdatesOnStartup` | bool | true | réservé ; aucun updater implémenté |

## 5. Fichier de file (`jobs.json`)

### Schéma racine

```json
{
  "schemaVersion": 1,
  "jobs": []
}
```

Un tableau racine (ancien format) est aussi accepté en lecture.

### Objet job

| Champ | Type | Remarques |
|---|---|---|
| `id` | string | UUID ; régénéré si invalide/dupliqué |
| `name` | string | trim, défaut `Untitled` |
| `version` | string | défaut `1.0` |
| `pluginPath` | string | chemin absolu/nettoyé du `.uplugin` |
| `distPath` | string | dossier de sortie |
| `ueVersions` | string[] | dédoublonné, max 32 |
| `platforms` | string[] | dédoublonné, max 32 |
| `buildProfile` | string | `Production` ou `Debug` |
| `priority` | string | `Normal`, `High`, `Urgent` |
| `optFAB` | bool | preset : force les trois options suivantes |
| `optZIP` | bool | crée `<package>.zip` |
| `optCleanInter` | bool | supprime `<plugin>/Intermediate` après build |
| `optCleanBin` | bool | supprime `<plugin>/Binaries` après build |
| `optValidation` | bool | valide le JSON `.uplugin` + `FileVersion` |
| `status` | string | queued/building/done/failed/partial/cancelled |
| `progress` | int | 0–100 |
| `message` | string | texte de statut court |

### Exemple

```json
{
  "schemaVersion": 1,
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
      "message": "Waiting for worker"
    }
  ]
}
```

### Fichiers de récupération

| Fichier | Rôle |
|---|---|
| `jobs.json` | file courante |
| `jobs.json.bak` | écriture réussie précédente |
| `jobs.json.corrupt-YYYYMMDD-HHMMSS` | fichier illisible/trop gros mis de côté |

Limites : 16 Mio, 5 000 jobs.

## 6. Logs

```text
<AppData>/logs/<nomJobAssaini>_<jobId8>.log
<AppData>/logs/global.log
```

Format d'une ligne :

```text
[YYYY-MM-DD hh:mm:ss] [LEVEL] message
```

`LEVEL` vaut `INFO`, `WARN`, `ERROR` ou `SUCCESS`. Le filtre du panneau live est
indépendant des fichiers.

## 7. Reset

`SettingsManager::reset()` vide l'arbre QSettings, les chemins des moteurs et les
préférences générales. Il ne supprime **pas** `jobs.json` ni les logs. L'action
Reset queue de l'UI vide la file séparément.
