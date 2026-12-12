

/*
  EN: MainScreen.ui.qml — "Fusion" Design v3.0
  ──────────────────────────────────────────────────────────────────────
  EN: Melds Design 1 (enriched sidebar, stat cards, packaging rows with notes,
  Build Profile / Priority, Action Center, log with wrapMode) with Design Forge
  (UE/platform toggle-chips, uppercase section headers + accent bar, strict
  .ui.qml compatibility).

  EN: .ui.qml rules respected:
    • No JavaScript blocks  { if … return }
    • No function declarations
    • onClicked handlers: simple assignments only
    • Responsive: readonly property bool + Flow + ternary
    • Hover: HoverHandler (never onEntered/onExited)

  FR: MainScreen.ui.qml — Design « Fusion » v3.0
  ──────────────────────────────────────────────────────────────────────
  FR: Fusionne Design 1 (sidebar enrichie, stat cards, packaging rows avec notes,
  Build Profile / Priority, Action Center, log avec wrapMode) avec le
  Design Forge (toggle-chips UE/platform, section-headers uppercase +
  barre accent, compatibilité .ui.qml stricte).

  FR: Règles .ui.qml respectées :
    • Pas de blocs JavaScript  { if … return }
    • Pas de déclarations de fonctions
    • Handlers onClicked : affectations simples uniquement
    • Responsive : readonly property bool + Flow + ternaire
    • Hover : HoverHandler (jamais onEntered/onExited)
*/
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Components"
import "Components/subcomponent"

/*
 * EN: MainScreenForm.ui.qml — declarative UI following Qt Design Studio
 *     ".ui.qml" restrictions: no top-level JS functions, no imperative loops,
 *     and inline handlers limited to simple assignments. Stateful behavior
 *     lives in MainScreen.qml; this file only routes clicks through small
 *     Connections blocks at the bottom.
 * FR: MainScreenForm.ui.qml — UI déclarative suivant les restrictions
 *     « .ui.qml » de Qt Design Studio : pas de fonctions JS au niveau racine,
 *     pas de boucles impératives, et handlers inline limités à de simples
 *     affectations. Le comportement à état vit dans MainScreen.qml ; ce fichier
 *     ne fait que router les clics via de petits blocs Connections en bas.
 *
 * EN: Visual structure: sidebar (queue) + main column (top bar, scrollable
 *     editor form, live build log).
 * FR: Structure visuelle : sidebar (file d'attente) + colonne principale
 *     (top bar, formulaire éditable défilant, log de build temps réel).
 */

Item {
    id: root
    // EN: Design-time reference size; the actual size is driven by the window.
    // FR: Taille de référence à la conception ; la taille réelle est pilotée
    //     par la fenêtre.
    width: 1600
    height: 960

    // ── EN: Signals ───────────────────────────────────────────────
    // ── FR: Signaux ───────────────────────────────────────────────
    /*
     * EN: primaryActionRequested — emitted by the Action Center button that is
     *     labelled either "Add to queue" or "Save changes".
     * FR: primaryActionRequested — émis par le bouton de l'Action Center
     *     libellé « Add to queue » ou « Save changes ».
     */
    signal primaryActionRequested
    // EN: "Add to queue" OR "Save changes"
    // FR: « Add to queue » OU « Save changes »
    // EN: buildNowRequested — start an immediate build of the current selection
    //     (or of the form contents when no job is selected).
    // FR: buildNowRequested — lance immédiatement un build de la sélection
    //     courante (ou du contenu du formulaire si aucun job n'est sélectionné).
    signal buildNowRequested
    // EN: newJobRequested — ask the logic layer to reset the editor.
    // FR: newJobRequested — demande à la couche logique de réinitialiser
    //     l'éditeur.
    signal newJobRequested

    // ── EN: Displayed job data (fed by MainScreen.qml) ────────────
    // ── FR: Données du job affiché (alimentées par MainScreen.qml) ─
    /*
     * EN: Read-only-by-convention snapshot of the currently displayed job; it
     *     feeds the three stat cards. Values are pushed by
     *     MainScreen.updateDisplayJob(), never bound directly to the model.
     * FR: Instantané (lecture seule par convention) du job affiché ; il alimente
     *     les trois stat cards. Les valeurs sont poussées par
     *     MainScreen.updateDisplayJob(), jamais liées directement au modèle.
     */
    property string displayJobName: ""
    property string displayJobStatus: ""
    property int displayJobProgress: 0
    property string displayJobMessage: ""
    property string displayJobVersion: ""
    property string displayJobBuildProfile: ""
    property string displayJobPriority: ""
    property string displayJobPlatforms: ""

    // ── EN: Colors computed from displayJobStatus ─────────────────
    // ── FR: Couleurs calculées depuis displayJobStatus ────────────
    /*
     * EN: Status palette mapping shared by card 1 and the banner:
     *       building → accent (blue) · done → green · failed → red ·
     *       partial → amber · anything else (queued) → dim text.
     *     The *Soft variants are the matching translucent/background tones.
     * FR: Correspondance de palette partagée par la carte 1 et le bandeau :
     *       building → accent (bleu) · done → vert · failed → rouge ·
     *       partial → ambre · tout le reste (queued) → texte atténué.
     *     Les variantes *Soft sont les tons de fond correspondants.
     */
    readonly property color displayStatusColor: displayJobStatus === "building" ? accent : displayJobStatus === "done" ? green : displayJobStatus === "failed" ? red : displayJobStatus === "partial" ? amber : txtDim

    readonly property color displayStatusColorSoft: displayJobStatus === "building" ? accentSoft : displayJobStatus === "done" ? greenSoft : displayJobStatus === "failed" ? redSoft : displayJobStatus === "partial" ? amberSoft : Qt.rgba(1, 1, 1, 0.05)

    // EN: Fill color of the progress bar (failed keeps red even at 100%).
    // FR: Couleur de remplissage de la barre de progression (un échec reste
    //     rouge même à 100 %).
    readonly property color displayProgressBarColor: displayJobStatus === "failed" ? red : displayJobStatus === "done" ? green : displayJobStatus === "partial" ? amber : accent

    // EN: Human-readable status label used as the big value in card 1.
    // FR: Libellé lisible du statut, utilisé comme grande valeur de la carte 1.
    readonly property string displayStatusLabel: displayJobStatus === "building" ? "Building" : displayJobStatus === "done" ? "Done" : displayJobStatus === "failed" ? "Failed" : displayJobStatus === "partial" ? "Partial" : "Queued"

    // EN: Priority accent: Urgent → red, High → amber, Normal → soft text.
    // FR: Accent de priorité : Urgent → rouge, High → ambre, Normal → texte
    //     doux.
    readonly property color displayPriorityColor: displayJobPriority === "Urgent" ? red : displayJobPriority === "High" ? amber : txtSoft

    readonly property color displayPriorityColorSoft: displayJobPriority === "Urgent" ? redSoft : displayJobPriority === "High" ? amberSoft : panelSoft

    /*
     * EN: Components exposed to MainScreen.qml. The logic layer listens to
     *     actionButtons signals and clears buildLog through its alias.
     * FR: Composants exposés à MainScreen.qml. La couche logique écoute les
     *     signaux d'actionButtons et vide buildLog via son alias.
     */
    property alias actionButtons: actionCenterButtons
    property alias buildLog: buildLogPanel

    // ── EN: Navigation states ─────────────────────────────────────
    // ── FR: États de navigation ───────────────────────────────────
    /*
     * EN: Derived navigation modes:
     *       viewingJob       — a job card is selected (currentIndex !== -1);
     *       viewingEditable  — that job is still queued or partial, so the form
     *                          can be edited and saved;
     *       viewingReadOnly  — the job is building/done/failed: fields are
     *                          disabled and shown dimmed.
     * FR: Modes de navigation dérivés :
     *       viewingJob       — une carte de job est sélectionnée ;
     *       viewingEditable  — ce job est encore queued ou partial, le
     *                          formulaire est donc éditable et enregistrable ;
     *       viewingReadOnly  — le job est en build/terminé/échoué : les champs
     *                          sont désactivés et grisés.
     */
    readonly property bool viewingJob: jobListView.currentIndex !== -1
    readonly property bool viewingEditable: viewingJob
                                            && jobListView.currentItem !== null
                                            && (jobListView.currentItem.jobStatus === "queued"
                                                || jobListView.currentItem.jobStatus === "partial")
    readonly property bool viewingReadOnly: viewingJob && !viewingEditable

    // ── EN: Validation ────────────────────────────────────────────
    // ── FR: Validation ────────────────────────────────────────────
    // EN: (the "at least one UE version" check is done in MainScreen.qml)
    // FR: (la vérif "au moins une version UE" se fait dans MainScreen.qml)
    /*
     * EN: Minimal form validity for the Action Center buttons: a plugin file is
     *     required, and either an explicit output folder or a default one in
     *     settings. UE/platform selection is validated separately in
     *     MainScreen.collectTargets().
     * FR: Validité minimale du formulaire pour les boutons de l'Action Center :
     *     un fichier plugin est requis, et soit un dossier de sortie explicite,
     *     soit un dossier par défaut dans les réglages. La sélection UE/
     *     plateformes est validée séparément dans MainScreen.collectTargets().
     */
    readonly property bool formValid: pluginFilePath.text !== ""
                                      && (pluginDistPath.text !== ""
                                          || (settingsManager && settingsManager.defaultDistPath !== ""))

    // ── EN: Pending deletion index ────────────────────────────────
    // ── FR: Index en attente de suppression ───────────────────────
    /*
     * EN: Set by the card context menu; MainScreen watches it, removes the job
     *     and resets it to -1. Indirection required by .ui.qml handlers.
     * FR: Positionné par le menu contextuel d'une carte ; MainScreen l'observe,
     *     supprime le job puis le remet à -1. Indirection imposée par les
     *     handlers .ui.qml.
     */
    property int pendingDeleteIndex: -1

    // ── EN: UE versions model ─────────────────────────────────────
    // ── FR: Modèle UE versions ────────────────────────────────────
    // EN: Filled dynamically from Tools → Unreal Engine / SettingsManager.
    // FR: Rempli dynamiquement depuis Tools → Unreal Engine / SettingsManager.
    /*
     * EN: UE version chips model. Empty at startup; rebuilt by
     *     MainScreen.syncEngineVersions() from the configured engines.
     * FR: Modèle des chips de versions UE. Vide au démarrage ; reconstruit par
     *     MainScreen.syncEngineVersions() depuis les moteurs configurés.
     */
    property ListModel ueVersions: ListModel {}

    /*
     * EN: Fixed list of target platforms. Win64 and Linux are checked by
     *     default; Mac/Android/iOS start unchecked.
     * FR: Liste fixe des plateformes cibles. Win64 et Linux sont cochées par
     *     défaut ; Mac/Android/iOS démarrent décochées.
     */
    property ListModel platforms: ListModel {
        ListElement {
            plat: "Win64"
            platChecked: true
        }
        ListElement {
            plat: "Linux"
            platChecked: true
        }
        ListElement {
            plat: "Mac"
            platChecked: false
        }
        ListElement {
            plat: "Android"
            platChecked: false
        }
        ListElement {
            plat: "iOS"
            platChecked: false
        }
    }

    // ── EN: Path aliases / browse buttons ──────────────────────────
    // ── FR: Alias chemins / boutons de parcours ────────────────────
    /*
     * EN: Path fields and their browse MouseAreas are aliased so MainScreen can
     *     read/write the paths and connect to the browse clicks.
     * FR: Les champs de chemin et leurs MouseArea « Browse » sont exposés en
     *     alias pour que MainScreen puisse lire/écrire les chemins et se
     *     connecter aux clics de parcours.
     */
    property alias browseBtnPluginPath: browseBtnPluginPath
    property alias pluginFilePath: pluginFilePath
    property alias browseBtnPluginDistPath: browseBtnPluginDistPath
    property alias pluginDistPath: pluginDistPath

    // ── EN: Metadata aliases ───────────────────────────────────────
    // ── FR: Alias métadonnées ──────────────────────────────────────
    /*
     * EN: Logical aliases hiding the concrete widgets: text inputs and combo
     *     indexes are manipulated as plain properties by the logic layer.
     * FR: Alias logiques masquant les widgets concrets : les champs texte et
     *     les index des combos sont manipulés comme de simples propriétés par
     *     la couche logique.
     */
    property alias pluginName: nameInput.text
    property alias pluginVersion: versionInput.text
    property alias buildProfileIndex: buildProfileBox.currentIndex
    property alias priorityIndex: priorityBox.currentIndex

    // ── EN: Packaging aliases ──────────────────────────────────────
    // ── FR: Alias packaging ────────────────────────────────────────
    /*
     * EN: Packaging checkboxes exposed as booleans (FAB, ZIP, clean
     *     Intermediate, clean Binaries, validation).
     * FR: Cases d'options de packaging exposées en booléens (FAB, ZIP, clean
     *     Intermediate, clean Binaries, validation).
     */
    property alias optFAB: opt1.checked
    property alias optZIP: opt2.checked
    property alias optCleanInter: opt3.checked
    property alias optCleanBin: opt4.checked
    property alias optValidation: opt5.checked

    // ── EN: Navigation alias ──────────────────────────────────────
    // ── FR: Alias navigation ──────────────────────────────────────
    // EN: Direct alias on the ListView selection index (-1 = no selection).
    // FR: Alias direct sur l'index de sélection de la ListView (-1 = aucune
    //     sélection).
    property alias currentJobIndex: jobListView.currentIndex

    // ── EN: Breakpoints ────────────────────────────────────────────
    // ── FR: Points de rupture ──────────────────────────────────────
    /*
     * EN: Responsive breakpoints used throughout the layout:
     *       wide    ≥ 1200 px — full spacing, PATHS cards side by side;
     *       medium  ≥ 1100 px — two-column metadata, subtitle visible;
     *       compact < 1100 px — sidebar collapses behind a toggle button.
     * FR: Points de rupture responsives utilisés dans toute la mise en page :
     *       wide    ≥ 1200 px — espacements complets, cartes PATHS côte à côte ;
     *       medium  ≥ 1100 px — métadonnées sur deux colonnes, sous-titre visible ;
     *       compact < 1100 px — la sidebar se replie derrière un bouton.
     */
    readonly property bool wide: width >= 1200
    readonly property bool medium: width >= 1100
    readonly property bool compact: width < 1100

    // EN: Sidebar visibility in compact mode only (ignored on wide screens).
    // FR: Visibilité de la sidebar en mode compact uniquement (ignorée sur
    //     grand écran).
    property bool sidebarOpen: false

    // EN: Raw queue model (BuildJobListModel) used for count and delegates.
    // FR: Modèle brut de la file (BuildJobListModel) utilisé pour le comptage et
    //     les délégués.
    property var pluginsInfo: buildQueue ? buildQueue.model : null
    // EN: Total job count, safe when buildQueue/model are not ready yet.
    // FR: Nombre total de jobs, sûr quand buildQueue/model ne sont pas prêts.
    readonly property int countTotal: buildQueue
                                      && buildQueue.model ? buildQueue.model.count : 0

    /*
     * EN: Aggregated counters exposed by the backend; each drives a colored
     *     pill (sidebar and stat card) and the success-rate card.
     * FR: Compteurs agrégés exposés par le backend ; chacun pilote une pill
     *     colorée (sidebar et stat card) et la carte du taux de succès.
     */
    readonly property int countBuilding: buildQueue ? buildQueue.countBuilding : 0
    readonly property int countQueued: buildQueue ? buildQueue.countQueued : 0
    readonly property int countDone: buildQueue ? buildQueue.countDone : 0
    readonly property int countFailed: buildQueue ? buildQueue.countFailed : 0
    readonly property int countPartial: buildQueue ? buildQueue.countPartial : 0

    // EN: COLOR
    // FR: COULEUR

    // ── EN: Palette ───────────────────────────────────────────────
    // ── FR: Palette ───────────────────────────────────────────────
    /*
     * EN: Local copy of the App.qml palette. Tokens are named by role rather
     *     than by hue so components can receive them as color properties.
     *     `cardHigh` is the highlighted card background (same value as
     *     panelHi) and `txtHint` is the lowest-contrast text/placeholder tone.
     * FR: Copie locale de la palette d'App.qml. Les jetons sont nommés par rôle
     *     plutôt que par teinte afin que les composants les reçoivent comme
     *     propriétés de couleur. `cardHigh` est le fond de carte surligné (même
     *     valeur que panelHi) et `txtHint` le ton de texte/placeholder au
     *     contraste le plus faible.
     */
    readonly property color bg: "#0d1017"
    readonly property color bgSoft: "#131820"
    readonly property color panel: "#181f2b"
    readonly property color panelHi: "#1e2636"
    readonly property color cardHigh: "#1e2636" // #081632
    readonly property color panelSoft: "#232e40"
    readonly property color line: "#2a3447"
    readonly property color lineSoft: "#344055"
    readonly property color accent: "#5aa9ff"
    readonly property color accentSoft: "#1b3450"
    readonly property color accentHov: "#3d8ef0"
    readonly property color green: "#39d08f"
    readonly property color greenSoft: "#153728"
    readonly property color amber: "#ffbe55"
    readonly property color amberSoft: "#3a2a10"
    readonly property color red: "#ff6d7a"
    readonly property color redSoft: "#421921"
    readonly property color txt: "#eef2fb"
    readonly property color txtSoft: "#b3bdd0"
    readonly property color txtDim: "#7f8aa1"
    readonly property color txtHint: "#3d4e66"

    // ── EN: Background ────────────────────────────────────────────
    // ── FR: Fond ──────────────────────────────────────────────────
    // EN: Base window background; all panels are drawn on top of it.
    // FR: Fond de fenêtre de base ; tous les panneaux sont dessinés par-dessus.
    Rectangle {
        anchors.fill: parent
        color: root.bg
    }

    // ════════════════════════════════════════════════════════════════
    // EN: ROOT LAYOUT
    // FR: MISE EN PAGE RACINE
    // ════════════════════════════════════════════════════════════════
    /*
     * EN: Two-column shell: fixed-width sidebar on the left (collapsible in
     *     compact mode) and the main column filling the rest.
     * FR: Coque à deux colonnes : sidebar de largeur fixe à gauche (repliable
     *     en mode compact) et colonne principale occupant le reste.
     */
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ════════════════════════════════════════════════════════════
        // EN: SIDEBAR
        // FR: BARRE LATÉRALE
        // ════════════════════════════════════════════════════════════
        /*
         * EN: Queue sidebar. Width is 308 px when docked, animates to 0 in
         *     compact mode when closed, and the border is removed when
         *     collapsed so no 1 px line remains visible.
         * FR: Sidebar de la file d'attente. Largeur de 308 px quand elle est
         *     ancrée, animée vers 0 en mode compact fermé, et bordure retirée
         *     lorsqu'elle est repliée pour ne laisser aucun filet visible.
         */
        Rectangle {
            id: sidebar
            Layout.preferredWidth: root.compact ? (root.sidebarOpen ? 308 : 0) : 308
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            color: root.bgSoft
            clip: true
            border.width: root.compact ? 0 : 1
            border.color: root.line

            /*
             * EN: Smooth open/close animation for the compact drawer.
             * FR: Animation fluide d'ouverture/fermeture du tiroir compact.
             */
            Behavior on Layout.preferredWidth {
                NumberAnimation {
                    duration: 180
                    easing.type: Easing.InOutQuad
                }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0
                // EN: Hide the whole content when the compact drawer is closed,
                //     avoiding invisible focusable children.
                // FR: Masque tout le contenu quand le tiroir compact est fermé,
                //     évitant des enfants focusables invisibles.
                visible: !root.compact || root.sidebarOpen

                // ── EN: Header card ─────────────────────────────────
                // ── FR: Carte d'en-tête ─────────────────────────────
                /*
                 * EN: Sidebar header card: icon + title, queue summary and a
                 *     wrapping row of count pills.
                 * FR: Carte d'en-tête de la sidebar : icône + titre, résumé de
                 *     la file et rangée de pills de comptage.
                 */
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: sbHdrInner.implicitHeight + 28
                    Layout.topMargin: 14
                    Layout.leftMargin: 14
                    Layout.rightMargin: 14
                    radius: 16
                    color: root.panel
                    border.color: root.line
                    border.width: 1

                    ColumnLayout {
                        id: sbHdrInner
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 12

                        // ── EN: Title ───────────────────────────────────────────
                        // ── FR: Titre ───────────────────────────────────────────
                        /*
                         * EN: Title row: rounded gear badge, "Build Queue" and a
                         *     dynamic subtitle showing the queue count with
                         *     correct singular/plural wording.
                         * FR: Rangée de titre : badge engrenage arrondi,
                         *     « Build Queue » et un sous-titre dynamique
                         *     affichant le nombre de jobs avec accord
                         *     singulier/pluriel.
                         */
                        RowLayout {
                            spacing: 10
                            Layout.fillWidth: true

                            Rectangle {
                                Layout.preferredWidth: 36
                                Layout.preferredHeight: 36
                                radius: 10
                                color: root.accentSoft
                                border.color: Qt.rgba(0.353, 0.663, 1.0, 0.35)
                                border.width: 1
                                Label {
                                    anchors.centerIn: parent
                                    text: "⚙"
                                    font.pixelSize: 16
                                    color: root.accent
                                }
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Label {
                                    text: "Build Queue"
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: root.txt
                                }
                                Label {
                                    font.pixelSize: 11
                                    color: root.txtDim
                                    text: !pluginsInfo || pluginsInfo.count
                                          === 0 ? "No jobs yet" : pluginsInfo.count
                                                  === 1 ? "1 job in queue" : pluginsInfo.count
                                                          + " jobs in queue"
                                }
                            }
                        }

                        // ── EN: Separator ─────────────────────────────────────
                        // ── FR: Séparateur ────────────────────────────────────
                        // EN: Separator hidden while the queue is empty.
                        // FR: Séparateur masqué tant que la file est vide.
                        Rectangle {
                            visible: pluginsInfo ? pluginsInfo.count > 0 : false
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.line
                        }

                        // ── EN: Dynamic pills ──────────────────────────────────
                        // ── FR: Pills dynamiques ───────────────────────────────
                        /*
                         * EN: Status pills, each visible only when its counter is
                         *     > 0. Colors mirror the global status palette; the
                         *     "building" dot pulses with an infinite opacity
                         *     animation while builds are running.
                         * FR: Pills de statut, chacune visible uniquement si son
                         *     compteur est > 0. Les couleurs reprennent la
                         *     palette globale ; le point « building » pulse via
                         *     une animation d'opacité infinie pendant les builds.
                         */
                        Flow {
                            visible: pluginsInfo ? pluginsInfo.count > 0 : false
                            Layout.fillWidth: true
                            spacing: 6

                            // EN: Building — animated dot
                            // FR: Building — point animé
                            Rectangle {
                                visible: buildQueue.countBuilding > 0
                                height: 24
                                radius: 12
                                width: sbBuildRow.implicitWidth + 18
                                color: root.greenSoft

                                RowLayout {
                                    id: sbBuildRow
                                    anchors.centerIn: parent
                                    spacing: 5

                                    Rectangle {
                                        Layout.preferredWidth: 6
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: root.green
                                        SequentialAnimation on opacity {
                                            running: buildQueue.countBuilding > 0
                                            loops: Animation.Infinite
                                            NumberAnimation {
                                                to: 0.2
                                                duration: 750
                                            }
                                            NumberAnimation {
                                                to: 1.0
                                                duration: 750
                                            }
                                        }
                                    }
                                    Label {
                                        text: buildQueue.countBuilding + " building"
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: root.green
                                    }
                                }
                            }

                            // EN: Queued
                            // FR: En file
                            Rectangle {
                                visible: buildQueue.countQueued > 0
                                height: 24
                                radius: 12
                                width: sbQueuedLbl.implicitWidth + 18
                                color: Qt.rgba(1, 1, 1, 0.05)
                                Label {
                                    id: sbQueuedLbl
                                    anchors.centerIn: parent
                                    text: buildQueue.countQueued + " queued"
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.txtSoft
                                }
                            }

                            // EN: Done
                            // FR: Terminé
                            Rectangle {
                                visible: buildQueue.countDone > 0
                                height: 24
                                radius: 12
                                width: sbDoneLbl.implicitWidth + 18
                                color: root.accentSoft
                                Label {
                                    id: sbDoneLbl
                                    anchors.centerIn: parent
                                    text: buildQueue.countDone + " done"
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.accent
                                }
                            }

                            // EN: Failed
                            // FR: Échoué
                            Rectangle {
                                visible: buildQueue.countFailed > 0
                                height: 24
                                radius: 12
                                width: sbFailedLbl.implicitWidth + 18
                                color: root.redSoft
                                Label {
                                    id: sbFailedLbl
                                    anchors.centerIn: parent
                                    text: buildQueue.countFailed + " failed"
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.red
                                }
                            }

                            // EN: Partial
                            // FR: Partiel
                            Rectangle {
                                visible: buildQueue.countPartial > 0
                                height: 24
                                radius: 12
                                width: sbPartialLbl.implicitWidth + 18
                                color: root.amberSoft
                                Label {
                                    id: sbPartialLbl
                                    anchors.centerIn: parent
                                    text: buildQueue.countPartial + " partial"
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.amber
                                }
                            }
                        }
                    }
                }

                Label {
                    text: "Current jobs"
                    /*
                     * EN: Section caption above the queue list, hidden when the
                     *     empty state is shown instead.
                     * FR: Légende de section au-dessus de la liste, masquée
                     *     quand l'état vide est affiché à la place.
                     */
                    font.pixelSize: 11
                    font.bold: true
                    color: root.txtSoft
                    Layout.topMargin: 14
                    Layout.leftMargin: 18
                    visible: pluginsInfo ? pluginsInfo.count > 0 : false
                }

                // ── EN: Queue list ──────────────────────────────────
                // ── FR: Liste de la file ────────────────────────────
                /*
                 * EN: Scrollable list of job cards. reuseItems keeps scrolling
                 *     cheap for long queues; StopAtBounds avoids the elastic
                 *     overscroll on desktop.
                 * FR: Liste défilante des cartes de jobs. reuseItems garde le
                 *     défilement économique pour les longues files ;
                 *     StopAtBounds évite le rebond élastique sur desktop.
                 */
                ListView {
                    id: jobListView
                    visible: pluginsInfo ? pluginsInfo.count > 0 : false
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 10
                    spacing: 8
                    clip: true
                    reuseItems: true
                    boundsBehavior: Flickable.StopAtBounds

                    model: pluginsInfo

                    delegate: BuildJobCardForm {
                        id: cardDelegate
                        width: ListView.view.width

                        /*
                         * EN: Model role bindings (job identity, status, options
                         *     and the preformatted CSV strings for UE versions
                         *     and platforms).
                         * FR: Bindings sur les rôles du modèle (identité du job,
                         *     statut, options et chaînes CSV préformatées pour
                         *     les versions UE et les plateformes).
                         */
                        jobName: model.name
                        jobMeta: model.meta
                        jobStatus: model.status
                        jobProgress: model.progress
                        jobMessage: model.message
                        jobVersion: model.version
                        jobBuildProfile: model.buildProfile
                        jobPriority: model.priority

                        // EN: AFTER — simple binding on a C++ string
                        // FR: APRÈS — simple binding sur un string C++
                        // EN: The backend already joins the lists into strings,
                        //     so the card only has to split/display them.
                        // FR: Le backend joint déjà les listes en chaînes, la
                        //     carte n'a donc qu'à les découper/afficher.
                        jobUEVersions: model.ueVersionsStr
                        jobPlatforms: model.platformsStr

                        // EN: Bind the colors to the sidebar root
                        // FR: Binder les couleurs sur le root de la sidebar
                        /*
                         * EN: Theme injection: the card has no global palette,
                         *     every color is passed explicitly from the form.
                         * FR: Injection du thème : la carte n'a pas de palette
                         *     globale, chaque couleur lui est passée explicitement.
                         */
                        colorAccent: root.accent
                        colorAccentSoft: root.accentSoft
                        colorGreen: root.green
                        colorGreenSoft: root.greenSoft
                        colorRed: root.red
                        colorRedSoft: root.redSoft

                        // EN: highlight if this is the selected job
                        // FR: highlight si c'est le job sélectionné
                        // EN: Selected card uses the elevated panel color.
                        // FR: La carte sélectionnée utilise la couleur de panneau
                        //     surélevée.
                        colorPanel: jobListView.currentIndex == index ? root.cardHigh : root.panel

                        colorPanelHi: root.cardHigh
                        colorLine: root.line
                        colorTxt: root.txt
                        colorTxtSoft: root.txtSoft
                        colorTxtDim: root.txtDim

                        /*
                         * EN: Card interactions are routed back to the form
                         *     because .ui.qml handlers cannot contain logic:
                         *     a click selects the row, a delete request stages
                         *     the index for MainScreen.
                         * FR: Les interactions de la carte sont renvoyées au
                         *     formulaire car les handlers .ui.qml ne peuvent pas
                         *     contenir de logique : un clic sélectionne la
                         *     ligne, une demande de suppression prépare l'index
                         *     pour MainScreen.
                         */
                        Connections {
                            target: cardDelegate
                            function onClicked() {
                                jobListView.currentIndex = index
                            }
                            function onDeleteRequested() {
                                root.pendingDeleteIndex = index
                            }
                        }
                    }
                }

                // ── EN: Empty state ──────────────────────────────────────────
                // ── FR: État vide ────────────────────────────────────────────
                /*
                 * EN: Placeholder shown when the queue has no job: dashed-looking
                 *     "+" badge and two lines of guidance, centered.
                 * FR: Placeholder affiché quand la file est vide : badge « + »
                 *     et deux lignes d'aide, centrés.
                 */
                Item {
                    visible: pluginsInfo ? pluginsInfo.count === 0 : true
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            radius: 14
                            color: root.panelSoft
                            border.color: root.line
                            border.width: 1
                            Label {
                                anchors.centerIn: parent
                                text: "+"
                                font.pixelSize: 26
                                font.bold: true
                                color: root.txtDim
                            }
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "No jobs yet"
                            font.pixelSize: 13
                            font.bold: true
                            color: root.txtSoft
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Create your first build"
                            font.pixelSize: 11
                            color: root.txtDim
                        }
                    }
                }
            }
        }

        // ════════════════════════════════════════════════════════════
        // EN: MAIN AREA
        // FR: ZONE PRINCIPALE
        // ════════════════════════════════════════════════════════════
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ── EN: Top bar ─────────────────────────────────────────
            // ── FR: Barre supérieure ────────────────────────────────
            /*
             * EN: Fixed 72 px header above the editor: optional compact-mode
             *     queue toggle, product identity and two compatibility badges.
             * FR: En-tête fixe de 72 px au-dessus de l'éditeur : bascule de file
             *     en mode compact, identité du produit et deux badges de
             *     compatibilité.
             */
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 72
                color: root.bgSoft

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: root.line
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.wide ? 28 : 18
                    anchors.rightMargin: root.wide ? 28 : 18
                    spacing: 14

                    Button {
                        id: sidebarToggleButton
                        /*
                         * EN: Compact-only toggle: its text mirrors the drawer
                         *     state. The click is handled by a Connections block
                         *     at the end of the file.
                         * FR: Bascule réservée au mode compact : son texte reflète
                         *     l'état du tiroir. Le clic est traité par un bloc
                         *     Connections en fin de fichier.
                         */
                        visible: root.compact
                        text: root.sidebarOpen ? "Hide Queue" : "Show Queue"
                        background: Rectangle {
                            radius: 12
                            color: parent.down ? root.panelSoft : root.panel
                            border.color: root.lineSoft
                            border.width: 1
                        }
                        contentItem: Label {
                            text: parent.text
                            font.pixelSize: 12
                            font.bold: true
                            color: root.txt
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: 10
                        color: root.accentSoft
                        border.color: Qt.rgba(0.353, 0.663, 1.0, 0.4)
                        border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: "⚙"
                            font.pixelSize: 16
                            color: root.accent
                        }
                    }

                    ColumnLayout {
                        spacing: 2
                        /*
                         * EN: Product title (shrinks below the medium breakpoint)
                         *     and subtitle hidden in compact mode.
                         * FR: Titre du produit (réduit sous le point medium) et
                         *     sous-titre masqué en mode compact.
                         */
                        Label {
                            text: "Plugin Builder Next Gen"
                            font.pixelSize: root.medium ? 18 : 15
                            font.bold: true
                            color: root.txt
                        }
                        Label {
                            text: "Create, queue and build multiple plugins from a single screen"
                            font.pixelSize: 12
                            color: root.txtDim
                            visible: root.medium
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    /*
                     * EN: Static badges: "Mecanes" (green, community/studio tag)
                     *     and "Unreal Engine" (blue, target engine). The first is
                     *     hidden in compact mode, the second always visible.
                     * FR: Badges statiques : « Mecanes » (vert, tag
                     *     communauté/studio) et « Unreal Engine » (bleu, moteur
                     *     cible). Le premier est masqué en mode compact, le second
                     *     toujours visible.
                     */
                    Rectangle {
                        visible: root.medium
                        Layout.preferredWidth: mecanesLbl.implicitWidth + 20
                        Layout.preferredHeight: 30
                        radius: 15
                        color: root.greenSoft
                        border.color: Qt.rgba(0.224, 0.816, 0.561, 0.30)
                        border.width: 1
                        Label {
                            id: mecanesLbl
                            anchors.centerIn: parent
                            text: "Mecanes"
                            font.pixelSize: 11
                            font.bold: true
                            color: root.green
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: unrealLbl.implicitWidth + 20
                        Layout.preferredHeight: 30
                        radius: 15
                        color: root.accentSoft
                        border.color: Qt.rgba(0.353, 0.663, 1.0, 0.28)
                        border.width: 1
                        Label {
                            id: unrealLbl
                            anchors.centerIn: parent
                            text: "Unreal Engine"
                            font.pixelSize: 11
                            font.bold: true
                            color: root.accent
                        }
                    }
                }
            }

            // ── EN: Scrollable form ──────────────────────────────────
            // ── FR: Formulaire défilant ──────────────────────────────
            /*
             * EN: Editor form. Its preferred height is the intrinsic content
             *     height, capped so the log panel below keeps at least ~240 px
             *     (window height minus the 72 px top bar and that reserve).
             * FR: Formulaire éditable. Sa hauteur préférée est la hauteur
             *     intrinsèque du contenu, plafonnée pour laisser au moins
             *     ~240 px au panneau de log (hauteur fenêtre moins la top bar de
             *     72 px et cette réserve).
             */
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Layout.preferredHeight: contentHeight
                Layout.maximumHeight: root.height - 72 - 240
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: parent.width
                    spacing: 0

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: root.wide ? 28 : 18
                        Layout.rightMargin: root.wide ? 28 : 18
                        Layout.topMargin: 22
                        Layout.bottomMargin: 0
                        spacing: 22

                        // EN: BANNER
                        // FR: BANDEAU
                        /*
                         * EN: Context banner shown only when a job is selected:
                         *     amber when the job is still editable, blue when the
                         *     form is read-only. The close button clears the
                         *     ListView selection.
                         * FR: Bandeau de contexte affiché seulement si un job est
                         *     sélectionné : ambre quand le job reste éditable,
                         *     bleu quand le formulaire est en lecture seule. Le
                         *     bouton Fermer efface la sélection de la ListView.
                         */
                        Rectangle {
                            visible: root.viewingJob
                            //visible: true
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            radius: 8
                            color: root.viewingEditable ? root.amberSoft : root.accentSoft
                            border.color: root.viewingEditable ? root.amber : root.accent
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8

                                Label {
                                    text: root.viewingEditable ? "✏  Queued job selected — you can edit and save" : "👁  Read-only — job in progress or completed"
                                    font.pixelSize: 11
                                    color: root.viewingEditable ? root.amber : root.accent
                                    Layout.fillWidth: true
                                }

                                // EN: Button to deselect
                                // FR: Bouton pour désélectionner
                                MouseArea {
                                    id: closeJobButton
                                    Layout.preferredWidth: closeLabel.implicitWidth
                                    Layout.preferredHeight: closeLabel.implicitHeight
                                    cursorShape: Qt.PointingHandCursor

                                    Label {
                                        id: closeLabel
                                        text: "✕ Fermer"
                                        font.pixelSize: 11
                                        color: root.accent
                                    }
                                }
                            }
                        }

                        // ── EN: STAT CARDS ──────────────────────────────────────────
                        // ── FR: CARTES DE STATUT ────────────────────────────────────
                        /*
                         * EN: Three summary cards between the banner and the
                         *     form. They switch between "selected job" and "queue
                         *     global" modes depending on root.viewingJob.
                         * FR: Trois cartes de synthèse entre le bandeau et le
                         *     formulaire. Elles basculent entre mode « job
                         *     sélectionné » et « file globale » selon
                         *     root.viewingJob.
                         */
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            // ════════════════════════════════════════════════════════
                            // EN: CARD 1 — Job status / Global queue
                            // FR: CARTE 1 — Statut job / Queue globale
                            // ════════════════════════════════════════════════════════
                            /*
                             * EN: Card height follows its content. The border takes
                             *     the job status color (40% alpha) when a job is
                             *     selected, otherwise the neutral line color.
                             * FR: La hauteur de la carte suit son contenu. La
                             *     bordure prend la couleur du statut (alpha 40 %)
                             *     quand un job est sélectionné, sinon la couleur de
                             *     ligne neutre.
                             */
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: c1Inner.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.width: 1
                                border.color: root.viewingJob ? Qt.rgba(
                                                                    root.displayStatusColor.r,
                                                                    root.displayStatusColor.g,
                                                                    root.displayStatusColor.b,
                                                                    0.4) : root.line

                                Behavior on border.color {
                                    ColorAnimation {
                                        duration: 200
                                    }
                                }

                                ColumnLayout {
                                    id: c1Inner
                                    // EN: Aligns to the top
                                    // FR: Aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ───────────────────────────────────
                                    // ── FR: Titre ───────────────────────────────────
                                    /*
                                     * EN: In job mode the title is the job name and
                                     *     is colored by status; in queue mode it is
                                     *     the neutral caption "Queue".
                                     * FR: En mode job le titre est le nom du job,
                                     *     coloré selon le statut ; en mode file
                                     *     c'est la légende neutre « Queue ».
                                     */
                                    Label {
                                        text: root.viewingJob ? root.displayJobName : "Queue"
                                        font.pixelSize: 11
                                        font.bold: root.viewingJob
                                        color: root.viewingJob ? root.displayStatusColor : root.txtDim
                                    }

                                    // ── EN: Main value ───────────────────────────────
                                    // ── FR: Valeur principale ────────────────────────
                                    /*
                                     * EN: Big value: localized status label in job
                                     *     mode, queue cardinality otherwise. The
                                     *     pulsing dot is visible only while something
                                     *     is building.
                                     * FR: Grande valeur : libellé de statut en mode
                                     *     job, cardinalité de la file sinon. Le point
                                     *     pulsant n'est visible que pendant un build.
                                     */
                                    RowLayout {
                                        spacing: 10

                                        Label {
                                            text: root.viewingJob ? root.displayStatusLabel : (!pluginsInfo || pluginsInfo.count === 0) ? "Empty" : pluginsInfo.count === 1 ? "1 job" : pluginsInfo.count + " jobs"
                                            font.pixelSize: 20
                                            font.bold: true
                                            color: root.viewingJob ? root.displayStatusColor : root.txt
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 200
                                                }
                                            }
                                        }

                                        // EN: Animated dot while building
                                        // FR: Dot animé si building
                                        /*
                                         * EN: Infinite 2-step opacity pulse
                                         *     (750 ms down, 750 ms up) used as a
                                         *     lightweight activity indicator.
                                         * FR: Pulsation d'opacité infinie en deux
                                         *     étapes (750 ms descente, 750 ms
                                         *     remontée) comme indicateur d'activité.
                                         */
                                        Rectangle {
                                            visible: root.viewingJob ? root.displayJobStatus === "building" : root.countBuilding > 0
                                            Layout.preferredWidth: 8
                                            Layout.preferredHeight: 8
                                            radius: 4
                                            color: root.green
                                            Layout.alignment: Qt.AlignVCenter
                                            SequentialAnimation on opacity {
                                                running: parent.visible
                                                loops: Animation.Infinite
                                                NumberAnimation {
                                                    to: 0.15
                                                    duration: 750
                                                }
                                                NumberAnimation {
                                                    to: 1.0
                                                    duration: 750
                                                }
                                            }
                                        }
                                    }

                                    // ── EN: Progress bar (job mode) ──────────────────
                                    // ── FR: Barre de progression (mode job) ──────────
                                    /*
                                     * EN: Track (dark) + fill (status color) whose
                                     *     width is the percentage of
                                     *     displayJobProgress; width animates over
                                     *     350 ms so progress ticks feel smooth.
                                     * FR: Rail (sombre) + remplissage (couleur de
                                     *     statut) dont la largeur vaut le pourcentage
                                     *     de displayJobProgress ; la largeur s'anime
                                     *     sur 350 ms pour lisser les incréments.
                                     */
                                    Rectangle {
                                        visible: root.viewingJob
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: root.bgSoft

                                        Rectangle {
                                            width: parent.width * (root.displayJobProgress / 100)
                                            height: parent.height
                                            radius: 3
                                            color: root.displayProgressBarColor
                                            Behavior on width {
                                                NumberAnimation {
                                                    duration: 350
                                                    easing.type: Easing.OutCubic
                                                }
                                            }
                                        }
                                    }

                                    // ── EN: Message / % (job mode) ───────────────────
                                    // ── FR: Message / % (mode job) ───────────────────
                                    /*
                                     * EN: Current build message (elided on the left)
                                     *     and numeric percentage on the right.
                                     * FR: Message de build courant (élidé à gauche)
                                     *     et pourcentage numérique à droite.
                                     */
                                    RowLayout {
                                        visible: root.viewingJob
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Label {
                                            text: root.displayJobMessage
                                            font.pixelSize: 10
                                            color: root.txtSoft
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                        Label {
                                            text: root.displayJobProgress + "%"
                                            font.pixelSize: 10
                                            font.bold: true
                                            color: root.txtSoft
                                        }
                                    }

                                    // ── EN: Global pills (queue mode) ─────────────────
                                    // ── FR: Pills globales (mode queue) ───────────────
                                    /*
                                     * EN: Compact queue composition shown only when
                                     *     no job is selected; the hint label appears
                                     *     when the queue is completely empty.
                                     * FR: Composition compacte de la file affichée
                                     *     seulement si aucun job n'est sélectionné ;
                                     *     le libellé d'aide apparaît quand la file est
                                     *     totalement vide.
                                     */
                                    Flow {
                                        visible: !root.viewingJob
                                        Layout.fillWidth: true
                                        spacing: 5

                                        Rectangle {
                                            visible: root.countBuilding > 0
                                            height: 20
                                            radius: 10
                                            width: p1Lbl.implicitWidth + 14
                                            color: root.greenSoft
                                            Label {
                                                id: p1Lbl
                                                anchors.centerIn: parent
                                                text: root.countBuilding + " building"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.green
                                            }
                                        }
                                        Rectangle {
                                            visible: root.countQueued > 0
                                            height: 20
                                            radius: 10
                                            width: p2Lbl.implicitWidth + 14
                                            color: Qt.rgba(1, 1, 1, 0.05)
                                            Label {
                                                id: p2Lbl
                                                anchors.centerIn: parent
                                                text: root.countQueued + " queued"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                        }
                                        Rectangle {
                                            visible: root.countDone > 0
                                            height: 20
                                            radius: 10
                                            width: p3Lbl.implicitWidth + 14
                                            color: root.accentSoft
                                            Label {
                                                id: p3Lbl
                                                anchors.centerIn: parent
                                                text: root.countDone + " done"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.accent
                                            }
                                        }
                                        Rectangle {
                                            visible: root.countFailed > 0
                                            height: 20
                                            radius: 10
                                            width: p4Lbl.implicitWidth + 14
                                            color: root.redSoft
                                            Label {
                                                id: p4Lbl
                                                anchors.centerIn: parent
                                                text: root.countFailed + " failed"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.red
                                            }
                                        }
                                        Label {
                                            visible: !pluginsInfo
                                                     || pluginsInfo.count === 0
                                            text: "Add your first job below"
                                            font.pixelSize: 10
                                            color: root.txtHint
                                        }
                                    }
                                }
                            }

                            // ════════════════════════════════════════════════════════
                            // EN: CARD 2 — Job targets / Global success rate
                            // FR: CARTE 2 — Targets job / Taux de succès global
                            // ════════════════════════════════════════════════════════
                            /*
                             * EN: Job mode lists platforms, build profile and
                             *     priority of the selected job; queue mode shows the
                             *     global success rate with a proportional bar.
                             * FR: Le mode job liste les plateformes, le profil de
                             *     build et la priorité du job sélectionné ; le mode
                             *     file affiche le taux de succès global avec une
                             *     barre proportionnelle.
                             */
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: c2Inner.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: c2Inner
                                    // EN: Aligns to the top
                                    // FR: Aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ───────────────────────────────────
                                    // ── FR: Titre ───────────────────────────────────
                                    Label {
                                        text: root.viewingJob ? "Targets" : "Success rate"
                                        font.pixelSize: 11
                                        color: root.txtDim
                                    }

                                    // ── EN: Job mode: version + platform + profile ───
                                    // ── FR: Mode job : version + platform + profile ──
                                    /*
                                     * EN: Job mode block. Values are read from the
                                     *     selected card delegate (jobPlatforms,
                                     *     jobBuildProfile, jobPriority), so they stay
                                     *     in sync with the queue without extra model
                                     *     plumbing.
                                     * FR: Bloc mode job. Les valeurs sont lues sur le
                                     *     délégué de la carte sélectionnée
                                     *     (jobPlatforms, jobBuildProfile,
                                     *     jobPriority), ce qui les garde synchrones
                                     *     avec la file sans câblage modèle
                                     *     supplémentaire.
                                     */
                                    ColumnLayout {
                                        visible: root.viewingJob
                                        spacing: 8

                                        // EN: Platforms
                                        // FR: Plateformes
                                        /*
                                         * EN: Platform row. The small "—" badge is a
                                         *     monospace label placeholder, not a data
                                         *     value; the actual platform list comes
                                         *     from the selected card.
                                         * FR: Rangée plateformes. Le petit badge
                                         *     « — » est un repère de libellé
                                         *     monospace, pas une donnée ; la liste
                                         *     réelle vient de la carte sélectionnée.
                                         */
                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                Layout.preferredWidth: 26
                                                Layout.preferredHeight: 18
                                                radius: 5
                                                color: root.panelSoft
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "—"
                                                    font.pixelSize: 9
                                                    font.bold: true
                                                    color: root.txtSoft
                                                    font.family: "Consolas"
                                                }
                                            }
                                            Label {
                                                text: jobListView.currentItem ? jobListView.currentItem.jobPlatforms : "—"
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: root.txt
                                                font.family: "Consolas"
                                            }
                                        }

                                        // EN: Build profile + Priority
                                        // FR: Profil de build + Priorité
                                        ColumnLayout {
                                            spacing: 6

                                            // EN: Build profile
                                            // FR: Profil de build
                                            // EN: Read-only row showing the
                                            //     selected job's build profile
                                            //     (label badge + value).
                                            // FR: Rangée en lecture seule affichant
                                            //     le profil de build du job
                                            //     sélectionné (badge + valeur).
                                            RowLayout {
                                                spacing: 8
                                                Rectangle {
                                                    Layout.preferredWidth: 26
                                                    Layout.preferredHeight: 18
                                                    radius: 5
                                                    color: root.panelSoft
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: "—"
                                                        font.pixelSize: 9
                                                        font.bold: true
                                                        color: root.txtDim
                                                        font.family: "Consolas"
                                                    }
                                                }
                                                Label {
                                                    text: jobListView.currentItem ? jobListView.currentItem.jobBuildProfile : "—"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    font.family: "Consolas"
                                                }
                                            }

                                            // EN: Priority
                                            // FR: Priorité
                                            /*
                                             * EN: Priority row: the "PX" badge and the
                                             *     value share displayPriorityColor*
                                             *     tokens, so Urgent turns red and High
                                             *     amber.
                                             * FR: Rangée priorité : le badge « PX » et
                                             *     la valeur partagent les jetons
                                             *     displayPriorityColor*, Urgent devient
                                             *     donc rouge et High ambre.
                                             */
                                            RowLayout {
                                                spacing: 8
                                                Rectangle {
                                                    Layout.preferredWidth: 26
                                                    Layout.preferredHeight: 18
                                                    radius: 5
                                                    color: root.displayPriorityColorSoft
                                                    Behavior on color {
                                                        ColorAnimation {
                                                            duration: 150
                                                        }
                                                    }
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: "PX"
                                                        font.pixelSize: 9
                                                        font.bold: true
                                                        font.family: "Consolas"
                                                        color: root.displayPriorityColor
                                                        Behavior on color {
                                                            ColorAnimation {
                                                                duration: 150
                                                            }
                                                        }
                                                    }
                                                }
                                                Label {
                                                    text: root.displayJobPriority
                                                          !== "" ? root.displayJobPriority : "—"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    font.family: "Consolas"
                                                    color: jobListView.currentItem ? (jobListView.currentItem.jobPriority === "Urgent" ? root.red : jobListView.currentItem.jobPriority === "High" ? root.amber : root.txt) : root.txt
                                                    Behavior on color {
                                                        ColorAnimation {
                                                            duration: 150
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // ── EN: Global mode: success rate ────────────────
                                    // ── FR: Mode global : taux de succès ─────────────
                                    /*
                                     * EN: Queue mode: success rate = done / (done +
                                     *     failed). Both the percentage and the bar
                                     *     handle the zero-denominator case ("—" /
                                     *     empty bar), and the bar animates over
                                     *     400 ms.
                                     * FR: Mode file : taux de succès = done / (done +
                                     *     failed). Le pourcentage et la barre gèrent
                                     *     le dénominateur nul (« — » / barre vide), et
                                     *     la barre s'anime sur 400 ms.
                                     */
                                    ColumnLayout {
                                        visible: !root.viewingJob
                                        spacing: 6

                                        Label {
                                            text: (root.countDone + root.countFailed)
                                                  > 0 ? Math.round(
                                                            root.countDone / (root.countDone + root.countFailed) * 100) + "%" : "—"
                                            font.pixelSize: 20
                                            font.bold: true
                                            color: root.countFailed
                                                   > 0 ? root.amber : root.countDone
                                                         > 0 ? root.green : root.txtDim
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 5
                                            radius: 3
                                            color: root.bgSoft
                                            Rectangle {
                                                width: (root.countDone + root.countFailed) > 0 ? parent.width * root.countDone / (root.countDone + root.countFailed) : 0
                                                height: parent.height
                                                radius: 3
                                                color: root.countFailed
                                                       > 0 ? root.amber : root.green
                                                Behavior on width {
                                                    NumberAnimation {
                                                        duration: 400
                                                        easing.type: Easing.OutCubic
                                                    }
                                                }
                                            }
                                        }

                                        Label {
                                            text: (root.countDone + root.countFailed)
                                                  === 0 ? "No builds completed yet" : root.countDone
                                                          + " succeeded  ·  "
                                                          + root.countFailed + " failed"
                                            font.pixelSize: 10
                                            color: root.txtSoft
                                        }
                                    }
                                }
                            }

                            // ════════════════════════════════════════════════════════
                            // EN: CARD 3 — Packaging (synced with the job or the form)
                            // FR: CARTE 3 — Packaging (synchronisé avec le job ou le form)
                            // ════════════════════════════════════════════════════════
                            /*
                             * EN: Mirrors the five packaging toggles of the form
                             *     (or of the selected job, since the aliases point
                             *     to the checkboxes). Shows a count out of 5 and one
                             *     colored chip per option.
                             * FR: Reflète les cinq options de packaging du
                             *     formulaire (ou du job sélectionné, puisque les
                             *     alias pointent vers les cases). Affiche un compte
                             *     sur 5 et une chip colorée par option.
                             */
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: c3Inner.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: c3Inner
                                    // EN: Aligns to the top
                                    // FR: Aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ───────────────────────────────────
                                    // ── FR: Titre ───────────────────────────────────
                                    /*
                                     * EN: Title row: "Packaging" and, when a job is
                                     *     selected, the plugin version prefixed with
                                     *     a middle dot.
                                     * FR: Rangée de titre : « Packaging » et, quand
                                     *     un job est sélectionné, la version du plugin
                                     *     préfixée d'un point médian.
                                     */
                                    RowLayout {
                                        spacing: 6
                                        Label {
                                            text: "Packaging"
                                            font.pixelSize: 11
                                            color: root.txtDim
                                        }
                                        Label {
                                            text: root.viewingJob
                                                  && root.displayJobVersion
                                                  !== "" ? "· " + root.displayJobVersion : ""
                                            font.pixelSize: 11
                                            color: root.txtHint
                                            visible: root.viewingJob
                                                     && jobListView.currentItem !== null
                                        }
                                    }

                                    // ── EN: Active count ─────────────────────────────
                                    // ── FR: Compte actifs ────────────────────────────
                                    /*
                                     * EN: "N / 5 active": each boolean alias
                                     *     contributes 1 when checked, 0 otherwise.
                                     * FR: « N / 5 active » : chaque alias booléen
                                     *     contribue 1 si coché, 0 sinon.
                                     */
                                    Label {
                                        text: (root.optFAB ? 1 : 0) + (root.optZIP ? 1 : 0)
                                              + (root.optCleanInter ? 1 : 0)
                                              + (root.optCleanBin ? 1 : 0)
                                              + (root.optValidation ? 1 : 0) + " / 5 active"
                                        font.pixelSize: 20
                                        font.bold: true
                                        color: root.txt
                                    }

                                    // ── EN: 5 chips ──────────────────────────────────
                                    // ── FR: 5 chips ──────────────────────────────────
                                    /*
                                     * EN: One chip per packaging option: FAB and ZIP
                                     *     use the accent (blue) family, cleanup
                                     *     options use green, validation uses amber.
                                     *     Each chip is a rounded Rectangle sized to its
                                     *     label, with animated background/text colors.
                                     * FR: Une chip par option de packaging : FAB et
                                     *     ZIP utilisent la famille accent (bleu), les
                                     *     options de nettoyage le vert, la validation
                                     *     l'ambre. Chaque chip est un Rectangle arrondi
                                     *     dimensionné sur son libellé, avec couleurs de
                                     *     fond/texte animées.
                                     */
                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 5

                                        Rectangle {
                                            height: 20
                                            radius: 10
                                            width: cFAB.implicitWidth + 14
                                            color: root.optFAB ? root.accentSoft : Qt.rgba(
                                                                     1,
                                                                     1, 1, 0.04)
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 150
                                                }
                                            }
                                            Label {
                                                id: cFAB
                                                anchors.centerIn: parent
                                                text: "FAB"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.optFAB ? root.accent : root.txtHint
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 150
                                                    }
                                                }
                                            }
                                        }
                                        Rectangle {
                                            height: 20
                                            radius: 10
                                            width: cZIP.implicitWidth + 14
                                            color: root.optZIP ? root.accentSoft : Qt.rgba(
                                                                     1,
                                                                     1, 1, 0.04)
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 150
                                                }
                                            }
                                            Label {
                                                id: cZIP
                                                anchors.centerIn: parent
                                                text: "ZIP"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.optZIP ? root.accent : root.txtHint
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 150
                                                    }
                                                }
                                            }
                                        }
                                        Rectangle {
                                            height: 20
                                            radius: 10
                                            width: cCI.implicitWidth + 14
                                            color: root.optCleanInter ? root.greenSoft : Qt.rgba(
                                                                            1,
                                                                            1,
                                                                            1,
                                                                            0.04)
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 150
                                                }
                                            }
                                            Label {
                                                id: cCI
                                                anchors.centerIn: parent
                                                text: "Clean Inter."
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.optCleanInter ? root.green : root.txtHint
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 150
                                                    }
                                                }
                                            }
                                        }
                                        Rectangle {
                                            height: 20
                                            radius: 10
                                            width: cCB.implicitWidth + 14
                                            color: root.optCleanBin ? root.greenSoft : Qt.rgba(
                                                                          1, 1,
                                                                          1,
                                                                          0.04)
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 150
                                                }
                                            }
                                            Label {
                                                id: cCB
                                                anchors.centerIn: parent
                                                text: "Clean Bin."
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.optCleanBin ? root.green : root.txtHint
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 150
                                                    }
                                                }
                                            }
                                        }
                                        Rectangle {
                                            height: 20
                                            radius: 10
                                            width: cVal.implicitWidth + 14
                                            color: root.optValidation ? root.amberSoft : Qt.rgba(
                                                                            1,
                                                                            1,
                                                                            1,
                                                                            0.04)
                                            Behavior on color {
                                                ColorAnimation {
                                                    duration: 150
                                                }
                                            }
                                            Label {
                                                id: cVal
                                                anchors.centerIn: parent
                                                text: "Validate"
                                                font.pixelSize: 9
                                                font.bold: true
                                                color: root.optValidation ? root.amber : root.txtHint
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 150
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: PATHS ───────────────────────────────
                        // ── FR: CHEMINS ─────────────────────────────
                        /*
                         * EN: PATHS section: two cards (plugin source file and
                         *     distribution folder) laid out side by side on wide
                         *     screens, stacked otherwise. Each card has a read-only
                         *     path field with a browse button.
                         * FR: Section PATHS : deux cartes (fichier plugin source et
                         *     dossier de distribution) côte à côte sur grand écran,
                         *     empilées sinon. Chaque carte a un champ de chemin en
                         *     lecture seule avec un bouton de parcours.
                         */
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: "PATHS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 14

                                /*
                                 * EN: Card 1 — plugin source. Width is half of the
                                 *     flow minus the 14 px gap when wide, full width
                                 *     otherwise; height follows the inner column.
                                 * FR: Carte 1 — plugin source. Largeur = moitié du
                                 *     flux moins l'écart de 14 px en mode large,
                                 *     pleine largeur sinon ; hauteur selon la
                                 *     colonne interne.
                                 */
                                Rectangle {
                                    width: root.wide ? (parent.width - 14) / 2 : parent.width
                                    height: pc1.implicitHeight + 28
                                    radius: 18
                                    color: root.panel
                                    border.color: root.line
                                    border.width: 1
                                    ColumnLayout {
                                        id: pc1
                                        anchors.fill: parent
                                        anchors.margins: 16
                                        spacing: 14
                                        ColumnLayout {
                                            spacing: 3
                                            Label {
                                                text: "Plugin source"
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: "Choose your .uplugin file"
                                                font.pixelSize: 12
                                                color: root.txtDim
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Label {
                                                text: "Source file (.uplugin)"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 10
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: 40
                                                    radius: 12
                                                    color: root.bgSoft
                                                    /*
                                                     * EN: Field border highlights on
                                                     *     hover or while the TextInput
                                                     *     has focus (read-only inputs can
                                                     *     still take focus).
                                                     * FR: La bordure du champ s'illumine
                                                     *     au survol ou quand le TextInput a
                                                     *     le focus (un champ lecture seule
                                                     *     peut quand même recevoir le
                                                     *     focus).
                                                     */
                                                    border.width: 1
                                                    border.color: pf1Hov.hovered
                                                                  || pluginFilePath.activeFocus ? root.accent : root.lineSoft
                                                    Behavior on border.color {
                                                        ColorAnimation {
                                                            duration: 100
                                                        }
                                                    }
                                                    HoverHandler {
                                                        id: pf1Hov
                                                    }
                                                    RowLayout {
                                                        anchors.fill: parent
                                                        anchors.leftMargin: 12
                                                        anchors.rightMargin: 12
                                                        spacing: 8
                                                        Label {
                                                            text: "📁"
                                                            font.pixelSize: 11
                                                            color: root.txtHint
                                                        }
                                                        TextInput {
                                                            /*
                                                             * EN: Read-only path
                                                             *     display. Editing is
                                                             *     impossible by design;
                                                             *     the Browse button fills
                                                             *     it.
                                                             * FR: Affichage du chemin en
                                                             *     lecture seule. L'édition
                                                             *     est impossible par
                                                             *     conception ; le bouton
                                                             *     Browse le remplit.
                                                             */
                                                            id: pluginFilePath
                                                            Layout.fillWidth: true
                                                            font.pixelSize: 12
                                                            font.family: "Consolas"
                                                            color: root.txt
                                                            readOnly: true
                                                            clip: true
                                                            Text {
                                                                anchors.fill: parent
                                                                /*
                                                                 * EN: Placeholder
                                                                 *     overlay, shown only
                                                                 *     while the TextInput is
                                                                 *     empty.
                                                                 * FR: Superposition de
                                                                 *     placeholder, visible
                                                                 *     uniquement tant que le
                                                                 *     TextInput est vide.
                                                                 */
                                                                text: "Select your .uplugin source file…"
                                                                color: root.txtHint
                                                                font.pixelSize: 12
                                                                font.family: "Consolas"
                                                                visible: parent.text === ""
                                                                verticalAlignment: Text.AlignVCenter
                                                            }
                                                        }
                                                    }
                                                }
                                                Rectangle {
                                                    Layout.preferredWidth: 108
                                                    Layout.preferredHeight: 40
                                                    radius: 12
                                                    /*
                                                     * EN: Browse button, dimmed and
                                                     *     non-interactive in read-only
                                                     *     mode. Its MouseArea is aliased
                                                     *     as browseBtnPluginPath so
                                                     *     MainScreen can open the file
                                                     *     dialog.
                                                     * FR: Bouton Browse, atténué et non
                                                     *     interactif en lecture seule. Sa
                                                     *     MouseArea est exposée en alias
                                                     *     browseBtnPluginPath pour que
                                                     *     MainScreen ouvre le dialogue de
                                                     *     fichier.
                                                     */
                                                    opacity: root.viewingReadOnly ? 0.4 : 1.0
                                                    color: br1Hov.hovered ? root.panelSoft : root.panelHi
                                                    border.color: root.lineSoft
                                                    border.width: 1
                                                    Behavior on color {
                                                        ColorAnimation {
                                                            duration: 100
                                                        }
                                                    }
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: "Browse"
                                                        font.pixelSize: 12
                                                        font.bold: true
                                                        color: br1Hov.hovered ? root.txt : root.txtSoft
                                                        Behavior on color {
                                                            ColorAnimation {
                                                                duration: 100
                                                            }
                                                        }
                                                    }
                                                    HoverHandler {
                                                        id: br1Hov
                                                    }
                                                    MouseArea {
                                                        id: browseBtnPluginPath
                                                        anchors.fill: parent
                                                        cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                                        enabled: !root.viewingReadOnly
                                                        Accessible.role: Accessible.Button
                                                        Accessible.name: "Browse plugin file"
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    width: root.wide ? (parent.width - 14) / 2 : parent.width
                                    height: pc2.implicitHeight + 28
                                    radius: 18
                                    color: root.panel
                                    border.color: root.line
                                    border.width: 1
                                    ColumnLayout {
                                        /*
                                         * EN: Card 2 — distribution folder, same
                                         *     responsive half-width rule as card 1.
                                         * FR: Carte 2 — dossier de distribution, même
                                         *     règle de demi-largeur responsive que la
                                         *     carte 1.
                                         */
                                        id: pc2
                                        anchors.fill: parent
                                        anchors.margins: 16
                                        spacing: 14
                                        ColumnLayout {
                                            spacing: 3
                                            Label {
                                                text: "Distribution folder"
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: "Where packaged builds will be saved"
                                                font.pixelSize: 12
                                                color: root.txtDim
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Label {
                                                text: "Output folder"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 10
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: 40
                                                    radius: 12
                                                    color: root.bgSoft
                                                    border.width: 1
                                                    border.color: pf2Hov.hovered
                                                                  || pluginDistPath.activeFocus ? root.accent : root.lineSoft
                                                    Behavior on border.color {
                                                        ColorAnimation {
                                                            duration: 100
                                                        }
                                                    }
                                                    HoverHandler {
                                                        id: pf2Hov
                                                    }
                                                    RowLayout {
                                                        anchors.fill: parent
                                                        anchors.leftMargin: 12
                                                        anchors.rightMargin: 12
                                                        spacing: 8
                                                        Label {
                                                            text: "📁"
                                                            font.pixelSize: 11
                                                            color: root.txtHint
                                                        }
                                                        TextInput {
                                                            /*
                                                             * EN: Read-only output
                                                             *     folder path, filled by
                                                             *     the FolderDialog. The
                                                             *     child Text below is the
                                                             *     empty-state placeholder.
                                                             * FR: Chemin du dossier de
                                                             *     sortie en lecture seule,
                                                             *     rempli par le
                                                             *     FolderDialog. Le Text
                                                             *     enfant ci-dessous est le
                                                             *     placeholder d'état vide.
                                                             */
                                                            id: pluginDistPath
                                                            Layout.fillWidth: true
                                                            font.pixelSize: 12
                                                            font.family: "Consolas"
                                                            color: root.txt
                                                            readOnly: true
                                                            clip: true
                                                            Text {
                                                                anchors.fill: parent
                                                                text: "Select output / distribution folder…"
                                                                color: root.txtHint
                                                                font.pixelSize: 12
                                                                font.family: "Consolas"
                                                                visible: parent.text === ""
                                                                verticalAlignment: Text.AlignVCenter
                                                            }
                                                        }
                                                    }
                                                }
                                                Rectangle {
                                                    Layout.preferredWidth: 108
                                                    Layout.preferredHeight: 40
                                                    radius: 12
                                                    /*
                                                     * EN: Browse button for the output
                                                     *     folder; MouseArea aliased as
                                                     *     browseBtnPluginDistPath. Dimmed
                                                     *     and disabled in read-only mode.
                                                     * FR: Bouton Browse du dossier de
                                                     *     sortie ; MouseArea exposée en
                                                     *     alias browseBtnPluginDistPath.
                                                     *     Atténué et désactivé en lecture
                                                     *     seule.
                                                     */
                                                    opacity: root.viewingReadOnly ? 0.4 : 1.0
                                                    color: br2Hov.hovered ? root.panelSoft : root.panelHi
                                                    border.color: root.lineSoft
                                                    border.width: 1
                                                    Behavior on color {
                                                        ColorAnimation {
                                                            duration: 100
                                                        }
                                                    }
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: "Browse"
                                                        font.pixelSize: 12
                                                        font.bold: true
                                                        color: br2Hov.hovered ? root.txt : root.txtSoft
                                                        Behavior on color {
                                                            ColorAnimation {
                                                                duration: 100
                                                            }
                                                        }
                                                    }
                                                    HoverHandler {
                                                        id: br2Hov
                                                    }
                                                    MouseArea {
                                                        id: browseBtnPluginDistPath
                                                        anchors.fill: parent
                                                        cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                                        enabled: !root.viewingReadOnly
                                                        Accessible.role: Accessible.Button
                                                        Accessible.name: "Browse output folder"
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: PLUGIN METADATA ─────────────────────
                        // ── FR: MÉTADONNÉES DU PLUGIN ───────────────
                        /*
                         * EN: PLUGIN METADATA section: plugin name, version, build
                         *     profile and priority. Laid out with Flows so fields
                         *     reflow vertically in compact/medium widths.
                         * FR: Section PLUGIN METADATA : nom du plugin, version,
                         *     profil de build et priorité. Mise en page en Flow pour
                         *     que les champs se replacent verticalement aux largeurs
                         *     compactes/moyennes.
                         */
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: "PLUGIN METADATA"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: metaInner.implicitHeight + 32
                                radius: 18
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                ColumnLayout {
                                    id: metaInner
                                    anchors.fill: parent
                                    anchors.margins: 18
                                    spacing: 14

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 12
                                        /*
                                         * EN: Name column: 63% of the row on medium+
                                         *     screens (min 240 px), full width
                                         *     otherwise.
                                         * FR: Colonne nom : 63 % de la rangée sur
                                         *     écran medium+ (min 240 px), pleine
                                         *     largeur sinon.
                                         */
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) * 0.63,
                                                                     240) : parent.width
                                            spacing: 7
                                            Label {
                                                text: "Plugin name"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            Rectangle {
                                                width: parent.width
                                                height: 40
                                                radius: 12
                                                color: root.bgSoft
                                                border.width: 1
                                                border.color: nameInput.activeFocus ? root.accent : root.lineSoft
                                                Behavior on border.color {
                                                    ColorAnimation {
                                                        duration: 100
                                                    }
                                                }
                                                TextField {
                                                    id: nameInput
                                                    anchors.fill: parent
                                                    anchors.margins: 1
                                                    /*
                                                     * EN: Read-only when the selected
                                                     *     job is not editable; opacity
                                                     *     reinforces the disabled look.
                                                     * FR: Lecture seule quand le job
                                                     *     sélectionné n'est pas éditable ;
                                                     *     l'opacité renforce l'aspect
                                                     *     désactivé.
                                                     */
                                                    enabled: !root.viewingReadOnly
                                                    opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                    background: Item {}
                                                    leftPadding: 14
                                                    font.pixelSize: 13
                                                    color: root.txt
                                                    placeholderText: "Ex: EOSAuth"
                                                    placeholderTextColor: root.txtHint
                                                    /*
                                                     * EN: Semi-transparent accent
                                                     *     selection color matching the
                                                     *     theme.
                                                     * FR: Couleur de sélection accent
                                                     *     semi-transparente assortie au
                                                     *     thème.
                                                     */
                                                    selectionColor: Qt.rgba(
                                                                        0.353,
                                                                        0.663,
                                                                        1.0,
                                                                        0.30)
                                                }
                                            }
                                        }
                                        Column {
                                            /*
                                             * EN: Version column: 34% of the row on
                                             *     medium+ (min 120 px), full width
                                             *     otherwise.
                                             * FR: Colonne version : 34 % de la
                                             *     rangée sur medium+ (min 120 px),
                                             *     pleine largeur sinon.
                                             */
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) * 0.34,
                                                                     120) : parent.width
                                            spacing: 7
                                            Label {
                                                text: "Version"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            Rectangle {
                                                width: parent.width
                                                height: 40
                                                radius: 12
                                                color: root.bgSoft
                                                border.width: 1
                                                border.color: versionInput.activeFocus ? root.accent : root.lineSoft
                                                Behavior on border.color {
                                                    ColorAnimation {
                                                        duration: 100
                                                    }
                                                }
                                                TextField {
                                                    id: versionInput
                                                    anchors.fill: parent
                                                    anchors.margins: 1
                                                    // EN: Same read-only policy as the
                                                    //     name field.
                                                    // FR: Même politique de lecture
                                                    //     seule que le champ nom.
                                                    enabled: !root.viewingReadOnly
                                                    opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                    background: Item {}
                                                    leftPadding: 14
                                                    font.pixelSize: 13
                                                    font.family: "Consolas"
                                                    color: root.txt
                                                    placeholderText: "1.0.0"
                                                    placeholderTextColor: root.txtHint
                                                    selectionColor: Qt.rgba(
                                                                        0.353,
                                                                        0.663,
                                                                        1.0,
                                                                        0.30)
                                                }
                                            }
                                        }
                                    }

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 12
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) / 2,
                                                                     180) : parent.width
                                            spacing: 7
                                            Label {
                                                text: "Build profile"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            /*
                                             * EN: Build profile selector (0 =
                                             *     Production, 1 = Debug). Theme
                                             *     colors are injected explicitly
                                             *     because the component is
                                             *     self-contained.
                                             * FR: Sélecteur de profil de build
                                             *     (0 = Production, 1 = Debug). Les
                                             *     couleurs du thème sont injectées
                                             *     explicitement car le composant est
                                             *     autonome.
                                             */
                                            ThemedComboBox {
                                                id: buildProfileBox
                                                enabled: !root.viewingReadOnly
                                                opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                width: parent.width
                                                model: ["Production", "Debug"]

                                                colorBg:         root.bgSoft
                                                colorPanel:      root.panel
                                                colorPanelHi:    root.panelHi
                                                colorLine:       root.line
                                                colorLineSoft:   root.lineSoft
                                                colorAccent:     root.accent
                                                colorAccentSoft: root.accentSoft
                                                colorTxt:        root.txt
                                                colorTxtSoft:    root.txtSoft
                                                colorTxtDim:     root.txtDim
                                            }
                                        }
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) / 2,
                                                                     180) : parent.width
                                            spacing: 7
                                            Label {
                                                text: "Priority"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            /*
                                             * EN: Priority selector (0 = Normal,
                                             *     1 = High, 2 = Urgent). Index is
                                             *     converted to a string by
                                             *     MainScreen when a job is stored.
                                             * FR: Sélecteur de priorité (0 = Normal,
                                             *     1 = High, 2 = Urgent). L'index est
                                             *     converti en chaîne par MainScreen
                                             *     lors de l'enregistrement du job.
                                             */
                                            ThemedComboBox {
                                                id: priorityBox
                                                enabled: !root.viewingReadOnly
                                                opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                width: parent.width
                                                model: ["Normal", "High", "Urgent"]

                                                colorBg:         root.bgSoft
                                                colorPanel:      root.panel
                                                colorPanelHi:    root.panelHi
                                                colorLine:       root.line
                                                colorLineSoft:   root.lineSoft
                                                colorAccent:     root.accent
                                                colorAccentSoft: root.accentSoft
                                                colorTxt:        root.txt
                                                colorTxtSoft:    root.txtSoft
                                                colorTxtDim:     root.txtDim
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: UE VERSIONS (toggle chips) ───────────
                        // ── FR: VERSIONS UE (chips à bascule) ────────
                        /*
                         * EN: UE versions section. The chips widget receives the
                         *     dynamic `ueVersions` model (built from configured
                         *     engines) and writes checked states directly into it.
                         * FR: Section versions UE. Le widget de chips reçoit le
                         *     modèle dynamique `ueVersions` (construit depuis les
                         *     moteurs configurés) et écrit directement les états
                         *     cochés dedans.
                         */
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: "UNREAL ENGINE VERSIONS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            UEVersionChips {
                                id: ueChipsWidget
                                Layout.fillWidth: true

                                // EN: Data source and read-only state.
                                // FR: Source de données et état lecture seule.
                                chipsModel: ueVersions
                                readOnly: root.viewingReadOnly

                                // EN: Theme injection for the chip colors.
                                // FR: Injection du thème pour les couleurs des
                                //     chips.
                                colorAccent: root.accent
                                colorAccentSoft: root.accentSoft
                                colorPanel: root.panel
                                colorPanelHi: root.panelHi
                                colorLine: root.line
                                colorLineSoft: root.lineSoft
                                colorTxt: root.txt
                                colorTxtSoft: root.txtSoft
                            }
                        }

                        // ── EN: PLATFORMS (toggle chips) ─────────────
                        // ── FR: PLATEFORMES (chips à bascule) ────────
                        /*
                         * EN: Target platforms section, same chip mechanism with
                         *     the fixed `platforms` model.
                         * FR: Section plateformes cibles, même mécanisme de chips
                         *     avec le modèle fixe `platforms`.
                         */
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: "TARGET PLATFORMS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            PlatformChips {
                                id: platChipsWidget
                                Layout.fillWidth: true

                                // EN: Data source and read-only state.
                                // FR: Source de données et état lecture seule.
                                chipsModel: platforms
                                readOnly: root.viewingReadOnly

                                // EN: Theme injection for the chip colors.
                                // FR: Injection du thème pour les couleurs des
                                //     chips.
                                colorAccent: root.accent
                                colorAccentSoft: root.accentSoft
                                colorPanel: root.panel
                                colorPanelHi: root.panelHi
                                colorLine: root.line
                                colorLineSoft: root.lineSoft
                                colorTxt: root.txt
                                colorTxtSoft: root.txtSoft
                            }
                        }

                        // ── EN: PACKAGING OPTIONS ────────────────────
                        // ── FR: OPTIONS DE PACKAGING ─────────────────
                        /*
                         * EN: Packaging options: five full-width toggle rows
                         *     (Prepare for FAB, ZIP export, clean Intermediate,
                         *     clean Binaries, validation). Each row is a custom
                         *     Rectangle + CheckBox + MouseArea; the MouseArea only
                         *     toggles the alias, the actual coupling logic lives in
                         *     the Connections blocks at the end of the file.
                         * FR: Options de packaging : cinq rangées de bascule pleine
                         *     largeur (Prepare for FAB, export ZIP, clean
                         *     Intermediate, clean Binaries, validation). Chaque
                         *     rangée est un Rectangle + CheckBox + MouseArea
                         *     personnalisés ; la MouseArea ne fait que basculer
                         *     l'alias, la logique de couplage vit dans les blocs
                         *     Connections en fin de fichier.
                         */
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: "PACKAGING OPTIONS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: pkgRows.implicitHeight + 2
                                radius: 18
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                clip: true
                                /*
                                 * EN: Whole option list is dimmed when the job is
                                 *     read-only; individual checkboxes are also
                                 *     disabled via enabled: !viewingReadOnly.
                                 * FR: Toute la liste d'options est atténuée quand
                                 *     le job est en lecture seule ; les cases sont
                                 *     aussi désactivées via enabled:
                                 *     !viewingReadOnly.
                                 */
                                opacity: root.viewingReadOnly ? 0.45 : 1.0
                                Behavior on opacity {
                                    NumberAnimation {
                                        duration: 150
                                    }
                                }
                                ColumnLayout {
                                    id: pkgRows
                                    anchors.fill: parent
                                    spacing: 0

                                    Rectangle {
                                        /*
                                         * EN: Row 1 — "Prepare for FAB". Its
                                         *     MouseArea toggles opt1, and the
                                         *     Connections block below forces ZIP +
                                         *     both cleanup options on when it is
                                         *     checked.
                                         * FR: Rangée 1 — « Prepare for FAB ». Sa
                                         *     MouseArea bascule opt1, et le bloc
                                         *     Connections plus bas force ZIP + les
                                         *     deux nettoyages quand elle est cochée.
                                         */
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 58
                                        radius: 0
                                        color: opt1H.hovered ? root.panelHi : "transparent"
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Rectangle {
                                            anchors.bottom: parent.bottom
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            height: 1
                                            color: root.line
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 16
                                            anchors.rightMargin: 16
                                            spacing: 12
                                            /*
                                             * EN: Custom checkbox: the default
                                             *     indicator is replaced by a rounded
                                             *     square with a white check mark, and
                                             *     contentItem is emptied because the
                                             *     labels are drawn separately on the
                                             *     right.
                                             * FR: Case personnalisée : l'indicateur
                                             *     par défaut est remplacé par un carré
                                             *     arrondi avec une coche blanche, et
                                             *     contentItem est vidé car les libellés
                                             *     sont dessinés séparément à droite.
                                             */
                                            CheckBox {
                                                id: opt1
                                                checked: false
                                                enabled: !root.viewingReadOnly
                                                indicator: Rectangle {
                                                    implicitWidth: 20
                                                    implicitHeight: 20
                                                    radius: 6
                                                    y: (parent.height - height) / 2
                                                    color: opt1.checked ? root.green : root.bgSoft
                                                    border.color: opt1.checked ? root.green : root.lineSoft
                                                    border.width: 1
                                                    Label {
                                                        anchors.centerIn: parent
                                                        visible: opt1.checked
                                                        text: "✓"
                                                        font.pixelSize: 11
                                                        font.bold: true
                                                        color: "white"
                                                    }
                                                }
                                                contentItem: Item {}
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: "Prepare for FAB"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: "Enable ZIP + clean Intermediate/Binaries"
                                                    font.pixelSize: 11
                                                    color: root.txtDim
                                                    leftPadding: 10
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: opt1H
                                        }
                                        MouseArea {
                                            id: opt1Area
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                        }
                                    }
                                    Rectangle {
                                        /*
                                         * EN: Row 2 — "Generate ZIP export"
                                         *     (checked by default). Independent
                                         *     toggle unless row 1 forces it on.
                                         * FR: Rangée 2 — « Generate ZIP export »
                                         *     (cochée par défaut). Bascule
                                         *     indépendante sauf quand la rangée 1 la
                                         *     force à true.
                                         */
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 58
                                        radius: 0
                                        color: opt2H.hovered ? root.panelHi : "transparent"
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Rectangle {
                                            anchors.bottom: parent.bottom
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            height: 1
                                            color: root.line
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 16
                                            anchors.rightMargin: 16
                                            spacing: 12
                                            CheckBox {
                                                id: opt2
                                                checked: true
                                                enabled: !root.viewingReadOnly
                                                indicator: Rectangle {
                                                    implicitWidth: 20
                                                    implicitHeight: 20
                                                    radius: 6
                                                    y: (parent.height - height) / 2
                                                    color: opt2.checked ? root.green : root.bgSoft
                                                    border.color: opt2.checked ? root.green : root.lineSoft
                                                    border.width: 1
                                                    Label {
                                                        anchors.centerIn: parent
                                                        visible: opt2.checked
                                                        text: "✓"
                                                        font.pixelSize: 11
                                                        font.bold: true
                                                        color: "white"
                                                    }
                                                }
                                                contentItem: Item {}
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: "Generate ZIP export"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: "Single file artifact"
                                                    font.pixelSize: 11
                                                    color: root.txtDim
                                                    leftPadding: 10
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: opt2H
                                        }
                                        MouseArea {
                                            id: opt2Area
                                            anchors.fill: parent
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            enabled: !root.viewingReadOnly
                                        }
                                    }
                                    Rectangle {
                                        /*
                                         * EN: Row 3 — "Delete Intermediate folder"
                                         *     (checked by default) for smaller
                                         *     artifacts.
                                         * FR: Rangée 3 — « Delete Intermediate
                                         *     folder » (cochée par défaut) pour des
                                         *     artefacts plus légers.
                                         */
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 58
                                        radius: 0
                                        color: opt3H.hovered ? root.panelHi : "transparent"
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Rectangle {
                                            anchors.bottom: parent.bottom
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            height: 1
                                            color: root.line
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 16
                                            anchors.rightMargin: 16
                                            spacing: 12
                                            CheckBox {
                                                id: opt3
                                                checked: true
                                                enabled: !root.viewingReadOnly
                                                indicator: Rectangle {
                                                    implicitWidth: 20
                                                    implicitHeight: 20
                                                    radius: 6
                                                    y: (parent.height - height) / 2
                                                    color: opt3.checked ? root.green : root.bgSoft
                                                    border.color: opt3.checked ? root.green : root.lineSoft
                                                    border.width: 1
                                                    Label {
                                                        anchors.centerIn: parent
                                                        visible: opt3.checked
                                                        text: "✓"
                                                        font.pixelSize: 11
                                                        font.bold: true
                                                        color: "white"
                                                    }
                                                }
                                                contentItem: Item {}
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: "Delete Intermediate folder"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: "Smaller, cleaner output"
                                                    font.pixelSize: 11
                                                    color: root.txtDim
                                                    leftPadding: 10
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: opt3H
                                        }
                                        MouseArea {
                                            id: opt3Area
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                        }
                                    }
                                    Rectangle {
                                        /*
                                         * EN: Row 4 — "Delete Binaries folder",
                                         *     unchecked by default because it is the
                                         *     most aggressive cleanup.
                                         * FR: Rangée 4 — « Delete Binaries folder »,
                                         *     décochée par défaut car c'est le
                                         *     nettoyage le plus agressif.
                                         */
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 58
                                        radius: 0
                                        color: opt4H.hovered ? root.panelHi : "transparent"
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Rectangle {
                                            anchors.bottom: parent.bottom
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            height: 1
                                            color: root.line
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 16
                                            anchors.rightMargin: 16
                                            spacing: 12
                                            CheckBox {
                                                id: opt4
                                                checked: false
                                                enabled: !root.viewingReadOnly
                                                indicator: Rectangle {
                                                    implicitWidth: 20
                                                    implicitHeight: 20
                                                    radius: 6
                                                    y: (parent.height - height) / 2
                                                    color: opt4.checked ? root.green : root.bgSoft
                                                    border.color: opt4.checked ? root.green : root.lineSoft
                                                    border.width: 1
                                                    Label {
                                                        anchors.centerIn: parent
                                                        visible: opt4.checked
                                                        text: "✓"
                                                        font.pixelSize: 11
                                                        font.bold: true
                                                        color: "white"
                                                    }
                                                }
                                                contentItem: Item {}
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: "Delete Binaries folder"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: "Optional aggressive cleanup"
                                                    font.pixelSize: 11
                                                    color: root.txtDim
                                                    leftPadding: 10
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: opt4H
                                        }
                                        MouseArea {
                                            id: opt4Area
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                        }
                                    }
                                    Rectangle {
                                        /*
                                         * EN: Row 5 — "Run validation before
                                         *     build" (checked by default), the last
                                         *     row so it has no bottom separator.
                                         * FR: Rangée 5 — « Run validation before
                                         *     build » (cochée par défaut), dernière
                                         *     rangée et donc sans séparateur bas.
                                         */
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 58
                                        radius: 0
                                        color: opt5H.hovered ? root.panelHi : "transparent"
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 16
                                            anchors.rightMargin: 16
                                            spacing: 12
                                            CheckBox {
                                                id: opt5
                                                checked: true
                                                enabled: !root.viewingReadOnly
                                                indicator: Rectangle {
                                                    implicitWidth: 20
                                                    implicitHeight: 20
                                                    radius: 6
                                                    y: (parent.height - height) / 2
                                                    color: opt5.checked ? root.green : root.bgSoft
                                                    border.color: opt5.checked ? root.green : root.lineSoft
                                                    border.width: 1
                                                    Label {
                                                        anchors.centerIn: parent
                                                        visible: opt5.checked
                                                        text: "✓"
                                                        font.pixelSize: 11
                                                        font.bold: true
                                                        color: "white"
                                                    }
                                                }
                                                contentItem: Item {}
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: "Run validation before build"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: "Detect common errors earlier"
                                                    font.pixelSize: 11
                                                    color: root.txtDim
                                                    leftPadding: 10
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: opt5H
                                        }
                                        MouseArea {
                                            id: opt5Area
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: ACTION CENTER ────────────────────────
                        // ── FR: CENTRE D'ACTIONS ─────────────────────
                        /*
                         * EN: Action Center: text block on the left, action
                         *     buttons on the right. It receives the current mode
                         *     (editable/read-only/valid) and forwards two signals
                         *     handled by MainScreen.
                         * FR: Action Center : bloc de texte à gauche, boutons
                         *     d'action à droite. Il reçoit le mode courant
                         *     (éditable/lecture seule/valide) et émet deux signaux
                         *     traités par MainScreen.
                         */
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: acRow.implicitHeight + 28
                            radius: 20
                            color: root.panel
                            border.color: root.line
                            border.width: 1
                            Layout.bottomMargin: 8

                            RowLayout {
                                id: acRow
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Label {
                                        text: "Action center"
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: "Save the job to the queue, or start an immediate build"
                                        font.pixelSize: 12
                                        color: root.txtDim
                                    }
                                }

                                // EN: Button layout
                                // FR: Disposition des boutons
                                /*
                                 * EN: Action buttons wrapper, right-aligned
                                 *     vertically and horizontally so the row never
                                 *     stretches them.
                                 * FR: Conteneur des boutons d'action, aligné à
                                 *     droite verticalement et horizontalement pour
                                 *     que la rangée ne les étire jamais.
                                 */
                                RowLayout {
                                    // EN: Gap between the two buttons
                                    // FR: Espace entre les deux boutons
                                    spacing: 12
                                    // EN: Right-aligned, vertically centered
                                    // FR: Aligné à droite, centré verticalement
                                    Layout.alignment: Qt.AlignRight

                                    ActionCenterButtons {
                                        id: actionCenterButtons
                                        Layout.alignment: Qt.AlignRight

                                        /*
                                         * EN: State contract with the buttons:
                                         *     viewingEditable switches the primary
                                         *     label to "Save changes", readOnly and
                                         *     formValid drive enable/opacity, and
                                         *     isBuilding disables "Build now".
                                         * FR: Contrat d'état avec les boutons :
                                         *     viewingEditable fait passer le libellé
                                         *     primaire à « Save changes », readOnly et
                                         *     formValid pilotent l'activation/l'opacité,
                                         *     et isBuilding désactive « Build now ».
                                         */
                                        viewingEditable: root.viewingEditable
                                        readOnly: root.viewingReadOnly
                                        formValid: root.formValid
                                        isBuilding: buildQueue ? buildQueue.running : false

                                        colorAccent: root.accent
                                        colorAccentHov: root.accentHov
                                        colorPanelHi: root.panelHi
                                        colorPanelSoft: root.panelSoft
                                        colorLine: root.line
                                        colorLineSoft: root.lineSoft
                                        colorTxt: root.txt
                                        colorTxtSoft: root.txtSoft
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // EN: LIVE BUILD LOG
            // FR: LOG DE BUILD EN DIRECT
            // ════════════════════════════════════════════════════════
            /*
             * EN: Bottom panel showing the log of the selected job (or the live
             *     output when no job is selected). It receives the log model, the
             *     elapsed-time text and the full palette.
             * FR: Panneau inférieur affichant le log du job sélectionné (ou la
             *     sortie live quand aucun job n'est sélectionné). Il reçoit le
             *     modèle de log, le texte du temps écoulé et toute la palette.
             */
            BuildLogPanel {
                id: buildLogPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 220

                viewingJob: root.viewingJob
                wide: root.wide
                medium: root.medium
                jobName: jobListView.currentItem ? jobListView.currentItem.jobName : ""
                elapsedText: buildQueue ? buildQueue.elapsedText : ""
                logSource: logModel

                colorBg: root.bg
                colorBgSoft: root.bgSoft
                colorLine: root.line
                colorGreen: root.green
                colorAmber: root.amber
                colorAmberSoft: root.amberSoft
                colorGreenSoft: root.greenSoft
                colorRed: root.red
                colorRedSoft: root.redSoft
                colorTxt: root.txt
                colorTxtSoft: root.txtSoft
                colorTxtDim: root.txtDim
                colorTxtHint: root.txtHint
            }
        }
    }

    // ── EN: Handlers moved out of the visual blocks (.ui.qml) ─────
    // ── FR: Handlers déplacés hors des blocs visuels (.ui.qml) ────
    /*
     * EN: All imperative handlers are centralized here because a .ui.qml file
     *     cannot declare JS functions or multi-statement handlers. Each
     *     Connections targets a control by id and implements its click/toggle
     *     behavior.
     * FR: Tous les handlers impératifs sont centralisés ici car un fichier
     *     .ui.qml ne peut pas déclarer de fonctions JS ni de handlers à
     *     plusieurs instructions. Chaque Connections cible un contrôle par id et
     *     implémente son comportement de clic/bascule.
     */
    Connections {
        target: sidebarToggleButton
        function onClicked() {
            // EN: Toggle the compact drawer.
            // FR: Bascule le tiroir compact.
            root.sidebarOpen = root.sidebarOpen ? false : true
        }
    }
    Connections {
        target: closeJobButton
        function onClicked() {
            // EN: Deselect the job, returning the form to "new job" mode.
            // FR: Désélectionne le job, ramenant le formulaire en mode
            //     « nouveau job ».
            jobListView.currentIndex = -1
        }
    }
    Connections {
        target: opt1Area
        function onClicked() {
            // EN: Clicking anywhere on the row toggles "Prepare for FAB".
            // FR: Cliquer n'importe où sur la rangée bascule « Prepare for
            //     FAB ».
            root.optFAB = root.optFAB ? false : true
        }
    }
    Connections {
        target: opt1
        function onCheckedChanged() {
            /*
             * EN: FAB preset logic: enabling "Prepare for FAB" forces the three
             *     dependent options on (ZIP export, clean Intermediate, clean
             *     Binaries). Disabling FAB leaves them untouched so the user does
             *     not lose a custom combination.
             * FR: Logique de preset FAB : activer « Prepare for FAB » force les
             *     trois options dépendantes (export ZIP, clean Intermediate,
             *     clean Binaries). Désactiver FAB ne les modifie pas afin de ne
             *     pas perdre une combinaison personnalisée.
             */
            if (opt1.checked) {
                root.optZIP = true
                root.optCleanInter = true
                root.optCleanBin = true
            }
        }
    }
    Connections {
        target: opt2Area
        function onClicked() {
            // EN: Row click toggles "Generate ZIP export".
            // FR: Le clic sur la rangée bascule « Generate ZIP export ».
            root.optZIP = root.optZIP ? false : true
        }
    }
    Connections {
        target: opt3Area
        function onClicked() {
            // EN: Row click toggles "Delete Intermediate folder".
            // FR: Le clic sur la rangée bascule « Delete Intermediate folder ».
            root.optCleanInter = root.optCleanInter ? false : true
        }
    }
    Connections {
        target: opt4Area
        function onClicked() {
            // EN: Row click toggles "Delete Binaries folder".
            // FR: Le clic sur la rangée bascule « Delete Binaries folder ».
            root.optCleanBin = root.optCleanBin ? false : true
        }
    }
    Connections {
        target: opt5Area
        function onClicked() {
            // EN: Row click toggles "Run validation before build".
            // FR: Le clic sur la rangée bascule « Run validation before build ».
            root.optValidation = root.optValidation ? false : true
        }
    }
}
