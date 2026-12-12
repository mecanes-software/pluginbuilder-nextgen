# Interface QML

## 1. Modules et fichiers

L'UI est divisée en deux modules QML :

| Module | URI | Rôle |
|---|---|---|
| `PluginBuilderNextGen` | `PluginBuilderNextGen` | singleton/constantes et helpers QDS |
| `PluginBuilderNextGenContent` | `PluginBuilderNextGenContent` | fenêtre, écrans et composants |

Fichiers principaux :

```
PluginBuilderNextGenContent/
├─ App.qml                       ApplicationWindow, menus, dialogues
├─ MainScreen.qml                comportement de MainScreenForm
├─ UI/
│  ├─ MainScreenForm.ui.qml      formulaire visuel (compatible QDS)
│  └─ Components/
│     ├─ BuildJobCardForm.qml
│     └─ subcomponent/
│        ├─ ActionCenterButtons.qml
│        ├─ BuildLogPanel.qml
│        ├─ PlatformChips.qml
│        ├─ SettingsUbtRow.qml
│        ├─ ThemedComboBox.qml
│        └─ UEVersionsChips.qml
└─ ...
```

`MainScreenForm.ui.qml` est un fichier `.ui.qml` : il contient l'arbre visuel et
des bindings simples. Le comportement nécessitant des fonctions est déplacé dans
`MainScreen.qml` via des blocs `Connections`, afin de garder l'éditeur visuel de
Qt Design Studio utilisable.

## 2. Hiérarchie des composants

```mermaid
flowchart TD
    APP[App.qml ApplicationWindow] --> MENU[MenuBar]
    APP --> MS[MainScreen.qml]
    MS --> FORM[MainScreenForm.ui.qml]
    FORM --> SIDEBAR[Sidebar : jobs + log]
    FORM --> MAIN[Zone principale]
    MAIN --> CARDS[Cartes Queue / Targets / Packaging]
    MAIN --> PATHS[Plugin source + sortie]
    MAIN --> META[Métadonnées du plugin]
    MAIN --> CHIPS[Versions UE + plateformes]
    MAIN --> PACK[Options de packaging]
    MAIN --> ACTION[Action center]
    MAIN --> LOG[BuildLogPanel]
    APP --> DLG[Settings / Unreal Engine / Reset / About / Import]
```

## 3. Thème

La palette est définie à deux endroits volontairement :

- `App.qml` gère la palette fenêtre/menus/dialogues ;
- `MainScreenForm.ui.qml` gère la palette du formulaire pour que QDS puisse le
  prévisualiser sans backend.

Les deux utilisent les mêmes valeurs sombres (`bg #0d1017`, `panel #181f2b`,
`accent #5aa9ff`, `green #39d08f`, `amber #ffbe55`, `red #ff6d7a`). Toute
nouvelle couleur doit être répercutée dans les deux palettes.

`ThemedComboBox.qml` reçoit la palette via des propriétés explicites (`colorBg`,
`colorPanel`, `colorAccent`, …) pour que son popup reste sombre et ne retombe
pas sur le thème clair de Material.

## 4. Écran principal

### Sidebar

- `BuildJobModel` est exposé via `buildQueue.model`.
- La `ListView` utilise `Layout.fillHeight: true` ; un état vide s'affiche quand
  `pluginsInfo.count === 0`.
- Une carte affiche statut, progression, nom, versions UE/plateformes et un menu
  contextuel (Delete).
- Les pills (building/queued/done/failed/partial) appellent `buildQueue.count*`.

### Formulaire

| Section | Rôle |
|---|---|
| Top bar | titre, badges, bascule sidebar compacte |
| Queue / Targets / Packaging | résumé du job sélectionné |
| PATHS | `.uplugin` et dossier de sortie, avec Browse |
| PLUGIN METADATA | nom, version, profil, priorité |
| UNREAL ENGINE VERSIONS | chips dynamiques des moteurs configurés |
| TARGET PLATFORMS | Win64 / Linux / Mac / Android / iOS |
| PACKAGING OPTIONS | preset FAB, ZIP, clean Intermediate/Binaries, validation |
| Action center | Add/Save et Build now |
| Build log | sortie live du job sélectionné |

### Chips UE dynamiques

`MainScreen.qml::syncEngineVersions()` reconstruit le `ListModel` `ueVersions`
depuis `settingsManager.configuredVersions` :

- les versions supprimées dans Tools → Unreal Engine disparaissent ;
- les nouvelles versions (ex. 5.9) sont ajoutées automatiquement ;
- les états cochés existants sont préservés.

Le modèle du `.ui.qml` démarre vide ; il est rempli au runtime. La prévisualisation
QDS n'affiche donc pas de chips, ce qui est attendu.

### Preset FAB

`Prepare for FAB` est un raccourci :

- le cocher met `optZIP`, `optCleanInter` et `optCleanBin` à `true` ;
- `BuildJob::setOptFAB()` applique la même règle côté C++ ;
- décocher FAB laisse les options individuelles telles quelles.

Les trois options restent éditables individuellement après le preset ; une
sauvegarde ultérieure avec FAB coché réapplique le preset.

### Validation

`Run validation before build` est une vraie option : elle parse le JSON du
`.uplugin` et vérifie `FileVersion`. Un succès apparaît dans le log :
`Plugin validation passed`.

## 5. Dialogues et menus

### Tools → Unreal Engine

- Liste **uniquement les versions configurées**
  (`settingsManager.configuredVersions`).
- Browse / Delete par ligne.
- Auto complete :
  - affiche `Detecting…` et un `BusyIndicator` ;
  - maintient le loading au moins 2 secondes (Timer QML) ;
  - appelle `settingsManager.detectedEngines()` et `autoCompleteUbtPaths()` ;
  - affiche le nombre détecté/ajouté.
- Save persiste explicitement ; Close ferme.
- La hauteur du dialogue dépend du nombre de versions configurées.

### Settings

Préférences générales uniquement :

- dossier de sortie par défaut (`browseDefaultDistPath()`) ;
- Open logs folder ;
- Reset settings ;
- version de l'application.

Les chemins des moteurs sont dans le dialogue Unreal Engine pour éviter le
doublon.

### Autres dialogues

| Dialogue | Rôle |
|---|---|
| Reset queue | confirmation avant `clearAll()` |
| Import queue | confirmation avant remplacement de la file |
| About | version et description courte |

Tous les dialogues modaux utilisent un voile sombre :
`Overlay.modal: Rectangle { color: "#aa000000" }`.

## 6. Panneau de log

`BuildLogPanel.qml` utilise une `ListView` virtualisée (pas de `Repeater`) pour
que des milliers de lignes ne créent pas des milliers de délégués. Il affiche
timestamp, badge de niveau et message ; le filtre est contrôlé par
`LogModel::setFilter(jobId)`. `positionViewAtEnd()` suit les nouvelles lignes.
Le badge de temps écoulé est alimenté par `buildQueue.elapsedText`.

## 7. ComboBox thémés

`ThemedComboBox.qml` surcharge :

- fond/bordure/contenu/indicateur ;
- fond, radius et bordure du popup ;
- le delegate (ligne sombre, surbrillance bleue, `Consolas`) ;
- le modèle de la `ListView` du popup (`control.delegateModel`).

Il est utilisé par les sélecteurs Build profile et Priority.

## 8. Accessibilité

Les principaux contrôles custom exposent `Accessible.role`, `Accessible.name` et
`Accessible.onPressAction`. Les chips/combobox exposent un rôle de case à cocher.
Lors de l'ajout d'un bouton custom, ajouter les mêmes propriétés.

## 9. Contraintes Qt Design Studio

- Les fichiers `.ui.qml` ne doivent pas contenir de fonctions arbitraires ni de
  JavaScript impératif hors `Connections`.
- Les handlers (options, delete/close, sidebar) passent par des `Connections`
  dans `MainScreenForm.ui.qml` ou `MainScreen.qml`.
- Les items gérés par un layout utilisent `Layout.preferredWidth/Height`, pas
  `width`/`height`. Les items dans un `Flow` (positionneur, pas un layout)
  gardent `width`/`height` volontairement.
- Les fichiers générés QDS (`Dependencies/Components`, `qds.cmake`, `.qrc`,
  `.qtds`) ne sont pas édités à la main. `qds.cmake` n'est plus inclus par le
  `CMakeLists.txt` racine.

## 10. Ajouter de l'UI

1. Créer le composant dans `UI/Components/`.
2. L'ajouter aux `QML_FILES` de
   `PluginBuilderNextGenContent/CMakeLists.txt`.
3. Utiliser les propriétés de thème, pas de couleurs en dur.
4. Ajouter des commentaires bilingues pour chaque propriété/fonction.
5. Préférer `Connections` aux handlers impératifs dans `.ui.qml`.
6. Vérifier avec `qmllint` : aucun warning `FunctionsNotSupportedInQmlUi` ni
   `layout-positioning`.
