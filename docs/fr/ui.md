# Interface QML

## Captures d'écran

Ces captures utilisent des données de démonstration (`C:/Demo/...`) ; aucun
chemin utilisateur n'est affiché.

### Écran principal

![Écran principal avec un job en file sélectionné](../images/main-screen.png)

### Settings — Unreal Engine

![Réglages Unreal Engine](../images/settings-unreal-engine.png)

### Settings — Build

![Réglages Build](../images/settings-build.png)

## 1. Modules et fichiers

L'interface est séparée en deux modules QML :

| Module | URI | Rôle |
|---|---|---|
| `PluginBuilderNextGen` | `PluginBuilderNextGen` | constantes/singleton et helpers d'événements QDS |
| `PluginBuilderNextGenContent` | `PluginBuilderNextGenContent` | fenêtre applicative, écrans et composants |

Fichiers principaux :

```text
PluginBuilderNextGenContent/
├─ App.qml                       ApplicationWindow, menus, dialogues
├─ MainScreen.qml                couche comportement de MainScreenForm
├─ UI/
│  ├─ MainScreenForm.ui.qml      formulaire visuel (compatible QDS)
│  └─ Components/
│     ├─ BuildJobCardForm.qml
│     └─ subcomponent/
│        ├─ ActionCenterButtons.qml
│        ├─ BuildLogPanel.qml
│        ├─ PlatformChips.qml
│        ├─ SettingsActionButton.qml
│        ├─ SettingsUbtRow.qml
│        └─ UEVersionsChips.qml
```

`MainScreenForm.ui.qml` est un fichier `.ui.qml` : il contient l'arbre visuel et
les bindings simples. Le comportement qui demanderait des fonctions arbitraires
reste dans `MainScreen.qml`, via des blocs `Connections`. Cela garde l'éditeur
visuel de Qt Design Studio utilisable.

## 2. Hiérarchie des composants

```mermaid
flowchart TD
    APP[App.qml ApplicationWindow] --> MENU[MenuBar]
    APP --> MS[MainScreen.qml]
    MS --> FORM[MainScreenForm.ui.qml]
    FORM --> SIDEBAR[Sidebar : liste des jobs + log]
    FORM --> MAIN[Zone principale]
    MAIN --> CARDS[Cartes Queue / Targets / Packaging]
    MAIN --> PATHS[Plugin source + sortie]
    MAIN --> META[Métadonnées du plugin]
    MAIN --> CHIPS[Versions UE + plateformes]
    MAIN --> PACK[Options de packaging]
    MAIN --> ACTION[Action center]
    MAIN --> LOG[BuildLogPanel]
    APP --> DLG[Settings / Reset / About / Import]
```

## 3. Thème

La palette est définie deux fois à dessein :

- `App.qml` possède la palette de la fenêtre, des menus et des dialogues ;
- `MainScreenForm.ui.qml` possède celle du formulaire, pour que l'aperçu QDS
  puisse le rendre sans le contexte backend.

Les deux utilisent les mêmes valeurs sombres (`bg #0d1017`, `panel #181f2b`,
`accent #5aa9ff`, `green #39d08f`, `amber #ffbe55`, `red #ff6d7a`). Lors de
l'ajout d'une couleur, garder les deux palettes alignées.

Les sélecteurs Build profile et Priority surchargent `background`,
`contentItem`, `indicator`, le popup et le délégué pour suivre le thème sombre
au lieu de retomber sur le défaut clair de Material.

## 4. Écran principal

### Sidebar

- `BuildJobModel` est exposé comme `buildQueue.model`.
- La `ListView` utilise `Layout.fillHeight: true` ; un élément d'état vide
  s'affiche quand le modèle est vide.
- Une carte affiche statut, progression, nom, versions UE/plateformes et un menu
  contextuel (Delete).
- Les pastilles de la sidebar (building/queued/done/failed/partial) appellent
  `buildQueue.count*`.

### Formulaire

| Section | Rôle |
|---|---|
| Barre supérieure | titre, badges applicatifs, bascule sidebar compacte |
| Queue / Targets / Packaging | résumé du job sélectionné |
| PATHS | `.uplugin` et dossier de sortie, avec Browse ; deux colonnes à partir de 1200 px |
| PLUGIN METADATA | nom, version, profil de build, priorité |
| UNREAL ENGINE VERSIONS | chips dynamiques issues du registre Engine |
| TARGET PLATFORMS | Win64 / Linux / Mac / Android / iOS |
| PACKAGING OPTIONS | preset FAB, ZIP, clean Intermediate/Binaries, validation |
| Action center | Add/Save et Build now |
| Build log | sortie en direct du job sélectionné |

La carte **Targets** n'affiche que les informations de plateforme et de profil ;
la liste des versions d'Engine vit dans sa section dédiée, elle n'est donc pas
dupliquée.

### Chips UE dynamiques

`MainScreen.qml::syncEngineVersions()` reconstruit le `ListModel` `ueVersions`
depuis `settingsManager.availableUeVersions` (avec les noms d'affichage de
`availableUeDisplayNames()`) :

- les versions supprimées dans Settings → Unreal Engine disparaissent ;
- les versions nouvellement configurées sont ajoutées automatiquement ;
- les états cochés existants sont préservés.

Le modèle du `.ui.qml` démarre vide ; il est rempli à l'exécution. L'aperçu QDS
n'affichera donc aucune chip, ce qui est attendu.

### Preset FAB

`Prepare for FAB` est un raccourci dans `MainScreen.qml` : le cocher passe
`optZIP`, `optCleanInter` et `optCleanBin` à `true`. Décocher ensuite une option
individuelle est respecté ; le pipeline C++ lit chaque drapeau tel quel. Il n'y
a aucun forçage caché dans `BuildJob::setOptFAB()`.

### Validation

`Run validation before build` est une vraie option : elle parse le JSON du
`.uplugin` et vérifie ses champs requis avant de lancer UAT. Une vérification
réussie apparaît dans le journal sous `Plugin descriptor validated`.

`BuildQueue::validationProblems()` effectue la même vérification préalable
depuis le formulaire : plugin manquant/invalide, dossier de sortie absent,
versions d'Engine non configurées et plateformes manifestement indisponibles
sont signalés ensemble.

### Temps écoulé

`BuildLogPanel.qml` tient un vrai compteur de temps écoulé pour le build actif.
Il repart de zéro à chaque nouveau build et est masqué au repos. Ce n'est pas un
texte fixe.

## 5. Menus et dialogues

### File / Queue / Data

| Menu | Actions |
|---|---|
| File | Add job, Save, Quit |
| Queue | Start, Pause/Resume, Build now, Cancel, Reset |
| Data | Import queue, Export queue |
| Tools | Unreal Engine, Settings, Open logs, Clear logs, Check Update |
| Help | About Us |

### Tools → Unreal Engine

Ouvre directement le dialogue Settings sur sa page **Unreal Engine**
(`page = 0`). La page liste toutes les installations du registre via
`unrealInstalls` :

- version, nom d'affichage, chemin et utilisabilité ;
- **Browse** ajoute ou met à jour une installation ;
- **Remove** la supprime ;
- **Auto detect** affiche un indicateur d'occupation, puis le nombre ajouté ;
- les installations obsolètes peuvent être conservées pour les anciens jobs.

### Pages de Settings

| Page | Contenu |
|---|---|
| Unreal Engine | lignes du registre, Browse, Auto detect |
| Build | réglage de concurrence (voir ci-dessous) |
| Logs | dossier courant, Open folder, Change location, Reset, Clear logs |

Le spin box de concurrence est volontairement **désactivé** dans l'interface
actuelle et explique pourquoi : les builds mesurés sur un compte Windows ne
gagnent rien à lancer plusieurs plugins à la fois — AutomationTool sérialise les
builds d'une même version d'Engine sur un mutex, et les builds de versions
différentes se disputent le fichier de règles partagé d'UnrealBuildTool. Le
backend accepte 1–8 pour les expérimentations et le matériel futur.

`Clear logs` demande une seconde confirmation. Un journal qu'un build en cours
tient encore ouvert est conservé, avec un message explicatif.

### Autres dialogues

| Dialogue | Rôle |
|---|---|
| Reset queue | confirmation avant `clearAll()` |
| Import queue | confirmation avant de remplacer la file |
| About | version, description et liens |

Tous les dialogues modaux utilisent un voile sombre :
`Overlay.modal: Rectangle { color: "#aa000000" }`.

## 6. Panneau de journal

`BuildLogPanel.qml` utilise une `ListView` virtualisée (pas un `Repeater`) pour
que des milliers de lignes ne créent pas des milliers de délégués. Il affiche
l'horodatage, le badge de niveau et le message ; le filtre est contrôlé par
`LogModel::setFilter(jobId)`. `positionViewAtEnd()` suit les nouvelles lignes.

Le panneau propose :

- les vues **All** et **Errors** ; la vue Errors s'appuie sur
  `DiagnosticModel` ;
- copier tout / copier une ligne / effacer ;
- un badge de temps écoulé en direct ;
- un clic sur une ligne d'erreur révèle le fichier source fautif.

Le modèle mémoire est plafonné ; l'historique complet est dans le fichier par
job (`buildQueue.openJobLogFile(id)`).

## 7. Combo boxes

Les sélecteurs Build profile et Priority sont des `ComboBox` standard avec un
style sombre explicite : fond, bordure, contenu, indicateur, fond du popup,
rayon, délégué et modèle de liste. Cela remplace le wrapper temporaire
`ThemedComboBox.qml`, supprimé après la fusion car le QML distant stylait déjà
ses propres combo boxes.

## 8. Accessibilité

Les principaux contrôles personnalisés exposent `Accessible.role`,
`Accessible.name` et `Accessible.onPressAction`. Les chips exposent des rôles de
case à cocher. Lors de l'ajout d'un bouton personnalisé, ajouter les mêmes
propriétés.

## 9. Contraintes Qt Design Studio

- Les fichiers `.ui.qml` ne doivent pas contenir de fonctions arbitraires ni de
  JavaScript impératif hors `Connections`.
- Les handlers tels que les bascules d'options, les actions delete/close et les
  bascules de sidebar sont implémentés via `Connections` dans
  `MainScreenForm.ui.qml` ou `MainScreen.qml`.
- Les éléments gérés par un layout utilisent `Layout.preferredWidth/Height`, pas
  `width`/`height` bruts. Les éléments dans un `Flow` (un positionneur, pas un
  layout) utilisent volontairement `width`/`height`.
- Les fichiers QDS générés (`Dependencies/Components`, `qds.cmake`, `.qrc`,
  `.qtds`) ne sont pas édités à la main. `qds.cmake` n'est plus inclus par le
  `CMakeLists.txt` racine.

## 10. Ajouter de l'interface

1. Créer le composant sous `UI/Components/` ou `subcomponent/`.
2. L'ajouter à `QML_FILES` dans
   `PluginBuilderNextGenContent/CMakeLists.txt`.
3. Utiliser les propriétés de thème au lieu de couleurs littérales.
4. Ajouter des commentaires bilingues pour chaque propriété/fonction.
5. Préférer `Connections` aux handlers impératifs dans les `.ui.qml`.
6. Vérifier avec `qmllint` : aucune alerte `FunctionsNotSupportedInQmlUi` ni
   `layout-positioning`.
