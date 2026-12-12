

/*
  MainScreen.ui.qml  —  "Fusion" Design  v3.0
  ──────────────────────────────────────────────────────────────────────
  EN: Melds Design 1 (enriched sidebar, stat cards, packaging rows with
  notes, Build Profile / Priority, Action Center, log with wrapMode) with
  Design Forge (UE/platform toggle-chips, uppercase section headers +
  accent bar, strict .ui.qml compatibility).

  .ui.qml rules honoured:
    • No JavaScript blocks  { if … return }
    • No function declarations
    • onClicked handlers: simple assignments only
    • Responsive: readonly property bool + Flow + ternary
    • Hover: HoverHandler (never onEntered/onExited)

  FR: Melds Design 1 (sidebar enrichie, stat cards, packaging rows avec notes,
  Build Profile / Priority, Action Center, log avec wrapMode) avec le
  Design Forge (toggle-chips UE/platform, section-headers uppercase +
  barre accent, compatibilité .ui.qml stricte).

  Règles .ui.qml respectées :
    • Pas de blocs JavaScript  { if … return }
    • Pas de déclarations de fonctions
    • Handlers onClicked : affectations simples uniquement
    • Responsive : readonly property bool + Flow + ternaire
    • Hover : HoverHandler (jamais onEntered/onExited)
*/
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Components"
import "Components/subcomponent"

Item {
    id: root
    width: 1600
    height: 960

    // ── EN: Signals ────────────────────────────────────────────────
    // ── FR: Signaux ────────────────────────────────────────────────
    signal primaryActionRequested
    // EN: "Add to queue" OR "Save changes".
    // FR: "Add to queue" OU "Save changes"
    signal buildNowRequested
    signal newJobRequested

    // ── EN: Displayed job data (fed by MainScreen.qml) ──────────────
    // ── FR: Données du job affiché (alimentées par MainScreen.qml) ──
    property string displayJobName: ""
    property string displayJobStatus: ""
    property int displayJobProgress: 0
    property string displayJobMessage: ""
    property string displayJobVersion: ""
    property string displayJobBuildProfile: ""
    property string displayJobPriority: ""
    property string displayJobUEVersions: ""
    property string displayJobPlatforms: ""

    // ── EN: Colours computed from displayJobStatus ─────────────────
    // ── FR: Couleurs calculées depuis displayJobStatus ─────────────
    readonly property color displayStatusColor: displayJobStatus === "building" ? accent : displayJobStatus === "done" ? green : displayJobStatus === "failed" ? red : txtDim

    readonly property color displayStatusColorSoft: displayJobStatus === "building" ? accentSoft : displayJobStatus === "done" ? greenSoft : displayJobStatus === "failed" ? redSoft : Qt.rgba(1, 1, 1, 0.05)

    readonly property color displayProgressBarColor: displayJobStatus === "failed" ? red : displayJobStatus === "done" ? green : accent

    readonly property string displayStatusLabel: displayJobStatus === "building" ? "Building" : displayJobStatus === "done" ? "Done" : displayJobStatus === "failed" ? "Failed" : "Queued"

    readonly property color displayPriorityColor: displayJobPriority === "Urgent" ? red : displayJobPriority === "High" ? amber : txtSoft

    readonly property color displayPriorityColorSoft: displayJobPriority === "Urgent" ? redSoft : displayJobPriority === "High" ? amberSoft : panelSoft

    // EN: Exposed to MainScreen.qml: the action row and the log panel.
    // FR: Exposés à MainScreen.qml : la rangée d actions et le panneau de log.
    property alias actionButtons: actionCenterButtons
    property alias buildLog: buildLogPanel

    // ── EN: Navigation states ──────────────────────────────────────
    // ── FR: États de navigation ────────────────────────────────────
    readonly property bool viewingJob: jobListView.currentIndex !== -1
    // EN: A job being built is not editable: its tasks already carry the old
    //     values, changing them would change nothing in the running build and
    //     would leave the card lying about what is running.
    // FR: Un job en cours de build n est pas modifiable : ses taches portent deja
    //     les anciennes valeurs, les changer ne changerait rien au build en cours
    //     et laisserait la fiche mentir sur ce qui tourne.
    // EN: Editable except during a build: its tasks already carry the old
    //     values, changing them would change nothing in the running build and
    //     would leave the card lying about what is running.
    // FR: Modifiable sauf pendant un build : ses taches portent deja les anciennes
    //     valeurs, les changer ne changerait rien au build en cours et laisserait
    //     la fiche mentir sur ce qui tourne.
    //
    // EN: A finished or failed job stays editable on purpose: fixing a path or
    //     removing a platform then relaunching is the natural move after a
    //     failure, and the former rule (editable only when "queued") forbade it.
    // FR: Un job termine ou en echec reste modifiable a dessein : corriger un
    //     chemin ou retirer une plateforme puis relancer est le geste naturel
    //     apres un echec, et l ancienne regle (modifiable seulement si "queued")
    //     l interdisait.
    readonly property bool viewingEditable: viewingJob
                                            && displayJobStatus !== "building"
    readonly property bool viewingReadOnly: viewingJob && !viewingEditable

    // ── EN: Validation ──────────────────────────────────────────────
    // ── FR: Validation ──────────────────────────────────────────────
    // EN: (the "at least one UE version" check happens in MainScreen.qml)
    // FR: (la vérif "au moins une version UE" se fait dans MainScreen.qml)
    // EN: Minimum requirement: a source file. The rest is checked in C++.
    // FR: Exigence minimale : un fichier source. Le reste est vérifié en C++.
    readonly property bool formValid: pluginFilePath.text !== ""

    // ── EN: Index pending deletion ──────────────────────────────────
    // ── FR: Index en attente de suppression ─────────────────────────
    property int pendingDeleteIndex: -1

    // ── EN: UE versions model ───────────────────────────────────────
    //
    //     Deliberately empty: it is populated at runtime by
    //     MainScreen.syncUeVersions() from the installations actually present
    //     on the machine. The list used to be hard-coded here (5.1 to 5.7),
    //     which displayed versions that were not installed and hid those that
    //     were.
    // ── FR: Modèle UE versions ──────────────────────────────────────
    //
    //     Volontairement vide : il est peuple a l execution par
    //     MainScreen.syncUeVersions() depuis les installations reellement
    //     presentes sur la machine. La liste etait auparavant ecrite en dur ici
    //     (5.1 a 5.7), ce qui affichait des versions non installees et masquait
    //     celles qui l etaient.
    property ListModel ueVersions: ListModel {}

    // EN: Default platform list; Win64 and Linux are pre-checked.
    // FR: Liste de plateformes par défaut ; Win64 et Linux sont pré-cochées.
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

    // ── EN: Path aliases / browse buttons ───────────────────────────
    // ── FR: Aliases paths / browse buttons ──────────────────────────
    property alias browseBtnPluginPath: browseBtnPluginPath
    property alias pluginFilePath: pluginFilePath
    property alias browseBtnPluginDistPath: browseBtnPluginDistPath
    property alias pluginDistPath: pluginDistPath

    // ── EN: Metadata aliases ────────────────────────────────────────
    // ── FR: Aliases metadata ────────────────────────────────────────
    property alias pluginName: nameInput.text
    property alias pluginVersion: versionInput.text
    property alias buildProfileIndex: buildProfileBox.currentIndex
    property alias priorityIndex: priorityBox.currentIndex

    // ── EN: Packaging aliases ───────────────────────────────────────
    // ── FR: Aliases packaging ───────────────────────────────────────
    property alias optFAB: opt1.checked
    property alias optZIP: opt2.checked
    property alias optCleanInter: opt3.checked
    property alias optCleanBin: opt4.checked
    property alias optValidation: opt5.checked

    // ── EN: Navigation alias ────────────────────────────────────────
    // ── FR: Alias navigation ────────────────────────────────────────
    property alias currentJobIndex: jobListView.currentIndex

    // ── EN: Breakpoints ─────────────────────────────────────────────
    // ── FR: Breakpoints ─────────────────────────────────────────────
    readonly property bool wide: width >= 1200
    readonly property bool medium: width >= 1100
    readonly property bool compact: width < 1100

    // EN: Sidebar visibility, used only in compact layout.
    // FR: Visibilité de la barre latérale, utilisée uniquement en compact.
    property bool sidebarOpen: false

    // EN: Queue model exposed by C++ (null until buildQueue exists).
    // FR: Modèle de file exposé par le C++, null tant que buildQueue n existe pas.
    property var pluginsInfo: buildQueue ? buildQueue.model : null
    readonly property int countTotal: buildQueue
                                      && buildQueue.model ? buildQueue.model.count : 0

    // EN: Global counters for the queue pills.
    // FR: Compteurs globaux des pastilles de file.
    readonly property int countBuilding: buildQueue ? buildQueue.countBuilding : 0
    readonly property int countQueued: buildQueue ? buildQueue.countQueued : 0
    readonly property int countDone: buildQueue ? buildQueue.countDone : 0
    readonly property int countFailed: buildQueue ? buildQueue.countFailed : 0

    // COLOR

    // ── EN: Palette ─────────────────────────────────────────────────
    // ── FR: Palette ─────────────────────────────────────────────────
    // EN: Roles: bg/bgSoft window, panel* surfaces, line* borders, accent*
    //     highlights, txt* text, red/amber/green statuses.
    // FR: Rôles : bg/bgSoft fenêtre, panel* surfaces, line* bordures, accent*
    //     accents, txt* textes, red/amber/green statuts.
    // EN: Same palette as App.qml; keep both in sync.
    // FR: Même palette que App.qml ; garder les deux synchronisées.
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

    // ── EN: Background ──────────────────────────────────────────────
    // ── FR: Fond ────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: root.bg
    }

    // ════════════════════════════════════════════════════════════════
    // ROOT LAYOUT
    // ════════════════════════════════════════════════════════════════
    // EN: Two columns: the queue sidebar and the main area.
    // FR: Deux colonnes : la barre latérale de la file et la zone principale.
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ════════════════════════════════════════════════════════════
        // SIDEBAR
        // ════════════════════════════════════════════════════════════
        // EN: Queue sidebar: header card, counters and job cards. Collapsible
        //     below 1100 px from the top bar.
        // FR: Barre latérale de la file : carte d en-tête, compteurs et cartes
        //     de jobs. Repliable sous 1100 px depuis la barre haute.
        Rectangle {
            id: sidebar
            Layout.preferredWidth: root.compact ? (root.sidebarOpen ? 308 : 0) : 308
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            color: root.bgSoft
            clip: true
            border.width: root.compact ? 0 : 1
            border.color: root.line

            Behavior on Layout.preferredWidth {
                NumberAnimation {
                    duration: 180
                    easing.type: Easing.InOutQuad
                }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0
                visible: !root.compact || root.sidebarOpen

                // ── Header card ─────────────────────────────────────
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

                        // ── EN: Title ──────────────────────────────────────────────────
                        // ── FR: Titre ──────────────────────────────────────────────────
                        RowLayout {
                            spacing: 10
                            Layout.fillWidth: true

                            Rectangle {
                                width: 36
                                height: 36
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
                                    text: qsTr("Build Queue")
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

                        // ── EN: Separator ──────────────────────────────────────────────
                        // ── FR: Séparateur ─────────────────────────────────────────────
                        Rectangle {
                            visible: pluginsInfo ? pluginsInfo.count > 0 : false
                            Layout.fillWidth: true
                            height: 1
                            color: root.line
                        }

                        // ── EN: Dynamic pills ──────────────────────────────────────────
                        // ── FR: Pills dynamiques ───────────────────────────────────────
                        Flow {
                            visible: pluginsInfo ? pluginsInfo.count > 0 : false
                            Layout.fillWidth: true
                            spacing: 6

                            // EN: Building — animated dot.
                            // FR: Building — dot animé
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
                                        width: 6
                                        height: 6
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

                            // Queued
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

                            // Done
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

                            // Failed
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
                        }
                    }
                }

                Label {
                    text: qsTr("Current jobs")
                    font.pixelSize: 11
                    font.bold: true
                    color: root.txtSoft
                    Layout.topMargin: 14
                    Layout.leftMargin: 18
                    visible: pluginsInfo ? pluginsInfo.count > 0 : false
                }

                // ── Queue list ──────────────────────────────────────
                // EN: Job cards, one per queued job; click selects, right-click deletes.
                // FR: Cartes de jobs, une par job en file ; clic pour sélectionner, clic droit pour supprimer.
                ListView {
                    id: jobListView
                    visible: pluginsInfo ? pluginsInfo.count > 0 : false
                    Layout.fillWidth: true
                    Layout.fillHeight: pluginsInfo ? pluginsInfo.count > 0 : false
                    Layout.topMargin: 8
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 10
                    spacing: 8
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    model: pluginsInfo

                    delegate: BuildJobCardForm {
                        width: ListView.view.width

                        jobName: model.name
                        jobMeta: model.meta
                        jobStatus: model.status
                        jobProgress: model.progress
                        jobMessage: model.message
                        jobVersion: model.version
                        jobBuildProfile: model.buildProfile
                        jobPriority: model.priority

                        // EN: AFTER — plain binding on a C++ string.
                        // FR: APRÈS — simple binding sur un string C++
                        jobUEVersions: model.ueVersionsStr
                        jobPlatforms: model.platformsStr

                        // EN: Bind the card colours to the sidebar root.
                        // FR: Binder les couleurs sur le root de la sidebar
                        colorAccent: root.accent
                        colorAccentSoft: root.accentSoft
                        colorGreen: root.green
                        colorGreenSoft: root.greenSoft
                        colorRed: root.red
                        colorRedSoft: root.redSoft

                        // EN: highlight when this is the selected job.
                        // FR: highlight si c'est le job sélectionné
                        colorPanel: jobListView.currentIndex == index ? root.cardHigh : root.panel

                        colorPanelHi: root.cardHigh
                        colorLine: root.line
                        colorTxt: root.txt
                        colorTxtSoft: root.txtSoft
                        colorTxtDim: root.txtDim

                        // EN: Click selects the job; Delete asks MainScreen to remove it.
                        // FR: Le clic sélectionne le job ; Delete demande à MainScreen de le retirer.
                        onClicked: jobListView.currentIndex = index
                        onDeleteRequested: root.pendingDeleteIndex = index
                    }
                }

                // ── Empty state ──────────────────────────────────────────────
                // EN: Empty state: how to create the first job.
                // FR: État vide : comment créer le premier job.
                Item {
                    visible: pluginsInfo ? pluginsInfo.count === 0 : true
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 48
                            height: 48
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
                            text: qsTr("No jobs yet")
                            font.pixelSize: 13
                            font.bold: true
                            color: root.txtSoft
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Create your first build")
                            font.pixelSize: 11
                            color: root.txtDim
                        }
                    }
                }
            }
        }

        // ════════════════════════════════════════════════════════════
        // MAIN AREA
        // ════════════════════════════════════════════════════════════
        // EN: Top bar, scrollable form and the live log panel, stacked.
        // FR: Barre haute, formulaire défilant et panneau de log, empilés.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ── Top bar ─────────────────────────────────────────────
            // EN: Sidebar toggle in compact mode, product badge and section tags.
            // FR: Bascule de la barre latérale en mode compact, badge produit et étiquettes.
            Rectangle {
                Layout.fillWidth: true
                height: 72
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
                        visible: root.compact
                        text: root.sidebarOpen ? "Hide Queue" : "Show Queue"
                        onClicked: root.sidebarOpen = !root.sidebarOpen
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
                        width: 36
                        height: 36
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
                        Label {
                            text: qsTr("Plugin Builder Next Gen")
                            font.pixelSize: root.medium ? 18 : 15
                            font.bold: true
                            color: root.txt
                        }
                        Label {
                            text: qsTr("Create, queue and build multiple plugins from a single screen")
                            font.pixelSize: 12
                            color: root.txtDim
                            visible: root.medium
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        visible: root.medium
                        width: mecanesLbl.implicitWidth + 20
                        height: 30
                        radius: 15
                        color: root.greenSoft
                        border.color: Qt.rgba(0.224, 0.816, 0.561, 0.30)
                        border.width: 1
                        Label {
                            id: mecanesLbl
                            anchors.centerIn: parent
                            text: qsTr("Mecanes")
                            font.pixelSize: 11
                            font.bold: true
                            color: root.green
                        }
                    }

                    Rectangle {
                        width: unrealLbl.implicitWidth + 20
                        height: 30
                        radius: 15
                        color: root.accentSoft
                        border.color: Qt.rgba(0.353, 0.663, 1.0, 0.28)
                        border.width: 1
                        Label {
                            id: unrealLbl
                            anchors.centerIn: parent
                            text: qsTr("Unreal Engine")
                            font.pixelSize: 11
                            font.bold: true
                            color: root.accent
                        }
                    }
                }
            }

            // ── Scrollable form ──────────────────────────────────────
            // EN: Form column, capped in height so the log keeps room.
            // FR: Colonne de formulaire, hauteur plafonnée pour laisser de la place au log.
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

                        // BANNER
                        // EN: Read-only / editable banner shown when a job is selected.
                        // FR: Bandeau lecture seule / éditable affiché quand un job est sélectionné.
                        Rectangle {
                            visible: root.viewingJob
                            //visible: true
                            Layout.fillWidth: true
                            height: 36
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

                                // EN: Button to clear the selection.
                                // FR: Bouton pour désélectionner
                                MouseArea {
                                    width: closeLabel.implicitWidth
                                    height: parent.height
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: jobListView.currentIndex = -1

                                    Label {
                                        id: closeLabel
                                        text: qsTr("✕ Close")
                                        font.pixelSize: 11
                                        color: root.accent
                                    }
                                }
                            }
                        }

                        // ── STAT CARDS ──────────────────────────────────────────────
                        // EN: Three read-only cards: queue/job status, targets or success rate,
                        //     and packaging summary.
                        // FR: Trois cartes en lecture seule : statut de la file/du job, cibles ou
                        //     taux de réussite, et résumé du packaging.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            // ════════════════════════════════════════════════════════
                            // EN: CARD 1 — Job status / global queue
                            // FR: CARD 1 — Statut job / Queue globale
                            // ════════════════════════════════════════════════════════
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
                                    // EN: aligned to the top.
                                    // FR: ← aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ──────────────────────────────────────────────────
                                    // ── FR: Titre ──────────────────────────────────────────────────
                                    Label {
                                        text: root.viewingJob ? root.displayJobName : "Queue"
                                        font.pixelSize: 11
                                        font.bold: root.viewingJob
                                        color: root.viewingJob ? root.displayStatusColor : root.txtDim
                                    }

                                    // ── EN: Main value ─────────────────────────────────────────────
                                    // ── FR: Valeur principale ──────────────────────────────────────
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

                                        // EN: Animated dot while building.
                                        // FR: Dot animé si building
                                        Rectangle {
                                            visible: root.viewingJob ? root.displayJobStatus === "building" : root.countBuilding > 0
                                            width: 8
                                            height: 8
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

                                    // ── Progress bar (mode job) ──────────────────────
                                    Rectangle {
                                        visible: root.viewingJob
                                        Layout.fillWidth: true
                                        height: 6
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

                                    // ── Message / % (mode job) ───────────────────────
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

                                    // ── EN: Global pills (queue mode) ──────────────────────────────
                                    // ── FR: Pills globales (mode queue) ────────────────────────────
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
                                            text: qsTr("Add your first job below")
                                            font.pixelSize: 10
                                            color: root.txtHint
                                        }
                                    }
                                }
                            }

                            // ════════════════════════════════════════════════════════
                            // EN: CARD 2 — Job targets / global success rate
                            // FR: CARD 2 — Targets job / Taux de succès global
                            // ════════════════════════════════════════════════════════
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: c2Inner.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: c2Inner
                                    // EN: aligned to the top.
                                    // FR: ← aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ──────────────────────────────────────────────────
                                    // ── FR: Titre ──────────────────────────────────────────────────
                                    Label {
                                        text: root.viewingJob ? "Targets" : "Success rate"
                                        font.pixelSize: 11
                                        color: root.txtDim
                                    }

                                    // ── EN: Job mode: version + platform + profile ─────────────────
                                    // ── FR: Mode job : version + platform + profile ────────────────
                                    ColumnLayout {
                                        visible: root.viewingJob
                                        spacing: 8

                                        // Platforms
                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                width: 26
                                                height: 18
                                                radius: 5
                                                color: root.panelSoft
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "—"
                                                    font.pixelSize: 9
                                                    font.bold: true
                                                    color: root.txtSoft
                                                    font.family: "Courier New"
                                                }
                                            }
                                            Label {
                                                text: jobListView.currentItem ? jobListView.currentItem.jobPlatforms : "—"
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: root.txt
                                                font.family: "Courier New"
                                            }
                                        }

                                        // Build profile + Priority
                                        ColumnLayout {
                                            spacing: 6

                                            // Build profile
                                            RowLayout {
                                                spacing: 8
                                                Rectangle {
                                                    width: 26
                                                    height: 18
                                                    radius: 5
                                                    color: root.panelSoft
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: "—"
                                                        font.pixelSize: 9
                                                        font.bold: true
                                                        color: root.txtDim
                                                        font.family: "Courier New"
                                                    }
                                                }
                                                Label {
                                                    text: jobListView.currentItem ? jobListView.currentItem.jobBuildProfile : "—"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    font.family: "Courier New"
                                                }
                                            }


                                        }
                                    }

                                    // ── EN: Global mode: success rate ──────────────────────────────
                                    // ── FR: Mode global : taux de succès ───────────────────────────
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
                                            height: 5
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
                            // EN: CARD 3 — Packaging (kept in sync with the job or the form)
                            // FR: CARD 3 — Packaging (synced avec le job ou le form)
                            // ════════════════════════════════════════════════════════
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: c3Inner.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: c3Inner
                                    // EN: aligned to the top.
                                    // FR: ← aligne en haut
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 14
                                    spacing: 6

                                    // ── EN: Title ──────────────────────────────────────────────────
                                    // ── FR: Titre ──────────────────────────────────────────────────
                                    RowLayout {
                                        spacing: 6
                                        Label {
                                            text: qsTr("Packaging")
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

                                    // ── EN: Active count ───────────────────────────────────────────
                                    // ── FR: Compte actifs ──────────────────────────────────────────
                                    Label {
                                        text: (root.optFAB ? 1 : 0) + (root.optZIP ? 1 : 0)
                                              + (root.optCleanInter ? 1 : 0)
                                              + (root.optCleanBin ? 1 : 0)
                                              + (root.optValidation ? 1 : 0) + " / 5 active"
                                        font.pixelSize: 20
                                        font.bold: true
                                        color: root.txt
                                    }

                                    // ── 5 chips ─────────────────────────────────────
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
                                                text: qsTr("FAB")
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
                                                text: qsTr("ZIP")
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
                                                text: qsTr("Clean Inter.")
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
                                                text: qsTr("Clean Bin.")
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
                                                text: qsTr("Validate")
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

                        // ── EN: PATHS ───────────────────────────────────────────────────
                        // ── FR: PATHS ───────────────────────────────────────────────────
                        // EN: Where the .uplugin is read from and where the packaged builds
                        //     are written.
                        // FR: D ou le .uplugin est lu et ou les builds packages sont ecrits.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    width: 3
                                    height: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: qsTr("PATHS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 14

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
                                                text: qsTr("Plugin source")
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: qsTr("Choose your .uplugin file")
                                                font.pixelSize: 12
                                                color: root.txtDim
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Label {
                                                text: qsTr("Source file (.uplugin)")
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 10
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    height: 40
                                                    radius: 12
                                                    color: root.bgSoft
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
                                                            id: pluginFilePath
                                                            Layout.fillWidth: true
                                                            font.pixelSize: 12
                                                            font.family: "Courier New"
                                                            color: root.txt
                                                            readOnly: true
                                                            clip: true
                                                            Text {
                                                                anchors.fill: parent
                                                                text: qsTr("Select your .uplugin source file…")
                                                                color: root.txtHint
                                                                font.pixelSize: 12
                                                                font.family: "Courier New"
                                                                visible: parent.text === ""
                                                                verticalAlignment: Text.AlignVCenter
                                                            }
                                                        }
                                                    }
                                                }
                                                Rectangle {
                                                    width: 108
                                                    height: 40
                                                    radius: 12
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
                                                        text: qsTr("Browse")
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
                                                        enabled: !root.viewingReadOnly // ← ajouter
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
                                        id: pc2
                                        anchors.fill: parent
                                        anchors.margins: 16
                                        spacing: 14
                                        ColumnLayout {
                                            spacing: 3
                                            Label {
                                                text: qsTr("Distribution folder")
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: qsTr("Where packaged builds will be saved")
                                                font.pixelSize: 12
                                                color: root.txtDim
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Label {
                                                text: qsTr("Output folder")
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 10
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    height: 40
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
                                                            id: pluginDistPath
                                                            Layout.fillWidth: true
                                                            font.pixelSize: 12
                                                            font.family: "Courier New"
                                                            color: root.txt
                                                            readOnly: true
                                                            clip: true
                                                            Text {
                                                                anchors.fill: parent
                                                                text: qsTr("Select output / distribution folder…")
                                                                color: root.txtHint
                                                                font.pixelSize: 12
                                                                font.family: "Courier New"
                                                                visible: parent.text === ""
                                                                verticalAlignment: Text.AlignVCenter
                                                            }
                                                        }
                                                    }
                                                }
                                                Rectangle {
                                                    width: 108
                                                    height: 40
                                                    radius: 12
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
                                                        text: qsTr("Browse")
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
                                                        enabled: !root.viewingReadOnly // ← ajouter
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: PLUGIN METADATA ─────────────────────────────────────────
                        // ── FR: MÉTADONNÉES DU PLUGIN ───────────────────────────────────
                        // EN: Name, version, build profile and priority; stored with the job.
                        // FR: Nom, version, profil de build et priorité ; enregistrés avec le job.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    width: 3
                                    height: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: qsTr("PLUGIN METADATA")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                height: metaInner.implicitHeight + 32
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
                                        width: parent.width
                                        spacing: 12
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) * 0.63,
                                                                     240) : parent.width
                                            spacing: 7
                                            Label {
                                                text: qsTr("Plugin name")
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

                                                    // anchors.fill: parent
                                                    // anchors.margins: 1
                                                    enabled: !root.viewingReadOnly
                                                    opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                    background: Item {}
                                                    leftPadding: 14
                                                    font.pixelSize: 13
                                                    color: root.txt
                                                    placeholderText: qsTr("Ex: EOSAuth")
                                                    placeholderTextColor: root.txtHint
                                                    selectionColor: Qt.rgba(
                                                                        0.353,
                                                                        0.663,
                                                                        1.0,
                                                                        0.30)
                                                }
                                            }
                                        }
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) * 0.34,
                                                                     120) : parent.width
                                            spacing: 7
                                            Label {
                                                text: qsTr("Version")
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

                                                    // anchors.fill: parent
                                                    // anchors.margins: 1
                                                    enabled: !root.viewingReadOnly
                                                    opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                    background: Item {}
                                                    leftPadding: 14
                                                    font.pixelSize: 13
                                                    font.family: "Courier New"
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
                                        width: parent.width
                                        spacing: 12
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) / 2,
                                                                     180) : parent.width
                                            spacing: 7
                                            Label {
                                                text: qsTr("Build profile")
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            ComboBox {
                                                id: buildProfileBox
                                                enabled: !root.viewingReadOnly
                                                opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                width: parent.width
                                                model: ["Production", "Debug"]
                                                font.pixelSize: 13
                                                // EN: Explicit height: a bare Rectangle has a zero implicit size and
                                                //     overrode the one supplied by the style, which squashed and
                                                //     unstyled the field.
                                                // FR: Hauteur explicite : un Rectangle nu a une taille
                                                //     implicite nulle et ecrasait celle fournie par le
                                                //     style, d ou un champ ecrase et non stylise.
                                                height: 44
                                                background: Rectangle {
                                                    implicitWidth: 120
                                                    implicitHeight: 44
                                                    radius: 12
                                                    color: root.bgSoft
                                                    border.color: parent.activeFocus ? root.accent : root.lineSoft
                                                    border.width: 1
                                                }
                                                contentItem: Label {
                                                    leftPadding: 14
                                                    rightPadding: 14
                                                    // EN: Simplified — MainScreen.qml drives currentIndex.
                                                    // FR: Simplifié — MainScreen.qml pilote currentIndex.
                                                    text: parent.displayText
                                                    font: parent.font
                                                    color: root.txt
                                                    verticalAlignment: Text.AlignVCenter
                                                }

                                                // EN: Indicator and drop-down menu taken from the project palette:
                                                //     without it the open list kept the grey surface of the Material
                                                //     style.
                                                // FR: Indicateur et menu deroulant
                                                //     repris a la palette du
                                                //     projet : sans cela la liste
                                                //     ouverte gardait la surface
                                                //     grise du style Material.
                                                indicator: Canvas {
                                                    x: parent.width - width - 12
                                                    y: (parent.height - height) / 2
                                                    width: 10
                                                    height: 6
                                                    onPaint: {
                                                        var ctx = getContext("2d")
                                                        ctx.reset()
                                                        ctx.moveTo(0, 0)
                                                        ctx.lineTo(width, 0)
                                                        ctx.lineTo(width / 2, height)
                                                        ctx.closePath()
                                                        ctx.fillStyle = root.txtSoft
                                                        ctx.fill()
                                                    }
                                                }
                                                popup: Popup {
                                                    y: parent.height + 4
                                                    width: parent.width
                                                    implicitHeight: Math.min(
                                                        contentItem.implicitHeight + 8, 240)
                                                    padding: 4

                                                    background: Rectangle {
                                                        radius: 12
                                                        color: root.panel
                                                        border.color: root.lineSoft
                                                        border.width: 1
                                                    }

                                                    contentItem: ListView {
                                                        clip: true
                                                        implicitHeight: contentHeight
                                                        model: parent.visible
                                                               ? buildProfileBox.delegateModel
                                                               : null
                                                        currentIndex: buildProfileBox.highlightedIndex
                                                        ScrollIndicator.vertical: ScrollIndicator {}
                                                    }
                                                }
                                                delegate: ItemDelegate {
                                                    width: buildProfileBox.width
                                                    height: 36
                                                    highlighted: buildProfileBox.highlightedIndex === index

                                                    background: Rectangle {
                                                        radius: 8
                                                        color: highlighted ? root.accentSoft
                                                                           : "transparent"
                                                    }
                                                    contentItem: Label {
                                                        leftPadding: 10
                                                        text: modelData
                                                        font.pixelSize: 13
                                                        color: highlighted ? root.accent : root.txtSoft
                                                        verticalAlignment: Text.AlignVCenter
                                                    }
                                                }
                                            }
                                        }
                                        Column {
                                            width: root.medium ? Math.max(
                                                                     (parent.width - 12) / 2,
                                                                     180) : parent.width
                                            spacing: 7
                                            Label {
                                                text: qsTr("Priority")
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            ComboBox {
                                                id: priorityBox
                                                enabled: !root.viewingReadOnly
                                                opacity: root.viewingReadOnly ? 0.5 : 1.0
                                                width: parent.width
                                                model: ["Normal", "High", "Urgent"]
                                                font.pixelSize: 13
                                                // EN: Explicit height: a bare Rectangle has a zero implicit size and
                                                //     overrode the one supplied by the style, which squashed and
                                                //     unstyled the field.
                                                // FR: Hauteur explicite : un Rectangle nu a une taille
                                                //     implicite nulle et ecrasait celle fournie par le
                                                //     style, d ou un champ ecrase et non stylise.
                                                height: 44
                                                background: Rectangle {
                                                    implicitWidth: 120
                                                    implicitHeight: 44
                                                    radius: 12
                                                    color: root.bgSoft
                                                    border.color: parent.activeFocus ? root.accent : root.lineSoft
                                                    border.width: 1
                                                }
                                                contentItem: Label {
                                                    leftPadding: 14
                                                    rightPadding: 14
                                                    // EN: Simplified.
                                                    // FR: Simplifié
                                                    text: parent.displayText
                                                    font: parent.font
                                                    color: root.txt
                                                    verticalAlignment: Text.AlignVCenter
                                                }

                                                // EN: Indicator and drop-down menu taken from the project palette:
                                                //     without it the open list kept the grey surface of the Material
                                                //     style.
                                                // FR: Indicateur et menu deroulant
                                                //     repris a la palette du
                                                //     projet : sans cela la liste
                                                //     ouverte gardait la surface
                                                //     grise du style Material.
                                                indicator: Canvas {
                                                    x: parent.width - width - 12
                                                    y: (parent.height - height) / 2
                                                    width: 10
                                                    height: 6
                                                    onPaint: {
                                                        var ctx = getContext("2d")
                                                        ctx.reset()
                                                        ctx.moveTo(0, 0)
                                                        ctx.lineTo(width, 0)
                                                        ctx.lineTo(width / 2, height)
                                                        ctx.closePath()
                                                        ctx.fillStyle = root.txtSoft
                                                        ctx.fill()
                                                    }
                                                }
                                                popup: Popup {
                                                    y: parent.height + 4
                                                    width: parent.width
                                                    implicitHeight: Math.min(
                                                        contentItem.implicitHeight + 8, 240)
                                                    padding: 4

                                                    background: Rectangle {
                                                        radius: 12
                                                        color: root.panel
                                                        border.color: root.lineSoft
                                                        border.width: 1
                                                    }

                                                    contentItem: ListView {
                                                        clip: true
                                                        implicitHeight: contentHeight
                                                        model: parent.visible
                                                               ? priorityBox.delegateModel
                                                               : null
                                                        currentIndex: priorityBox.highlightedIndex
                                                        ScrollIndicator.vertical: ScrollIndicator {}
                                                    }
                                                }
                                                delegate: ItemDelegate {
                                                    width: priorityBox.width
                                                    height: 36
                                                    highlighted: priorityBox.highlightedIndex === index

                                                    background: Rectangle {
                                                        radius: 8
                                                        color: highlighted ? root.accentSoft
                                                                           : "transparent"
                                                    }
                                                    contentItem: Label {
                                                        leftPadding: 10
                                                        text: modelData
                                                        font.pixelSize: 13
                                                        color: highlighted ? root.accent : root.txtSoft
                                                        verticalAlignment: Text.AlignVCenter
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: UNREAL ENGINE VERSIONS (toggle chips) ──────────────────
                        // ── FR: VERSIONS UNREAL ENGINE (chips à bascule) ───────────────
                        // EN: Fed at runtime by settingsManager.availableUeVersions; no
                        //     installation, no chip.
                        // FR: Alimenté à l exécution par settingsManager.availableUeVersions ;
                        //     aucune installation, aucune chip.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    width: 3
                                    height: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: qsTr("UNREAL ENGINE VERSIONS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            UEVersionChips {
                                id: ueChipsWidget
                                Layout.fillWidth: true

                                chipsModel: ueVersions
                                readOnly: root.viewingReadOnly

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

                        // ── EN: TARGET PLATFORMS (toggle chips) ────────────────────────
                        // ── FR: PLATEFORMES CIBLES (chips à bascule) ───────────────────
                        // EN: Checked platforms are passed to the build once validation
                        //     confirms this machine can build them.
                        // FR: Les plateformes cochées sont passées au build une fois la
                        //     validation confirmée pour cette machine.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    width: 3
                                    height: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: qsTr("TARGET PLATFORMS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            PlatformChips {
                                id: platChipsWidget
                                Layout.fillWidth: true

                                chipsModel: platforms
                                readOnly: root.viewingReadOnly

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

                        // ── EN: PACKAGING OPTIONS ──────────────────────────────────────
                        // ── FR: OPTIONS DE PACKAGING ───────────────────────────────────
                        // EN: FAB preset plus ZIP, Intermediate/Binaries cleanup and
                        //     pre-build validation; mirrored in the stat card.
                        // FR: Preset FAB plus ZIP, nettoyage Intermediate/Binaries et
                        //     validation avant build ; repris dans la carte.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RowLayout {
                                spacing: 9
                                Rectangle {
                                    width: 3
                                    height: 12
                                    radius: 2
                                    color: root.accent
                                }
                                Label {
                                    text: qsTr("PACKAGING OPTIONS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                height: pkgRows.implicitHeight + 2
                                radius: 18
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                clip: true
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
                                        Layout.fillWidth: true
                                        height: 58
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
                                            CheckBox {
                                                id: opt1
                                                checked: true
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
                                                    text: qsTr("Prepare for FAB")
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: qsTr("Marketplace-ready structure")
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
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            onClicked: opt1.checked = !opt1.checked
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 58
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
                                                    text: qsTr("Generate ZIP export")
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: qsTr("Single file artifact")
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
                                            anchors.fill: parent
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            enabled: !root.viewingReadOnly
                                            onClicked: opt2.checked = !opt2.checked
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 58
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
                                                    text: qsTr("Delete Intermediate folder")
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: qsTr("Smaller, cleaner output")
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
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            onClicked: opt3.checked = !opt3.checked
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 58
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
                                                    text: qsTr("Delete Binaries folder")
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: qsTr("Optional aggressive cleanup")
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
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            onClicked: opt4.checked = !opt4.checked
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 58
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
                                                    text: qsTr("Run validation before build")
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: root.txt
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignLeft
                                                    leftPadding: 10
                                                }
                                                Label {
                                                    text: qsTr("Detect common errors earlier")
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
                                            anchors.fill: parent
                                            enabled: !root.viewingReadOnly
                                            cursorShape: root.viewingReadOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                                            onClicked: opt5.checked = !opt5.checked
                                        }
                                    }
                                }
                            }
                        }

                        // ── EN: ACTION CENTER ──────────────────────────────────────────
                        // ── FR: CENTRE D ACTION ────────────────────────────────────────
                        // EN: The editor's two exit points: queue the job, or build it now.
                        // FR: Les deux sorties de l éditeur : mettre le job en file, ou le
                        //     construire tout de suite.
                        Rectangle {
                            Layout.fillWidth: true
                            height: acRow.implicitHeight + 28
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
                                        text: qsTr("Action center")
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: qsTr("Save the job to the queue, or start an immediate build")
                                        font.pixelSize: 12
                                        color: root.txtDim
                                    }
                                }

                                // Button Layout
                                RowLayout {
                                    // EN: gap between the two buttons.
                                    // FR: ← espace entre les deux boutons
                                    spacing: 12
                                    // EN: right-aligned and vertically centred.
                                    // FR: ← aligné verticalement au centre
                                    Layout.alignment: Qt.AlignRight

                                    ActionCenterButtons {
                                        id: actionCenterButtons
                                        Layout.alignment: Qt.AlignRight

                                        viewingEditable: root.viewingEditable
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
            // FR: JOURNAL DE BUILD EN DIRECT
            // EN: Bottom panel: live output, diagnostics and the real elapsed
            //     time of the current build.
            // FR: Panneau inférieur : sortie en direct, diagnostics et le
            //     temps écoulé réel du build courant.
            // ════════════════════════════════════════════════════════
            BuildLogPanel {
                id: buildLogPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 220

                viewingJob: root.viewingJob
                wide: root.wide
                medium: root.medium
                jobName: jobListView.currentItem ? jobListView.currentItem.jobName : ""
                logSource: logModel
                diagnosticSource: diagnostics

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
}
