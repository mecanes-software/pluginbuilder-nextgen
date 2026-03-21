

/*
  MainScreen.ui.qml  —  "Fusion" Design  v3.0
  ──────────────────────────────────────────────────────────────────────
  Melds Design 1 (sidebar enrichie, stat cards, packaging rows avec notes,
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

Item {
    id: root
    width: 1600
    height: 960

    // ── Aliases vers MainScreen.qml ────────────────────────────────
    property alias browseBtnPluginPath: browseBtnPluginPath
    property alias pluginFilePath: pluginFilePath
    property alias browseBtnPluginDistPath: browseBtnPluginDistPath
    property alias pluginDistPath: pluginDistPath

    // ── Breakpoints ────────────────────────────────────────────────
    readonly property bool wide: width >= 1450
    readonly property bool medium: width >= 1100
    readonly property bool compact: width < 1100

    // ── Sidebar toggle (compact) ───────────────────────────────────
    property bool sidebarOpen: false

    // ── Palette ────────────────────────────────────────────────────
    readonly property color bg: "#0d1017"
    readonly property color bgSoft: "#131820"
    readonly property color panel: "#181f2b"
    readonly property color panelHi: "#1e2636"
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

    // ── Fond ───────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: root.bg
    }

    // ════════════════════════════════════════════════════════════════
    // ROOT LAYOUT
    // ════════════════════════════════════════════════════════════════
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ════════════════════════════════════════════════════════════
        // SIDEBAR
        // ════════════════════════════════════════════════════════════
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
                        spacing: 10

                        RowLayout {
                            spacing: 10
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
                                Label {
                                    text: "Build Queue"
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: root.txt
                                }
                                Label {
                                    text: "Monitor running jobs"
                                    font.pixelSize: 11
                                    color: root.txtDim
                                }
                            }
                        }

                        RowLayout {
                            spacing: 8
                            Rectangle {
                                width: activeLbl.implicitWidth + 18
                                height: 26
                                radius: 13
                                color: root.greenSoft
                                Label {
                                    id: activeLbl
                                    anchors.centerIn: parent
                                    text: "2 active"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.green
                                }
                            }
                            Rectangle {
                                width: queuedLbl.implicitWidth + 18
                                height: 26
                                radius: 13
                                color: Qt.rgba(1, 1, 1, 0.05)
                                Label {
                                    id: queuedLbl
                                    anchors.centerIn: parent
                                    text: "3 queued"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtSoft
                                }
                            }
                        }
                    }
                }

                Label {
                    text: "Current jobs"
                    font.pixelSize: 11
                    font.bold: true
                    color: root.txtSoft
                    Layout.topMargin: 14
                    Layout.leftMargin: 18
                }

                // ── Queue list ──────────────────────────────────────
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 10
                    spacing: 8
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    model: ListModel {
                        ListElement {
                            jName: "EOSAuth"
                            jMeta: "UE 5.3 · Win64"
                            jStatus: "building"
                            jProg: 62
                            jMsg: "Compiling and packaging"
                        }
                        ListElement {
                            jName: "SteamBridge"
                            jMeta: "UE 5.2 · Linux"
                            jStatus: "queued"
                            jProg: 0
                            jMsg: "Waiting for worker"
                        }
                        ListElement {
                            jName: "Achievements"
                            jMeta: "UE 5.4 · Mac"
                            jStatus: "building"
                            jProg: 31
                            jMsg: "Compiling and packaging"
                        }
                        ListElement {
                            jName: "Matchmaking"
                            jMeta: "UE 5.3 · Win64"
                            jStatus: "failed"
                            jProg: 74
                            jMsg: "Error in packaging phase"
                        }
                        ListElement {
                            jName: "CoreSDK"
                            jMeta: "UE 5.1 · Win64"
                            jStatus: "done"
                            jProg: 100
                            jMsg: "Artifacts exported successfully"
                        }
                    }

                    delegate: Rectangle {
                        id: jCard
                        width: ListView.view.width
                        height: jInner.implicitHeight + 26
                        radius: 14
                        color: jHov.hovered ? root.panelHi : root.panel
                        border.width: 1
                        border.color: jStatus === "building" ? Qt.rgba(
                                                                   0.353,
                                                                   0.663, 1.0,
                                                                   0.42) : root.line
                        Behavior on color {
                            ColorAnimation {
                                duration: 100
                            }
                        }
                        Behavior on border.color {
                            ColorAnimation {
                                duration: 100
                            }
                        }

                        ColumnLayout {
                            id: jInner
                            anchors.fill: parent
                            anchors.margins: 13
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle {
                                    width: 9
                                    height: 9
                                    radius: 5
                                    color: jStatus === "building" ? root.accent : jStatus === "done" ? root.green : jStatus === "failed" ? root.red : root.txtDim
                                }
                                ColumnLayout {
                                    spacing: 1
                                    Label {
                                        text: jName
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: jMeta
                                        font.pixelSize: 10
                                        color: root.txtDim
                                        font.family: "Courier New"
                                    }
                                }
                                Item {
                                    Layout.fillWidth: true
                                }
                                Rectangle {
                                    width: jPillLbl.implicitWidth + 14
                                    height: 20
                                    radius: 10
                                    color: jStatus === "building" ? root.accentSoft : jStatus === "done" ? root.greenSoft : jStatus === "failed" ? root.redSoft : Qt.rgba(1, 1, 1, 0.05)
                                    Label {
                                        id: jPillLbl
                                        anchors.centerIn: parent
                                        font.pixelSize: 10
                                        font.bold: true
                                        text: jStatus === "building" ? "Building" : jStatus === "done" ? "Done" : jStatus === "failed" ? "Failed" : "Queued"
                                        color: jStatus === "building" ? root.accent : jStatus === "done" ? root.green : jStatus === "failed" ? root.red : root.txtSoft
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 7
                                radius: 4
                                color: "#0a0e15"
                                border.color: Qt.rgba(1, 1, 1, 0.03)
                                border.width: 1
                                Rectangle {
                                    width: parent.width * (jProg / 100)
                                    height: parent.height
                                    radius: 4
                                    color: jStatus === "failed" ? root.red : jStatus === "done" ? root.green : root.accent
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: jMsg
                                    font.pixelSize: 10
                                    color: root.txtDim
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: jProg + "%"
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: root.txtSoft
                                }
                            }
                        }
                        HoverHandler {
                            id: jHov
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                        }
                    }
                }
            }
        }

        // ════════════════════════════════════════════════════════════
        // MAIN AREA
        // ════════════════════════════════════════════════════════════
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ── Top bar ─────────────────────────────────────────────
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

                    Rectangle {
                        visible: root.medium
                        width: ubtLbl.implicitWidth + 20
                        height: 30
                        radius: 15
                        color: root.greenSoft
                        border.color: Qt.rgba(0.224, 0.816, 0.561, 0.30)
                        border.width: 1
                        Label {
                            id: ubtLbl
                            anchors.centerIn: parent
                            text: "UBT ready"
                            font.pixelSize: 11
                            font.bold: true
                            color: root.green
                        }
                    }

                    Rectangle {
                        width: sdkLbl.implicitWidth + 20
                        height: 30
                        radius: 15
                        color: root.accentSoft
                        border.color: Qt.rgba(0.353, 0.663, 1.0, 0.28)
                        border.width: 1
                        Label {
                            id: sdkLbl
                            anchors.centerIn: parent
                            text: "Target SDK · UE 5.3"
                            font.pixelSize: 11
                            font.bold: true
                            color: root.accent
                        }
                    }
                }
            }

            // ── Scrollable form ──────────────────────────────────────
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

                        // ── STAT CARDS ──────────────────────────────
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Rectangle {
                                Layout.fillWidth: true
                                height: statW.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                ColumnLayout {
                                    id: statW
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 4
                                    Label {
                                        text: "Workers"
                                        font.pixelSize: 11
                                        color: root.txtDim
                                    }
                                    Label {
                                        text: "4 parallel builds"
                                        font.pixelSize: 20
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: "Multi-plugin orchestration"
                                        font.pixelSize: 11
                                        color: root.txtSoft
                                    }
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                height: statO.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                ColumnLayout {
                                    id: statO
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 4
                                    Label {
                                        text: "Output"
                                        font.pixelSize: 11
                                        color: root.txtDim
                                    }
                                    Label {
                                        text: "3 artifacts ready"
                                        font.pixelSize: 20
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: "ZIP + FAB + clean export"
                                        font.pixelSize: 11
                                        color: root.txtSoft
                                    }
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                height: statQ.implicitHeight + 28
                                radius: 16
                                color: root.panel
                                border.color: root.line
                                border.width: 1
                                ColumnLayout {
                                    id: statQ
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 4
                                    Label {
                                        text: "Quality"
                                        font.pixelSize: 11
                                        color: root.txtDim
                                    }
                                    Label {
                                        text: "Checks enabled"
                                        font.pixelSize: 20
                                        font.bold: true
                                        color: root.txt
                                    }
                                    Label {
                                        text: "Validation before export"
                                        font.pixelSize: 11
                                        color: root.txtSoft
                                    }
                                }
                            }
                        }

                        // ── PATHS ───────────────────────────────────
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
                                                                text: "Select your .uplugin source file…"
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
                                                        cursorShape: Qt.PointingHandCursor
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
                                                                text: "Select output / distribution folder…"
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
                                                        cursorShape: Qt.PointingHandCursor
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── PLUGIN METADATA ─────────────────────────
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
                                    text: "PLUGIN METADATA"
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
                                                    background: Item {}
                                                    leftPadding: 14
                                                    font.pixelSize: 13
                                                    color: root.txt
                                                    placeholderText: "Ex: EOSAuth"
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
                                                text: "Build profile"
                                                font.pixelSize: 12
                                                font.bold: true
                                                color: root.txtSoft
                                            }
                                            ComboBox {
                                                width: parent.width
                                                model: ["Production", "Debug"]
                                                font.pixelSize: 13
                                                background: Rectangle {
                                                    radius: 12
                                                    color: root.bgSoft
                                                    border.color: parent.activeFocus ? root.accent : root.lineSoft
                                                    border.width: 1
                                                }
                                                contentItem: Label {
                                                    leftPadding: 14
                                                    rightPadding: 14
                                                    text: parent.displayText
                                                    font: parent.font
                                                    color: root.txt
                                                    verticalAlignment: Text.AlignVCenter
                                                }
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
                                            ComboBox {
                                                enabled: false
                                                width: parent.width
                                                model: ["Normal", "High", "Urgent"]
                                                font.pixelSize: 13
                                                background: Rectangle {
                                                    radius: 12
                                                    color: root.bgSoft
                                                    border.color: parent.activeFocus ? root.accent : root.lineSoft
                                                    border.width: 1
                                                }
                                                contentItem: Label {
                                                    leftPadding: 14
                                                    rightPadding: 14
                                                    text: parent.displayText
                                                    font: parent.font
                                                    color: root.txt
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── UE VERSIONS (toggle-chips) ───────────────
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
                                    text: "UNREAL ENGINE VERSIONS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle {
                                    id: ue51
                                    property bool checked: false
                                    width: ue51L.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (ue51H.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (ue51H.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: ue51L
                                        anchors.centerIn: parent
                                        text: "UE 5.1"
                                        font.pixelSize: 13
                                        font.bold: ue51.checked
                                        color: ue51.checked ? root.accent : (ue51H.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: ue51H
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ue51.checked = !ue51.checked
                                    }
                                }
                                Rectangle {
                                    id: ue52
                                    property bool checked: false
                                    width: ue52L.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (ue52H.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (ue52H.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: ue52L
                                        anchors.centerIn: parent
                                        text: "UE 5.2"
                                        font.pixelSize: 13
                                        font.bold: ue52.checked
                                        color: ue52.checked ? root.accent : (ue52H.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: ue52H
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ue52.checked = !ue52.checked
                                    }
                                }
                                Rectangle {
                                    id: ue53
                                    property bool checked: true
                                    width: ue53L.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (ue53H.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (ue53H.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: ue53L
                                        anchors.centerIn: parent
                                        text: "UE 5.3"
                                        font.pixelSize: 13
                                        font.bold: ue53.checked
                                        color: ue53.checked ? root.accent : (ue53H.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: ue53H
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ue53.checked = !ue53.checked
                                    }
                                }
                                Rectangle {
                                    id: ue54
                                    property bool checked: true
                                    width: ue54L.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (ue54H.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (ue54H.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: ue54L
                                        anchors.centerIn: parent
                                        text: "UE 5.4"
                                        font.pixelSize: 13
                                        font.bold: ue54.checked
                                        color: ue54.checked ? root.accent : (ue54H.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: ue54H
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ue54.checked = !ue54.checked
                                    }
                                }
                                Rectangle {
                                    id: ue55
                                    property bool checked: false
                                    width: ue55L.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (ue55H.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (ue55H.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: ue55L
                                        anchors.centerIn: parent
                                        text: "UE 5.5"
                                        font.pixelSize: 13
                                        font.bold: ue55.checked
                                        color: ue55.checked ? root.accent : (ue55H.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: ue55H
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ue55.checked = !ue55.checked
                                    }
                                }
                            }
                        }

                        // ── PLATFORMS (toggle-chips) ─────────────────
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
                                    text: "TARGET PLATFORMS"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: root.txtDim
                                    font.letterSpacing: 0.9
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle {
                                    id: platWin
                                    property bool checked: true
                                    width: platWinL.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (platWinH.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (platWinH.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: platWinL
                                        anchors.centerIn: parent
                                        text: "Win64"
                                        font.pixelSize: 13
                                        font.bold: platWin.checked
                                        color: platWin.checked ? root.accent : (platWinH.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: platWinH
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: platWin.checked = !platWin.checked
                                    }
                                }
                                Rectangle {
                                    id: platLin
                                    property bool checked: true
                                    width: platLinL.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (platLinH.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (platLinH.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: platLinL
                                        anchors.centerIn: parent
                                        text: "Linux"
                                        font.pixelSize: 13
                                        font.bold: platLin.checked
                                        color: platLin.checked ? root.accent : (platLinH.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: platLinH
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: platLin.checked = !platLin.checked
                                    }
                                }
                                Rectangle {
                                    id: platMac
                                    property bool checked: false
                                    width: platMacL.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (platMacH.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (platMacH.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: platMacL
                                        anchors.centerIn: parent
                                        text: "Mac"
                                        font.pixelSize: 13
                                        font.bold: platMac.checked
                                        color: platMac.checked ? root.accent : (platMacH.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: platMacH
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: platMac.checked = !platMac.checked
                                    }
                                }
                                Rectangle {
                                    id: platAnd
                                    property bool checked: false
                                    width: platAndL.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (platAndH.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (platAndH.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: platAndL
                                        anchors.centerIn: parent
                                        text: "Android"
                                        font.pixelSize: 13
                                        font.bold: platAnd.checked
                                        color: platAnd.checked ? root.accent : (platAndH.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: platAndH
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: platAnd.checked = !platAnd.checked
                                    }
                                }
                                Rectangle {
                                    id: platIOS
                                    property bool checked: false
                                    width: platIOSL.implicitWidth + 28
                                    height: 34
                                    radius: 17
                                    color: checked ? root.accentSoft : (platIOSH.hovered ? root.panelHi : root.panel)
                                    border.color: checked ? root.accent : (platIOSH.hovered ? root.lineSoft : root.line)
                                    border.width: 1
                                    Behavior on color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Behavior on border.color {
                                        ColorAnimation {
                                            duration: 100
                                        }
                                    }
                                    Label {
                                        id: platIOSL
                                        anchors.centerIn: parent
                                        text: "iOS"
                                        font.pixelSize: 13
                                        font.bold: platIOS.checked
                                        color: platIOS.checked ? root.accent : (platIOSH.hovered ? root.txt : root.txtSoft)
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                    }
                                    HoverHandler {
                                        id: platIOSH
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: platIOS.checked = !platIOS.checked
                                    }
                                }
                            }
                        }

                        // ── PACKAGING OPTIONS ────────────────────────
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
                                    text: "PACKAGING OPTIONS"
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
                                                    text: "Marketplace-ready structure"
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
                                            cursorShape: Qt.PointingHandCursor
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
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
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
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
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
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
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
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: opt5.checked = !opt5.checked
                                        }
                                    }
                                }
                            }
                        }

                        // ── ACTION CENTER ────────────────────────────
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

                                // Button Layout
                                RowLayout {
                                    spacing: 12 // ← espace entre les deux boutons
                                    Layout.alignment: Qt.AlignRight // ← aligné verticalement au centre

                                    Rectangle {
                                        id: addQBtn
                                        Layout.preferredWidth: addQLbl.implicitWidth
                                                               + 44 // ← Layout.preferredWidth
                                        Layout.preferredHeight: 44 // ← Layout.preferredHeight
                                        Layout.alignment: Qt.AlignVCenter
                                        radius: 12
                                        color: addQH.hovered ? root.panelSoft : root.panelHi
                                        border.color: addQH.hovered ? root.lineSoft : root.line
                                        border.width: 1
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Behavior on border.color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        RowLayout {
                                            anchors.centerIn: parent
                                            spacing: 8
                                            Label {
                                                text: "+"
                                                font.pixelSize: 16
                                                color: addQH.hovered ? root.txt : root.txtSoft
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 100
                                                    }
                                                }
                                            }
                                            Label {
                                                id: addQLbl
                                                text: "Add to queue"
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: addQH.hovered ? root.txt : root.txtSoft
                                                Behavior on color {
                                                    ColorAnimation {
                                                        duration: 100
                                                    }
                                                }
                                            }
                                        }
                                        HoverHandler {
                                            id: addQH
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                    }

                                    Rectangle {
                                        id: buildBtn
                                        Layout.preferredWidth: buildLbl.implicitWidth
                                                               + 54 // ← Layout.preferredWidth
                                        Layout.preferredHeight: 44 // ← Layout.preferredHeight
                                        width: buildLbl.implicitWidth + 54
                                        height: 44
                                        radius: 12
                                        color: buildH.hovered ? root.accentHov : root.accent
                                        Behavior on color {
                                            ColorAnimation {
                                                duration: 100
                                            }
                                        }
                                        Rectangle {
                                            anchors.fill: parent
                                            radius: parent.radius
                                            gradient: Gradient {
                                                orientation: Gradient.Vertical
                                                GradientStop {
                                                    position: 0.0
                                                    color: Qt.rgba(1,
                                                                   1, 1, 0.09)
                                                }
                                                GradientStop {
                                                    position: 1.0
                                                    color: Qt.rgba(0,
                                                                   0, 0, 0.09)
                                                }
                                            }
                                        }
                                        RowLayout {
                                            anchors.centerIn: parent
                                            spacing: 10
                                            Label {
                                                text: "▶"
                                                font.pixelSize: 13
                                                color: "white"
                                            }
                                            Label {
                                                id: buildLbl
                                                text: "Build now"
                                                font.pixelSize: 14
                                                font.bold: true
                                                color: "white"
                                            }
                                        }
                                        HoverHandler {
                                            id: buildH
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // LIVE BUILD LOG
            // ════════════════════════════════════════════════════════
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 220
                color: root.bgSoft

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: root.line
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.wide ? 28 : 18
                    anchors.rightMargin: root.wide ? 28 : 18
                    anchors.topMargin: 14
                    anchors.bottomMargin: 14
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: root.green
                            SequentialAnimation on opacity {
                                running: true
                                loops: Animation.Infinite
                                NumberAnimation {
                                    to: 0.15
                                    duration: 850
                                }
                                NumberAnimation {
                                    to: 1.0
                                    duration: 850
                                }
                            }
                        }
                        Label {
                            text: "Live build output"
                            font.pixelSize: 14
                            font.bold: true
                            color: root.txt
                        }
                        Rectangle {
                            visible: root.medium
                            width: runtimeLbl.implicitWidth + 16
                            height: 22
                            radius: 11
                            color: Qt.rgba(1, 1, 1, 0.05)
                            Label {
                                id: runtimeLbl
                                anchors.centerIn: parent
                                text: "00:01:23 elapsed"
                                font.pixelSize: 10
                                font.family: "Courier New"
                                color: root.txtSoft
                            }
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Clear"
                            font.pixelSize: 11
                            color: root.txtDim
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 16
                        color: root.bg
                        border.color: root.line
                        border.width: 1

                        ScrollView {
                            anchors.fill: parent
                            anchors.margins: 12
                            clip: true
                            Column {
                                width: parent.width
                                spacing: 8

                                Repeater {
                                    model: ListModel {
                                        ListElement {
                                            t: "12:04:01"
                                            level: "INFO"
                                            message: "Queue initialized with EOSAuth and Achievements"
                                        }
                                        ListElement {
                                            t: "12:04:03"
                                            level: "INFO"
                                            message: "Reading descriptor file and validating target platforms"
                                        }
                                        ListElement {
                                            t: "12:04:08"
                                            level: "WARN"
                                            message: "Optional module OnlineSubsystem not found for one target"
                                        }
                                        ListElement {
                                            t: "12:04:15"
                                            level: "INFO"
                                            message: "Building UE 5.3 / Win64 worker #1"
                                        }
                                        ListElement {
                                            t: "12:04:21"
                                            level: "SUCCESS"
                                            message: "ZIP package generated for EOSAuth"
                                        }
                                        ListElement {
                                            t: "12:04:24"
                                            level: "INFO"
                                            message: "Preparing FAB export structure for next artifact"
                                        }
                                    }
                                    delegate: RowLayout {
                                        width: parent.width
                                        spacing: 10
                                        Label {
                                            text: t
                                            font.pixelSize: 11
                                            font.family: "Courier New"
                                            color: root.txtHint
                                            visible: root.medium
                                        }
                                        Rectangle {
                                            width: 64
                                            height: 20
                                            radius: 10
                                            color: level === "WARN" ? root.amberSoft : level === "SUCCESS" ? root.greenSoft : level === "ERROR" ? root.redSoft : Qt.rgba(1, 1, 1, 0.05)
                                            Label {
                                                anchors.centerIn: parent
                                                text: level
                                                font.pixelSize: 9
                                                font.bold: true
                                                font.family: "Courier New"
                                                color: level === "WARN" ? root.amber : level === "SUCCESS" ? root.green : level === "ERROR" ? root.red : root.txtSoft
                                            }
                                        }
                                        Label {
                                            text: message
                                            font.pixelSize: 11
                                            font.family: "Courier New"
                                            color: level === "WARN" ? root.amber : level === "SUCCESS" ? root.green : root.txt
                                            wrapMode: Text.WrapAnywhere
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
