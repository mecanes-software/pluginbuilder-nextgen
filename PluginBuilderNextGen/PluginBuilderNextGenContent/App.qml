import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import PluginBuilderNextGen

ApplicationWindow {
    id: main
    width: 1280
    height: 860
    minimumWidth: 800
    minimumHeight: 700
    visible: true
    title: "Plugin Builder Next Gen"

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
            title: "File"

            background: Rectangle {
                implicitWidth:  200
                radius:         10
                color:          main.panel
                border.color:   main.line
                border.width:   1
            }

            MenuItem {
                text: "New Job"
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
                text: "Exit"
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
            title: "Queue"

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Add"
                icon.name: "list-add"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Start"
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
                text: "Pause"
                icon.name: "media-playback-pause"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle {
                    implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            MenuItem {
                text: "Cancel Running"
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
                text: "Clear"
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
            title: "Data"

            background: Rectangle {
                implicitWidth: 200
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Export"
                icon.name: "document-save"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Import"
                icon.name: "document-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: "Reset"
                icon.name: "view-refresh"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.red : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.redSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── TOOLS ─────────────────────────────────────────────────
        Menu {
            title: "Tools"

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Open Logs Folder"
                icon.name: "folder-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Settings"
                icon.name: "document-properties"
                onTriggered: settingsDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── HELP / INFOS ──────────────────────────────────────────
        Menu {
            title: "Help / Infos"

            background: Rectangle {
                implicitWidth: 220
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Documentation"
                icon.name: "address-book-new"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Report Issue"
                icon.name: "dialog-warning"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: "Check Update"
                icon.name: "system-software-update"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.accent : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.accentSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "About Us"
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
            width: 560
            height: 440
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
                    text: "Settings"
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

            contentItem: ScrollView {
                clip: true
                ColumnLayout {
                    width: parent.width
                    spacing: 0

                    Label {
                        text: "UNREAL ENGINE PATHS"
                        font.pixelSize: 11
                        font.bold: true
                        color: main.txtDim
                        font.letterSpacing: 0.9
                        Layout.leftMargin: 20
                        Layout.topMargin: 20
                        Layout.bottomMargin: 8
                    }

                    Repeater {
                        model: ["UE 5.1", "UE 5.2", "UE 5.3", "UE 5.4", "UE 5.5"]
                        delegate: Rectangle {
                            Layout.fillWidth: true
                            height: 54
                            color: "transparent"
                            Rectangle {
                                anchors.bottom: parent.bottom
                                anchors.left: parent.left
                                anchors.right: parent.right
                                height: 1
                                color: main.line
                            }
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 12
                                Label {
                                    text: modelData
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: main.txtSoft
                                    Layout.minimumWidth: 52
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 36
                                    radius: 10
                                    color: main.bgSoft
                                    border.color: main.lineSoft
                                    border.width: 1
                                    Label {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 12
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "Not configured"
                                        font.pixelSize: 12
                                        font.family: "Courier New"
                                        color: main.txtDim
                                    }
                                }
                                Rectangle {
                                    width: 80
                                    height: 36
                                    radius: 10
                                    color: main.panelHi
                                    border.color: main.lineSoft
                                    border.width: 1
                                    Label {
                                        anchors.centerIn: parent
                                        text: "Browse"
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: main.txtSoft
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        // sera relié au C++ (QFileDialog ou Q_INVOKABLE)
                                    }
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
                            text: "Cancel"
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
                            text: "Save"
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
}
