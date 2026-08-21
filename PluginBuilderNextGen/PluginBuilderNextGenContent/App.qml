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

            // Voile modal sombre. Le style Material en applique un clair par
            // defaut, qui delavait toute la fenetre derriere le dialogue.
            Overlay.modal: Rectangle {
                color: Qt.rgba(0, 0, 0, 0.62)
            }
            width: 620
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

                ScrollView {
                    anchors.fill: parent
                    clip: true

                    ColumnLayout {
                        width: parent.width
                        spacing: 0

                    Label {
                        text: qsTr("UNREAL ENGINE INSTALLATIONS")
                        font.pixelSize: 11
                        font.bold: true
                        color: main.txtDim
                        font.letterSpacing: 0.9
                        Layout.leftMargin: 20
                        Layout.topMargin: 20
                        Layout.bottomMargin: 8
                    }

                    // Liste dynamique : autant de lignes que d engines
                    // reellement installes. Remplace les cinq lignes UE 5.1
                    // a 5.5 qui etaient ecrites en dur ici et qui rendaient
                    // les versions plus recentes inatteignables.
                    Repeater {
                        model: unrealInstalls

                        delegate: SettingsUbtRow {
                            label:    model.displayName
                            pathText: model.enginePath
                            removable: true
                            warning:  !model.usable
                            Layout.fillWidth: true
                            // De l air entre les installations : collees, les
                            // lignes se lisaient comme un seul bloc.
                            Layout.bottomMargin: 8

                            onBrowseClicked: settingsManager.browseUbtPath(model.version)
                            onRemoveClicked: settingsManager.removeUnrealInstall(model.version)
                        }
                    }

                    // Etat vide : sans cela l utilisateur voit une zone
                    // blanche et ne sait pas quoi faire.
                    Label {
                        visible: unrealInstalls.count === 0
                        text: "No Unreal Engine installation found.
" +
                              "Use Detect or Add below."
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

                        Rectangle {
                            width: 150
                            height: 34
                            radius: 8
                            color: detectHov.hovered ? main.panelHi : main.panel
                            border.color: main.lineSoft
                            border.width: 1
                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Detect installed")
                                font.pixelSize: 12
                                color: main.txtSoft
                            }
                            HoverHandler { id: detectHov }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsManager.detectUnrealInstalls()
                            }
                        }

                        Rectangle {
                            width: 130
                            height: 34
                            radius: 8
                            color: addHov.hovered ? main.panelHi : main.panel
                            border.color: main.lineSoft
                            border.width: 1
                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Add engine...")
                                font.pixelSize: 12
                                color: main.txtSoft
                            }
                            HoverHandler { id: addHov }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsManager.browseUnrealInstall()
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    Label {
                        text: qsTr("BUILD")
                        font.pixelSize: 11
                        font.bold: true
                        color: main.txtDim
                        font.letterSpacing: 0.9
                        Layout.leftMargin: 20
                        Layout.bottomMargin: 8
                    }

                    // Nombre de builds simultanes. 2 par defaut : UAT sature
                    // deja plusieurs coeurs, au-dela la contention disque et
                    // memoire annule le gain.
                    RowLayout {
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        Layout.bottomMargin: 20
                        Layout.fillWidth: true
                        spacing: 12

                        Label {
                            text: qsTr("Parallel builds")
                            font.pixelSize: 13
                            color: main.txtSoft
                            Layout.preferredWidth: 130
                        }

                        SpinBox {
                            from: 1
                            to: 8
                            value: settingsManager.maxParallelJobs
                            onValueModified: settingsManager.maxParallelJobs = value
                        }

                        Label {
                            text: qsTr("plugins at the same time")
                            font.pixelSize: 12
                            color: main.txtDim
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // Le reglage reste ouvert, mais il ne faut pas laisser
                    // croire qu'augmenter ce nombre accelere quoi que ce soit :
                    // Unreal serialise deux builds sur la meme version, et les
                    // fait se disputer un fichier partage sur des versions
                    // differentes. Mesure sur une file de deux plugins.
                    Label {
                        // fillWidth seul ne suffit pas : la largeur implicite
                        // d un texte non enroule elargit toute la colonne, et le
                        // dialogue se met a defiler horizontalement. Une largeur
                        // preferee minuscule fait de la place disponible la base
                        // du calcul, et le texte s enroule.
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.leftMargin: 142
                        Layout.rightMargin: 20
                        Layout.bottomMargin: 16
                        text: qsTr("Leave at 1. Unreal serialises two builds on the same "
                                 + "engine version, and builds on different versions fight "
                                 + "over a shared file, so raising this costs reliability "
                                 + "without saving time.")
                        font.pixelSize: 11
                        color: main.txtDim
                        wrapMode: Text.WordWrap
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

