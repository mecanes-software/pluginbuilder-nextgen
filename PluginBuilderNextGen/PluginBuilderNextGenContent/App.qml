import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import PluginBuilderNextGen
import QtQuick.Dialogs
import "UI/Components/subcomponent/"

ApplicationWindow {
    id: main
    width: 1280
    height: 860
    minimumWidth: 800
    minimumHeight: 700
    visible: true
    title: qsTr("Plugin Builder Next Gen")

    Material.theme: Material.Dark

    // ── Palette (identique au MainScreenForm_ui.qml Fusion) ───────
    readonly property color bg:         "#0d1017"
    readonly property color bgSoft:     "#131820"
    readonly property color panel:      "#181f2b"
    readonly property color panelHi:    "#1e2636"
    readonly property color panelSoft:  "#232e40"
    readonly property color line:       "#2a3447"
    readonly property color lineSoft:   "#344055"
    readonly property color accent:     "#5aa9ff"
    readonly property color accentSoft: "#1b3450"
    readonly property color txt:        "#eef2fb"
    readonly property color txtSoft:    "#b3bdd0"
    readonly property color txtDim:     "#7f8aa1"
    readonly property color red:        "#ff6d7a"
    readonly property color redSoft:    "#421921"
    // Memes valeurs que MainScreenForm.ui.qml : la palette y est
    // dupliquee, et deux teintes y manquaient ici.
    readonly property color amber:      "#ffbe55"
    readonly property color green:      "#39d08f"

    // ── MenuBar ───────────────────────────────────────────────────
    menuBar: MenuBar {

        // Fond de la barre entière
        background: Rectangle {
            color: main.bgSoft
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left:   parent.left
                anchors.right:  parent.right
                height: 1
                color: main.line
            }
        }

        // Style du bouton de chaque menu dans la barre
        delegate: MenuBarItem {
            id: mbi

            contentItem: Text {
                text:                  mbi.text
                font.pixelSize:        13
                font.bold:             mbi.highlighted
                color:                 mbi.highlighted ? main.txt
                                     : mbi.hovered    ? main.txtSoft
                                     :                  main.txtDim
                horizontalAlignment:   Text.AlignHCenter
                verticalAlignment:     Text.AlignVCenter

                Behavior on color { ColorAnimation { duration: 120 } }
            }

            background: Rectangle {
                implicitHeight: 40
                radius: 6
                color: mbi.highlighted ? main.accentSoft
                     : mbi.hovered     ? main.panelHi
                     :                   "transparent"

                Behavior on color { ColorAnimation { duration: 120 } }

                // Underline accent quand le menu est ouvert
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left:   parent.left
                    anchors.right:  parent.right
                    anchors.leftMargin:  6
                    anchors.rightMargin: 6
                    height: 2
                    radius: 1
                    color:   main.accent
                    opacity: mbi.highlighted ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }
            }

            // Padding interne du bouton
            leftPadding:  14
            rightPadding: 14
        }

        // ── FILE ──────────────────────────────────────────────────
        Menu {
            title: qsTr("File")

            background: Rectangle {
                implicitWidth:  200
                radius:         10
                color:          main.panel
                border.color:   main.line
                border.width:   1
            }

            MenuItem {
                text: qsTr("New Job")
                icon.name: "document-new"
                onTriggered: mainScreen.newJobRequested()

                contentItem: Text {
                    text:             parent.text
                    font.pixelSize:   13
                    color:            parent.highlighted ? main.txt : main.txtSoft
                    leftPadding:      parent.indicator ? parent.indicator.width : 0
                    verticalAlignment: Text.AlignVCenter
                    Behavior on color { ColorAnimation { duration: 80 } }
                }

                background: Rectangle {
                    implicitHeight: 40
                    radius:  6
                    color:   parent.highlighted ? main.panelHi : "transparent"
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            // Séparateur visuel avant Clear
            MenuSeparator {
                contentItem: Rectangle {
                    implicitHeight: 1
                    color: main.line
                }
            }


            MenuItem {
                text: qsTr("Exit")
                icon.name: "application-exit"
                onTriggered: {
                    Qt.quit()
                }

                contentItem: Text {
                    text:             parent.text
                    font.pixelSize:   13
                    color:            parent.highlighted ? main.txt : main.txtSoft
                    leftPadding:      parent.indicator ? parent.indicator.width : 0
                    verticalAlignment: Text.AlignVCenter
                    Behavior on color { ColorAnimation { duration: 80 } }
                }

                background: Rectangle {
                    implicitHeight: 40
                    radius:  6
                    color:   parent.highlighted ? main.panelHi : "transparent"
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }


        }

        // ── QUEUE ─────────────────────────────────────────────────
        Menu {
            title: qsTr("Queue")

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: qsTr("Add")
                icon.name: "list-add"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("Start")
                onTriggered: buildQueue.startQueue()
                icon.name: "media-playback-start"
                contentItem: Text {
                    text: parent.text;
                    font.pixelSize: 13;
                    color: parent.highlighted ? main.txt : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } }

                }
                background: Rectangle {
                    implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            MenuItem {
                text: qsTr("Pause")
                onTriggered: buildQueue.pauseQueue()
                icon.name: "media-playback-pause"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle {
                    implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            MenuItem {
                text: qsTr("Cancel Running")
                onTriggered: buildQueue.cancelJob("")
                icon.name: "media-playback-stop"
                contentItem: Text {
                    text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.red : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.redSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            // Séparateur visuel avant Clear
            MenuSeparator {
                contentItem: Rectangle {
                    implicitHeight: 1
                    color: main.line
                }
            }

            MenuItem {
                text: qsTr("Clear")
                onTriggered: buildQueue.clearAll()
                icon.name: "edit-clear"
                contentItem: Text {
                    text: parent.text;
                    font.pixelSize: 13;
                    color: parent.highlighted ? main.txt : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
                background: Rectangle {

                    implicitHeight: 40; radius: 6;
                    color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }
        }

        // ── DATA ──────────────────────────────────────────────────
        Menu {
            title: qsTr("Data")

            background: Rectangle {
                implicitWidth: 200
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: qsTr("Export")
                onTriggered: exportDialog.open()
                icon.name: "document-save"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("Import")
                onTriggered: importDialog.open()
                icon.name: "document-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: qsTr("Reset")
                icon.name: "view-refresh"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.red : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.redSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── TOOLS ─────────────────────────────────────────────────
        Menu {
            title: qsTr("Tools")

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: qsTr("Open Logs Folder")
                onTriggered: buildQueue.openLogsFolder()
                icon.name: "folder-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("Unreal Engine")
                icon.name: "applications-games"
                onTriggered: {
                    settingsDialog.page = 0
                    settingsDialog.open()
                }
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("Settings")
                icon.name: "document-properties"
                onTriggered: settingsDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── HELP / INFOS ──────────────────────────────────────────
        Menu {
            title: qsTr("Help / Infos")

            background: Rectangle {
                implicitWidth: 220
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: qsTr("Documentation")
                icon.name: "address-book-new"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("Report Issue")
                icon.name: "dialog-warning"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: updateChecker.checking ? qsTr("Checking...") : qsTr("Check Update")
                enabled: !updateChecker.checking
                icon.name: "system-software-update"
                onTriggered: {
                    updateChecker.checkNow()
                    updateDialog.open()
                }
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.accent : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.accentSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: qsTr("About Us")
                icon.name: "help-about"
                onTriggered: aboutDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }
    }

    // ── Fond de la fenêtre ────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: main.bg
    }

    MainScreen {
        id: mainScreen
        anchors.fill: parent
    }

    // ── Settings Dialog ────────────────────────────────────────
    Dialog {
            id: settingsDialog

            //! Rubrique affichee : index dans la barre laterale.
            property int page: 0

            //! Chemin des journaux, relu quand le reglage change.
            //
            // logsFolder() est une methode, pas une propriete : une liaison
            // dessus ne se reevaluerait jamais. On la relit sur le signal.
            property string logsFolderText: ""

            Connections {
                target: buildQueue
                function onLogsFolderChanged() {
                    settingsDialog.logsFolderText = buildQueue.logsFolder()
                }
            }

            // Rouvrir sur la derniere rubrique consultee laisserait
            // croire que le dialogue a change de contenu.
            onOpened: {
                page = 0
                logsFolderText = buildQueue.logsFolder()
            }

            // Voile modal sombre. Le style Material en applique un clair par
            // defaut, qui delavait toute la fenetre derriere le dialogue.
            Overlay.modal: Rectangle {
                color: Qt.rgba(0, 0, 0, 0.62)
            }
            // Elargi avec la barre laterale : a 620 les chemins d engine
            // etaient tronques a "C:/Pr...E_5.4", ce qui ne dit plus rien.
            width: 780
            height: 620
            x: Math.round((parent.width  - width)  / 2)
            y: Math.round((parent.height - height) / 2)
            modal: true

            background: Rectangle {
                radius: 16
                color: main.panel
                border.color: main.line
                border.width: 1
            }

            header: Rectangle {
                height: 56
                color: "transparent"
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 24
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Settings")
                    font.pixelSize: 16
                    font.bold: true
                    color: main.txt
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: main.line
                }
            }

            contentItem: Rectangle {
                // Fond sombre explicite : sans lui, le style Material applique
                // une surcouche d elevation claire sur la zone de contenu, qui
                // tranchait avec l en-tete et le pied restes sombres.
                color: main.panel

                RowLayout {
                    anchors.fill: parent
                    spacing: 0

                    // ── Rubriques ─────────────────────────────────────
                    Rectangle {
                        Layout.preferredWidth: 172
                        Layout.fillHeight: true
                        color: main.bgSoft

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.topMargin: 12
                            spacing: 2

                            Repeater {
                                model: [qsTr("Unreal Engine"),
                                        qsTr("Build"),
                                        qsTr("Logs")]

                                delegate: Rectangle {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 8
                                    Layout.rightMargin: 8
                                    implicitHeight: 38
                                    radius: 8
                                    color: settingsDialog.page === index
                                             ? main.accentSoft
                                             : (catHov.hovered ? main.panelHi
                                                               : "transparent")

                                    // Un liseré sur la rubrique active : la
                                    // seule teinte de fond ne se distingue pas
                                    // assez du panneau voisin.
                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 3
                                        height: 18
                                        radius: 2
                                        color: main.accent
                                        visible: settingsDialog.page === index
                                    }

                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left
                                        anchors.leftMargin: 16
                                        text: modelData
                                        font.pixelSize: 13
                                        color: settingsDialog.page === index
                                                 ? main.txt : main.txtSoft
                                    }

                                    HoverHandler { id: catHov }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: settingsDialog.page = index
                                    }
                                }
                            }

                            Item { Layout.fillHeight: true }
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        color: main.line
                    }

                    // ── Page affichée ─────────────────────────────────
                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: settingsDialog.page

                        // -- Unreal Engine --------------------------------
                        ScrollView {
                            id: unrealPage
                            clip: true

                            ColumnLayout {
                                // Surtout pas `parent.width` : le ScrollView
                                // deduit sa taille de contenu de cette colonne,
                                // qui la deduirait du contenu du ScrollView. La
                                // largeur retombait bien en deca du viewport et
                                // les chemins etaient ecrases contre la gauche.
                                width: unrealPage.availableWidth
                                spacing: 0

                                Label {
                                    text: qsTr("INSTALLATIONS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: main.txtDim
                                    font.letterSpacing: 0.9
                                    Layout.leftMargin: 20
                                    Layout.topMargin: 20
                                    Layout.bottomMargin: 8
                                }

                                // Liste dynamique : autant de lignes que
                                // d engines reellement installes.
                                Repeater {
                                    model: unrealInstalls

                                    delegate: SettingsUbtRow {
                                        label:    model.displayName
                                        pathText: model.enginePath
                                        removable: true
                                        warning:  !model.usable
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: 8

                                        onBrowseClicked: settingsManager.browseUbtPath(model.version)
                                        onRemoveClicked: settingsManager.removeUnrealInstall(model.version)
                                    }
                                }

                                // Etat vide : sans cela l utilisateur voit une
                                // zone nue et ne sait pas quoi faire.
                                Label {
                                    visible: unrealInstalls.count === 0
                                    text: qsTr("No Unreal Engine installation found.")
                                          + "\n" + qsTr("Use Detect or Add below.")
                                    font.pixelSize: 12
                                    color: main.txtDim
                                    Layout.leftMargin: 20
                                    Layout.topMargin: 4
                                    Layout.bottomMargin: 8
                                }

                                RowLayout {
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.topMargin: 12
                                    Layout.bottomMargin: 20
                                    Layout.fillWidth: true
                                    spacing: 10

                                    SettingsActionButton {
                                        label: settingsManager.detecting
                                                 ? qsTr("Detecting...")
                                                 : qsTr("Detect installed")
                                        preferredWidth: 150
                                        busy: settingsManager.detecting
                                        onClicked: settingsManager.detectUnrealInstallsAsync()
                                    }

                                    SettingsActionButton {
                                        label: qsTr("Add engine...")
                                        preferredWidth: 130
                                        onClicked: settingsManager.browseUnrealInstall()
                                    }

                                    Item { Layout.fillWidth: true }
                                }
                            }
                        }

                        // -- Build ----------------------------------------
                        ScrollView {
                            id: buildPage
                            clip: true

                            ColumnLayout {
                                width: buildPage.availableWidth
                                spacing: 0

                                Label {
                                    text: qsTr("CONCURRENCY")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: main.txtDim
                                    font.letterSpacing: 0.9
                                    Layout.leftMargin: 20
                                    Layout.topMargin: 20
                                    Layout.bottomMargin: 8
                                }

                                RowLayout {
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.fillWidth: true
                                    spacing: 12

                                    Label {
                                        text: qsTr("Parallel builds")
                                        font.pixelSize: 13
                                        color: main.txtDim
                                        Layout.preferredWidth: 120
                                    }

                                    // Montre, mais verrouille. Le laisser
                                    // actif reviendrait a proposer un reglage
                                    // qui ne fait perdre que des builds.
                                    SpinBox {
                                        enabled: false
                                        from: 1
                                        to: 8
                                        value: settingsManager.maxParallelJobs
                                    }

                                    Label {
                                        text: qsTr("plugin at a time")
                                        font.pixelSize: 12
                                        color: main.txtDim
                                    }

                                    Item { Layout.fillWidth: true }
                                }

                                // L explication tient juste sous le reglage :
                                // griser un champ sans dire pourquoi passe pour
                                // un bug.
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.topMargin: 14
                                    Layout.bottomMargin: 20
                                    implicitHeight: whyColumn.implicitHeight + 36
                                    radius: 10
                                    color: main.bgSoft
                                    border.color: main.line
                                    border.width: 1

                                    ColumnLayout {
                                        id: whyColumn
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 18
                                        spacing: 8

                                        Label {
                                            text: qsTr("Locked to one plugin at a time")
                                            font.pixelSize: 12
                                            font.bold: true
                                            color: main.amber
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            wrapMode: Text.WordWrap
                                            font.pixelSize: 12
                                            color: main.txtSoft
                                            text: qsTr("Building two plugins at once was measured, and it "
                                                     + "saves nothing:")
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            wrapMode: Text.WordWrap
                                            font.pixelSize: 12
                                            color: main.txtSoft
                                            text: qsTr("On the same engine version, AutomationTool holds a "
                                                     + "mutex and the second build simply waits — 2 min 15 s "
                                                     + "of waiting in our measurement, for the same total "
                                                     + "time as queueing it.")
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            wrapMode: Text.WordWrap
                                            font.pixelSize: 12
                                            color: main.txtSoft
                                            text: qsTr("On different engine versions they do run together, and "
                                                     + "they fight over one file Unreal shares between every "
                                                     + "build on the account. Five builds died that way in a "
                                                     + "single run.")
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            wrapMode: Text.WordWrap
                                            font.pixelSize: 11
                                            color: main.txtDim
                                            text: qsTr("The limit will be reopened if a way to make it pay is "
                                                     + "found. Until then it stays locked rather than costing "
                                                     + "you builds.")
                                        }
                                    }
                                }
                            }
                        }

                        // -- Logs -----------------------------------------
                        ScrollView {
                            id: logsPage
                            clip: true

                            ColumnLayout {
                                width: logsPage.availableWidth
                                spacing: 0

                                Label {
                                    text: qsTr("BUILD LOGS")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: main.txtDim
                                    font.letterSpacing: 0.9
                                    Layout.leftMargin: 20
                                    Layout.topMargin: 20
                                    Layout.bottomMargin: 8
                                }

                                Label {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.bottomMargin: 10
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 12
                                    color: main.txtSoft
                                    text: qsTr("One file per job is kept here, so a build can be read back "
                                             + "long after its log was cleared from the panel.")
                                }

                                // Le chemin en toutes lettres : sans lui il faut
                                // aller le deviner dans AppData.
                                // Encadre plutot que texte nu : le chemin est
                                // maintenant modifiable, il doit se lire comme
                                // une valeur et non comme une note.
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.bottomMargin: 14
                                    implicitHeight: logsPathLabel.implicitHeight + 20
                                    radius: 10
                                    color: main.bgSoft
                                    border.color: main.lineSoft
                                    border.width: 1

                                    Label {
                                        id: logsPathLabel
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 12
                                        wrapMode: Text.WrapAnywhere
                                        font.pixelSize: 11
                                        font.family: "Courier New"
                                        color: main.txtSoft
                                        text: settingsDialog.logsFolderText
                                    }
                                }

                                RowLayout {
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.fillWidth: true
                                    spacing: 10

                                    SettingsActionButton {
                                        label: qsTr("Open folder")
                                        preferredWidth: 120
                                        onClicked: buildQueue.openLogsFolder()
                                    }

                                    SettingsActionButton {
                                        label: qsTr("Change location...")
                                        preferredWidth: 160
                                        onClicked: settingsManager.browseLogsPath()
                                    }

                                    // N apparait que lorsqu il y a quelque chose
                                    // a annuler : un bouton qui ne fait rien est
                                    // pire qu absent.
                                    SettingsActionButton {
                                        visible: settingsManager.logsPath !== ""
                                        label: qsTr("Reset")
                                        preferredWidth: 80
                                        onClicked: settingsManager.resetLogsPath()
                                    }

                                    // Deux temps plutot qu un dialogue imbrique :
                                    // la confirmation reste sur place, et un clic
                                    // ailleurs la retire.
                                    SettingsActionButton {
                                        id: deleteLogsButton
                                        property bool armed: false

                                        label: armed ? qsTr("Click again to confirm")
                                                     : qsTr("Delete all logs")
                                        preferredWidth: armed ? 190 : 150
                                        danger: armed
                                        onClicked: {
                                            if (!armed) {
                                                armed = true
                                                return
                                            }
                                            armed = false
                                            logsResult.removed = buildQueue.clearLogs()
                                            logsResult.shown   = true
                                        }
                                    }

                                    Item { Layout.fillWidth: true }
                                }

                                Label {
                                    id: logsResult
                                    property int  removed: 0
                                    property bool shown:   false

                                    visible: shown
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.topMargin: 12
                                    Layout.bottomMargin: 20
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 12
                                    color: main.green
                                    text: removed === 0
                                            ? qsTr("Nothing to delete.")
                                            : qsTr("%n log file(s) deleted.", "", removed)
                                }

                                Label {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.leftMargin: 20
                                    Layout.rightMargin: 20
                                    Layout.topMargin: 12
                                    Layout.bottomMargin: 20
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 11
                                    color: main.txtDim
                                    text: qsTr("A log a running build is still writing to is kept. "
                                             + "Changing the location moves new logs only — the ones "
                                             + "already written stay where they are.")
                                }
                            }
                        }
                    }
                }
            }

            footer: Rectangle {
                height: 64
                color: "transparent"
                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: main.line
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        width: 90
                        height: 36
                        radius: 10
                        color: main.panelHi
                        border.color: main.lineSoft
                        border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: qsTr("Cancel")
                            font.pixelSize: 13
                            color: main.txtSoft
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsDialog.close()
                        }
                    }
                    Rectangle {
                        width: 90
                        height: 36
                        radius: 10
                        color: main.accent
                        Label {
                            anchors.centerIn: parent
                            text: qsTr("Save")
                            font.pixelSize: 13
                            font.bold: true
                            color: "white"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsDialog.close()
                            // sera relié à settingsManager.save() en C++
                        }
                    }
                }
            }
        }


    // ── Dialogue de mise a jour ────────────────────────────────────
    //
    // Uniquement ouvert quand l utilisateur demande la verification depuis le
    // menu. La verification au demarrage reste silencieuse : elle ne doit pas
    // s interposer entre l utilisateur et ses builds.
    // ── About us ──────────────────────────────────────────────────
    Dialog {
        id: aboutDialog

        /*!
         * Les liens publics, en un seul endroit.
         *
         * Une entree dont l url est vide n est pas affichee : mieux vaut ne
         * rien montrer qu un lien mort. Renseigner une url la fait apparaitre,
         * rien d autre n est a toucher.
         */
        readonly property var links: [
            { label: qsTr("Website"),     url: "" },
            { label: qsTr("Discord"),     url: "" },
            { label: qsTr("YouTube"),     url: "" },
            { label: qsTr("FAB"),         url: "" },
            { label: qsTr("Source code"), url: "https://github.com/Mecanes-Org/PluginBuilder-nextgen" }
        ]

        // Voile modal sombre, comme les autres dialogues : le style Material
        // en pose un clair qui delave la fenetre derriere.
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.62) }

        width: 460
        height: implicitHeight
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)
        modal: true

        leftPadding: 24
        rightPadding: 24
        bottomPadding: 8

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        header: Rectangle {
            implicitHeight: 56
            color: "transparent"
            Label {
                anchors.left: parent.left
                anchors.leftMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("About us")
                font.pixelSize: 16
                font.bold: true
                color: main.txt
            }
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: main.line
            }
        }

        contentItem: ColumnLayout {
            spacing: 6

            Label {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.topMargin: 14
                text: "Plugin Builder Next Gen"
                font.pixelSize: 15
                font.bold: true
                color: main.txt
            }

            Label {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.bottomMargin: 10
                wrapMode: Text.WordWrap
                font.pixelSize: 12
                color: main.txtSoft
                text: qsTr("Build and package Unreal Engine plugins for FAB, "
                         + "across every engine version, from one screen.")
            }

            Repeater {
                model: aboutDialog.links

                delegate: Rectangle {
                    // Une url vide veut dire "pas encore publie" : on ne
                    // montre pas une ligne sur laquelle cliquer ne ferait rien.
                    visible: modelData.url !== ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: visible ? 40 : 0
                    radius: 8
                    color: linkHov.hovered ? main.panelHi : "transparent"
                    Behavior on color { ColorAnimation { duration: 90 } }

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: 12
                        text: modelData.label
                        font.pixelSize: 13
                        color: linkHov.hovered ? main.accent : main.txt
                    }

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        text: modelData.url.replace(/^https?:\/\//, "")
                        font.pixelSize: 11
                        color: main.txtDim
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, parent.width - 160)
                    }

                    HoverHandler { id: linkHov }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Qt.openUrlExternally(modelData.url)
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.topMargin: 12
                Layout.bottomMargin: 6
                wrapMode: Text.WordWrap
                font.pixelSize: 11
                color: main.txtDim
                text: qsTr("Links open in your browser.")
            }
        }

        footer: Rectangle {
            implicitHeight: 60
            color: "transparent"
            Button {
                anchors.right: parent.right
                anchors.rightMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Close")
                onClicked: aboutDialog.close()
            }
        }
    }

    Dialog {
        id: updateDialog

        // Voile modal sombre. Le style Material en applique un clair par
        // defaut, qui delavait toute la fenetre derriere le dialogue.
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.62)
        }
        width: 460
        // Hauteur fixe : le message d erreur du serveur peut etre long, et une
        // hauteur implicite laissait le texte deborder sur le pied de page.
        height: 280
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)
        modal: true

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        header: Rectangle {
            height: 52
            color: "transparent"
            Label {
                anchors.left: parent.left
                anchors.leftMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Software update")
                font.pixelSize: 15
                font.bold: true
                color: main.txt
            }
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: main.line
            }
        }

        contentItem: Rectangle {
            color: main.panel

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10

                Label {
                    text: updateChecker.checking
                          ? qsTr("Checking for updates...")
                          : (updateChecker.statusMessage !== ""
                             ? updateChecker.statusMessage
                             : qsTr("No check has run yet."))
                    font.pixelSize: 13
                    color: updateChecker.updateAvailable ? main.accent : main.txtSoft
                    wrapMode: Text.WordWrap
                    // Un message serveur verbeux est tronque plutot que de
                    // pousser le reste du dialogue hors de l ecran.
                    elide: Text.ElideRight
                    maximumLineCount: 4
                    Layout.fillWidth: true
                    Layout.maximumHeight: 80
                }

                Label {
                    text: qsTr("Installed version: %1").arg(updateChecker.currentVersion)
                    font.pixelSize: 12
                    color: main.txtDim
                }

                Item { Layout.fillHeight: true }
            }
        }

        footer: Rectangle {
            height: 60
            color: "transparent"
            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: main.line
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10
                Item { Layout.fillWidth: true }

                Rectangle {
                    width: 90
                    height: 34
                    radius: 10
                    color: main.panelHi
                    border.color: main.lineSoft
                    border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Close")
                        font.pixelSize: 13
                        color: main.txtSoft
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: updateDialog.close()
                    }
                }

                // N apparait que s il y a reellement quelque chose a telecharger.
                // Rien n est installe automatiquement : le lien s ouvre dans le
                // navigateur et l utilisateur decide.
                Rectangle {
                    visible: updateChecker.updateAvailable
                    width: 150
                    height: 34
                    radius: 10
                    color: main.accent
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Open release page")
                        font.pixelSize: 13
                        font.bold: true
                        color: "white"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            updateChecker.openReleasePage()
                            updateDialog.close()
                        }
                    }
                }
            }
        }
    }

    // ── Dialogs Export / Import ────────────────────────────────────
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON files (*.json)"]
        onAccepted: buildQueue.exportJobs(
            decodeURIComponent(selectedFile.toString().replace("file:///", "")))
    }

    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON files (*.json)"]
        onAccepted: buildQueue.importJobs(
            decodeURIComponent(selectedFile.toString().replace("file:///", "")))
    }
}

