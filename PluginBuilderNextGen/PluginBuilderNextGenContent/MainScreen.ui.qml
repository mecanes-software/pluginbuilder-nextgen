
/*
  MainScreen.ui.qml
  Strictly declarative — compatible with Qt Design Studio .ui.qml rules:
    • No JavaScript blocks  { if … return }
    • No function declarations
    • No onEntered / onExited JS handlers  → replaced by HoverHandler + States
    • Responsive via   readonly property bool  +  Flow  +  States
*/
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    width: 1920
    height: 1080

    // ── Responsive breakpoints (pure bindings, no JS) ──────────────
    readonly property bool wide: width >= 1200
    readonly property bool medium: width >= 860

    // ── Palette ────────────────────────────────────────────────────
    readonly property color bg: "#111114"
    readonly property color surface: "#1c1c22"
    readonly property color surfaceHi: "#26262e"
    readonly property color surfaceHov: "#2f2f3a"
    readonly property color line: "#33333d"
    readonly property color accent: "#4f8ef7"
    readonly property color accentSoft: "#1e3460"
    readonly property color accentHov: "#3a7be8"
    readonly property color green: "#3db87a"
    readonly property color greenSoft: "#183d2c"
    readonly property color orange: "#e8a838"
    readonly property color orangeSoft: "#3d2e10"
    readonly property color red: "#e05555"
    readonly property color redSoft: "#3d1818"
    readonly property color txt: "#dddde8"
    readonly property color txtSub: "#7a7a90"
    readonly property color txtHint: "#44445a"

    // ── Background ─────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: root.bg
    }

    // ══════════════════════════════════════════════════════════════
    // ROOT LAYOUT
    // ══════════════════════════════════════════════════════════════
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ══════════════════════════════════════════════════════════
        // SIDEBAR
        // ══════════════════════════════════════════════════════════
        Rectangle {
            id: sidebar
            Layout.preferredWidth: root.medium ? 300 : 0
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            color: root.surface
            clip: true

            Behavior on Layout.preferredWidth {
                NumberAnimation {
                    duration: 200
                    easing.type: Easing.InOutQuad
                }
            }

            // right border line
            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: root.line
                visible: root.medium
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: 0
                spacing: 0
                visible: root.medium

                // ── Sidebar header ─────────────────────────────
                Rectangle {
                    Layout.fillWidth: true
                    height: 64
                    color: "transparent"

                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: root.line
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 16
                        spacing: 10

                        Label {
                            text: "Build Queue"
                            font.pixelSize: 14
                            font.bold: true
                            color: root.txt
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Rectangle {
                            width: 26
                            height: 26
                            radius: 13
                            color: root.accentSoft
                            Label {
                                anchors.centerIn: parent
                                text: "4"
                                font.pixelSize: 11
                                font.bold: true
                                color: root.accent
                            }
                        }
                    }
                }

                // ── Queue list ─────────────────────────────────
                ListView {
                    id: buildQueue
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.topMargin: 12
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    spacing: 8
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    model: ListModel {
                        ListElement {
                            pluginName: "EOSAuth"
                            ver: "UE 5.3 · Win64"
                            qStatus: "building"
                            prog: 45
                        }
                        ListElement {
                            pluginName: "Achievements"
                            ver: "UE 5.2 · Mac"
                            qStatus: "waiting"
                            prog: 0
                        }
                        ListElement {
                            pluginName: "EOS Identity"
                            ver: "UE 5.1 · Linux"
                            qStatus: "completed"
                            prog: 100
                        }
                        ListElement {
                            pluginName: "Matchmaking"
                            ver: "UE 5.3 · Win64"
                            qStatus: "failed"
                            prog: 68
                        }
                    }

                    delegate: Rectangle {
                        id: queueCard
                        width: ListView.view.width
                        height: 76
                        radius: 8
                        color: root.surfaceHi
                        border.width: 1
                        border.color: qStatus === "building" ? Qt.rgba(
                                                                   0.31, 0.56,
                                                                   0.97,
                                                                   0.4) : root.line

                        // status stripe
                        Rectangle {
                            width: 3
                            radius: 2
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.topMargin: 12
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 12
                            color: qStatus === "building" ? root.accent : qStatus === "completed" ? root.green : qStatus === "failed" ? root.red : root.txtHint
                        }

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.leftMargin: 14
                            anchors.right: parent.right
                            anchors.rightMargin: 14
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 5

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: pluginName
                                    font.pixelSize: 12
                                    font.bold: true
                                    color: root.txt
                                }
                                Item {
                                    Layout.fillWidth: true
                                }
                                Rectangle {
                                    width: pillLbl.implicitWidth + 12
                                    height: 20
                                    radius: 10
                                    color: qStatus === "building" ? root.accentSoft : qStatus === "completed" ? root.greenSoft : qStatus === "failed" ? root.redSoft : Qt.rgba(1, 1, 1, 0.05)
                                    Label {
                                        id: pillLbl
                                        anchors.centerIn: parent
                                        text: qStatus === "building" ? "Building " + prog + "%" : qStatus === "completed" ? "✓  Done" : qStatus === "failed" ? "✗  Failed" : "Waiting"
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: qStatus === "building" ? root.accent : qStatus === "completed" ? root.green : qStatus === "failed" ? root.red : root.txtSub
                                    }
                                }
                            }

                            Label {
                                text: ver
                                font.pixelSize: 10
                                color: root.txtSub
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 3
                                radius: 2
                                visible: qStatus === "building"
                                color: root.surfaceHov
                                Rectangle {
                                    width: parent.width * (prog / 100)
                                    height: parent.height
                                    radius: 2
                                    color: root.accent
                                }
                            }
                        }
                    }
                }

                Item {
                    Layout.preferredHeight: 12
                }
            }
        }

        // ══════════════════════════════════════════════════════════
        // MAIN AREA
        // ══════════════════════════════════════════════════════════
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ── Top bar ───────────────────────────────────────
            Rectangle {
                Layout.fillWidth: true
                height: 64
                color: root.surface

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: root.line
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 12

                    // Hamburger — shown only when sidebar collapsed
                    Rectangle {
                        id: hamburger
                        visible: !root.medium
                        width: 36
                        height: 36
                        radius: 8
                        color: root.surfaceHi
                        border.color: root.line
                        border.width: 1

                        // states: State {
                        //     name: "hovered"
                        //     when: hamburgerHover.hovered
                        //     PropertyChanges {
                        //         target: hamburger
                        //         color: root.surfaceHov
                        //         border.color: root.txtSub
                        //     }
                        // }
                        Label {
                            anchors.centerIn: parent
                            text: "☰"
                            font.pixelSize: 16
                            color: root.txtSub
                        }
                        HoverHandler {
                            id: hamburgerHover
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                        }
                    }

                    // App icon
                    Rectangle {
                        width: 34
                        height: 34
                        radius: 8
                        color: root.accentSoft
                        border.color: root.accent
                        border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: "⚙"
                            font.pixelSize: 16
                            color: root.accent
                        }
                    }

                    Column {
                        spacing: 2
                        Label {
                            text: "Plugin Builder  Next Gen"
                            font.pixelSize: root.medium ? 16 : 14
                            font.bold: true
                            color: root.txt
                        }
                        Label {
                            text: "Create a new build job"
                            font.pixelSize: 11
                            color: root.txtSub
                            visible: root.medium
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        visible: root.wide
                        width: chipUbt.implicitWidth + 20
                        height: 28
                        radius: 14
                        color: root.greenSoft
                        border.color: root.green
                        border.width: 1
                        Label {
                            id: chipUbt
                            anchors.centerIn: parent
                            text: "● UBT Ready"
                            font.pixelSize: 11
                            color: root.green
                        }
                    }
                    Rectangle {
                        visible: root.medium
                        width: chipSdk.implicitWidth + 20
                        height: 28
                        radius: 14
                        color: root.accentSoft
                        border.color: root.accent
                        border.width: 1
                        Label {
                            id: chipSdk
                            anchors.centerIn: parent
                            text: "UE 5.3 SDK"
                            font.pixelSize: 11
                            color: root.accent
                        }
                    }
                }
            }

            // ── Scrollable form ───────────────────────────────
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: parent.width
                    spacing: 0

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: root.wide ? 36 : root.medium ? 24 : 16
                        Layout.rightMargin: root.wide ? 36 : root.medium ? 24 : 16
                        Layout.topMargin: 28
                        Layout.bottomMargin: 0
                        spacing: 20

                        // ── PATHS (Flow — wraps to 1 col when narrow) ─
                        Flow {
                            Layout.fillWidth: true
                            spacing: 16

                            // Plugin Path card
                            Rectangle {
                                id: pathCard1
                                width: root.wide ? (parent.width - 16) / 2 : parent.width
                                height: pc1Inner.implicitHeight + 36
                                radius: 10
                                color: root.surface
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: pc1Inner
                                    anchors.fill: parent
                                    anchors.margins: 20
                                    spacing: 12

                                    RowLayout {
                                        spacing: 10
                                        Label {
                                            text: "📦"
                                            font.pixelSize: 20
                                        }
                                        Column {
                                            spacing: 2
                                            Label {
                                                text: "Plugin Path"
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: "Root directory of your plugin"
                                                font.pixelSize: 11
                                                color: root.txtSub
                                            }
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 10

                                        Rectangle {
                                            id: pathField1
                                            Layout.fillWidth: true
                                            height: 38
                                            radius: 7
                                            color: root.bg
                                            border.width: 1
                                            border.color: root.line

                                            // states: State {
                                            //     name: "focused"
                                            //     when: pathInput1.activeFocus
                                            //     PropertyChanges {
                                            //         target: pathField1
                                            //         border.color: root.accent
                                            //     }
                                            // }
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 12
                                                spacing: 8
                                                Label {
                                                    text: "📁"
                                                    font.pixelSize: 12
                                                    color: root.txtHint
                                                }
                                                TextInput {
                                                    id: pathInput1
                                                    Layout.fillWidth: true
                                                    font.pixelSize: 12
                                                    color: root.txt
                                                    readOnly: true
                                                    Text {
                                                        anchors.fill: parent
                                                        text: "Select your .uplugin source file…"
                                                        color: root.txtHint
                                                        font.pixelSize: 12
                                                        visible: parent.text === ""
                                                        verticalAlignment: Text.AlignVCenter
                                                    }
                                                }
                                            }
                                        }

                                        Rectangle {
                                            id: browseBtn1
                                            width: 90
                                            height: 38
                                            radius: 7
                                            color: root.surfaceHi
                                            border.color: root.line
                                            border.width: 1

                                            // states: State {
                                            //     name: "hovered"
                                            //     when: browseHover1.hovered
                                            //     PropertyChanges {
                                            //         target: browseBtn1
                                            //         color: root.surfaceHov
                                            //         border.color: root.txtSub
                                            //     }
                                            // }
                                            Label {
                                                anchors.centerIn: parent
                                                text: "Browse"
                                                font.pixelSize: 12
                                                color: root.txtSub
                                            }
                                            HoverHandler {
                                                id: browseHover1
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                            }
                                        }
                                    }
                                }
                            }

                            // Plugin Dist card
                            Rectangle {
                                id: pathCard2
                                width: root.wide ? (parent.width - 16) / 2 : parent.width
                                height: pc2Inner.implicitHeight + 36
                                radius: 10
                                color: root.surface
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: pc2Inner
                                    anchors.fill: parent
                                    anchors.margins: 20
                                    spacing: 12

                                    RowLayout {
                                        spacing: 10
                                        Label {
                                            text: "📂"
                                            font.pixelSize: 20
                                        }
                                        Column {
                                            spacing: 2
                                            Label {
                                                text: "Plugin Dist"
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: root.txt
                                            }
                                            Label {
                                                text: "Where packaged builds will be saved"
                                                font.pixelSize: 11
                                                color: root.txtSub
                                            }
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 10

                                        Rectangle {
                                            id: pathField2
                                            Layout.fillWidth: true
                                            height: 38
                                            radius: 7
                                            color: root.bg
                                            border.width: 1
                                            border.color: root.line

                                            // states: State {
                                            //     name: "focused"
                                            //     when: pathInput2.activeFocus
                                            //     PropertyChanges {
                                            //         target: pathField2
                                            //         border.color: root.accent
                                            //     }
                                            // }
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 12
                                                spacing: 8
                                                Label {
                                                    text: "📁"
                                                    font.pixelSize: 12
                                                    color: root.txtHint
                                                }
                                                TextInput {
                                                    id: pathInput2
                                                    Layout.fillWidth: true
                                                    font.pixelSize: 12
                                                    color: root.txt
                                                    readOnly: true
                                                    Text {
                                                        anchors.fill: parent
                                                        text: "Select output / distribution folder…"
                                                        color: root.txtHint
                                                        font.pixelSize: 12
                                                        visible: parent.text === ""
                                                        verticalAlignment: Text.AlignVCenter
                                                    }
                                                }
                                            }
                                        }

                                        Rectangle {
                                            id: browseBtn2
                                            width: 90
                                            height: 38
                                            radius: 7
                                            color: root.surfaceHi
                                            border.color: root.line
                                            border.width: 1

                                            // states: State {
                                            //     name: "hovered"
                                            //     when: browseHover2.hovered
                                            //     PropertyChanges {
                                            //         target: browseBtn2
                                            //         color: root.surfaceHov
                                            //         border.color: root.txtSub
                                            //     }
                                            // }
                                            Label {
                                                anchors.centerIn: parent
                                                text: "Browse"
                                                font.pixelSize: 12
                                                color: root.txtSub
                                            }
                                            HoverHandler {
                                                id: browseHover2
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

                        // ── PLUGIN INFO ───────────────────────────
                        Rectangle {
                            Layout.fillWidth: true
                            height: infoInner.implicitHeight + 40
                            radius: 10
                            color: root.surface
                            border.color: root.line
                            border.width: 1

                            ColumnLayout {
                                id: infoInner
                                anchors.fill: parent
                                anchors.margins: 22
                                spacing: 14

                                // Section title
                                RowLayout {
                                    spacing: 10
                                    Rectangle {
                                        width: 3
                                        height: 16
                                        radius: 2
                                        color: root.accent
                                    }
                                    Label {
                                        text: "Plugin Info"
                                        font.pixelSize: 13
                                        font.bold: true
                                        color: root.txt
                                    }
                                }

                                // Fields — Flow wraps on narrow
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 16

                                    // Plugin Name
                                    Column {
                                        width: root.medium ? (parent.width - 16)
                                                             * 0.65 : parent.width
                                        spacing: 6
                                        Label {
                                            text: "Plugin Name"
                                            font.pixelSize: 11
                                            color: root.txtSub
                                        }
                                        Rectangle {
                                            id: nameField
                                            width: parent.width
                                            height: 38
                                            radius: 7
                                            color: root.bg
                                            border.color: root.line
                                            border.width: 1

                                            // states: State {
                                            //     name: "focused"
                                            //     when: nameInput.activeFocus
                                            //     PropertyChanges {
                                            //         target: nameField
                                            //         border.color: root.accent
                                            //     }
                                            // }
                                            TextField {
                                                id: nameInput
                                                anchors.fill: parent
                                                anchors.margins: 1
                                                background: Item {}
                                                leftPadding: 12
                                                font.pixelSize: 13
                                                color: root.txt
                                                placeholderText: "e.g. MyAwesomePlugin"
                                                placeholderTextColor: root.txtHint
                                            }
                                        }
                                    }

                                    // Version
                                    Column {
                                        width: root.medium ? (parent.width - 16)
                                                             * 0.32 : parent.width
                                        spacing: 6
                                        Label {
                                            text: "Version"
                                            font.pixelSize: 11
                                            color: root.txtSub
                                        }
                                        Rectangle {
                                            id: versionField
                                            width: parent.width
                                            height: 38
                                            radius: 7
                                            color: root.bg
                                            border.color: root.line
                                            border.width: 1

                                            // states: State {
                                            //     name: "focused"
                                            //     when: versionInput.activeFocus
                                            //     PropertyChanges {
                                            //         target: versionField
                                            //         border.color: root.accent
                                            //     }
                                            // }
                                            TextField {
                                                id: versionInput
                                                anchors.fill: parent
                                                anchors.margins: 1
                                                background: Item {}
                                                leftPadding: 12
                                                font.pixelSize: 13
                                                color: root.txt
                                                placeholderText: "1.0.0"
                                                placeholderTextColor: root.txtHint
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── OPTIONS — Flow: 3 col / 2 col / 1 col ───
                        Flow {
                            id: optFlow
                            Layout.fillWidth: true
                            spacing: 16

                            readonly property real cardW: root.wide ? (parent.width - 32) / 3 : root.medium ? (parent.width - 16) / 2 : parent.width

                            // UE Versions card
                            Rectangle {
                                width: optFlow.cardW
                                height: ueInner.implicitHeight + 48
                                radius: 10
                                color: root.surface
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: ueInner
                                    anchors.fill: parent
                                    anchors.margins: 20
                                    spacing: 12

                                    RowLayout {
                                        spacing: 8
                                        Label {
                                            text: "🎮"
                                            font.pixelSize: 16
                                        }
                                        Label {
                                            text: "Unreal Engine Versions"
                                            font.pixelSize: 13
                                            font.bold: true
                                            color: root.txt
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 1
                                        color: root.line
                                    }
                                    GridLayout {
                                        Layout.fillWidth: true
                                        columns: root.wide ? 3 : 2
                                        rowSpacing: 6
                                        columnSpacing: 8
                                        CheckBox {
                                            text: "UE 5.0"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "UE 5.1"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "UE 5.2"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "UE 5.3"
                                            checked: true
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "UE 5.4"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "UE 5.5"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Platforms card
                            Rectangle {
                                width: optFlow.cardW
                                height: platInner.implicitHeight + 48
                                radius: 10
                                color: root.surface
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: platInner
                                    anchors.fill: parent
                                    anchors.margins: 20
                                    spacing: 12

                                    RowLayout {
                                        spacing: 8
                                        Label {
                                            text: "🖥"
                                            font.pixelSize: 16
                                        }
                                        Label {
                                            text: "Target Platforms"
                                            font.pixelSize: 13
                                            font.bold: true
                                            color: root.txt
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 1
                                        color: root.line
                                    }
                                    GridLayout {
                                        Layout.fillWidth: true
                                        columns: 2
                                        rowSpacing: 6
                                        columnSpacing: 8
                                        CheckBox {
                                            text: "Win64"
                                            checked: true
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Mac"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Linux"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Android"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "iOS"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "PS5"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // FAB Distribution card
                            Rectangle {
                                // On medium: 3rd card takes full row width
                                width: root.wide ? optFlow.cardW : root.medium ? parent.width : parent.width
                                height: fabInner.implicitHeight + 48
                                radius: 10
                                color: root.surface
                                border.color: root.line
                                border.width: 1

                                ColumnLayout {
                                    id: fabInner
                                    anchors.fill: parent
                                    anchors.margins: 20
                                    spacing: 12

                                    RowLayout {
                                        spacing: 8
                                        Label {
                                            text: "🚀"
                                            font.pixelSize: 16
                                        }
                                        Label {
                                            text: "FAB Distribution"
                                            font.pixelSize: 13
                                            font.bold: true
                                            color: root.txt
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 1
                                        color: root.line
                                    }
                                    GridLayout {
                                        Layout.fillWidth: true
                                        columns: root.wide ? 2 : 1
                                        rowSpacing: 6
                                        columnSpacing: 16
                                        CheckBox {
                                            text: "Prepare for FAB"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Include debug symbols"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Strip editor content"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                        CheckBox {
                                            text: "Validate manifest"
                                            checked: false
                                            contentItem: Label {
                                                text: parent.text
                                                leftPadding: parent.indicator.width + 6
                                                font.pixelSize: 13
                                                color: parent.checked ? root.txt : root.txtSub
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            indicator: Rectangle {
                                                implicitWidth: 18
                                                implicitHeight: 18
                                                radius: 5
                                                y: (parent.height - height) / 2
                                                color: parent.checked ? root.accent : "transparent"
                                                border.color: parent.checked ? root.accent : root.line
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: "✓"
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: "white"
                                                    visible: parent.parent.checked
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // ── ACTION BUTTONS ────────────────────────
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Item {
                                Layout.fillWidth: true
                                visible: root.medium
                            }

                            // Add to Queue
                            Rectangle {
                                id: addToQueueBtn
                                Layout.fillWidth: !root.medium
                                width: root.medium ? (addLbl.implicitWidth + 40) : undefined
                                height: 44
                                radius: 8
                                color: "transparent"
                                border.color: root.line
                                border.width: 1

                                // states: State {
                                //     name: "hovered"
                                //     when: addBtnHover.hovered
                                //     PropertyChanges {
                                //         target: addToQueueBtn
                                //         color: root.surfaceHov
                                //         border.color: root.txtSub
                                //     }
                                // }
                                RowLayout {
                                    anchors.centerIn: parent
                                    spacing: 8
                                    Label {
                                        text: "+"
                                        font.pixelSize: 18
                                        color: root.txtSub
                                    }
                                    Label {
                                        id: addLbl
                                        text: "Add to Queue"
                                        font.pixelSize: 13
                                        font.weight: Font.Medium
                                        color: root.txtSub
                                    }
                                }
                                HoverHandler {
                                    id: addBtnHover
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                }
                            }

                            // Build Now
                            Rectangle {
                                id: buildNowBtn
                                Layout.fillWidth: !root.medium
                                width: root.medium ? (buildLbl.implicitWidth + 56) : undefined
                                height: 44
                                radius: 8
                                color: root.accent

                                // states: State {
                                //     name: "hovered"
                                //     when: buildBtnHover.hovered
                                //     PropertyChanges {
                                //         target: buildNowBtn
                                //         color: root.accentHov
                                //     }
                                // }

                                // inner gradient overlay
                                Rectangle {
                                    anchors.fill: parent
                                    radius: parent.radius
                                    gradient: Gradient {
                                        orientation: Gradient.Vertical
                                        GradientStop {
                                            position: 0.0
                                            color: Qt.rgba(1, 1, 1, 0.10)
                                        }
                                        GradientStop {
                                            position: 1.0
                                            color: Qt.rgba(0, 0, 0, 0.10)
                                        }
                                    }
                                }

                                RowLayout {
                                    anchors.centerIn: parent
                                    spacing: 10
                                    Label {
                                        text: "▶"
                                        font.pixelSize: 14
                                        color: "white"
                                    }
                                    Label {
                                        id: buildLbl
                                        text: "Build Now"
                                        font.pixelSize: 14
                                        font.bold: true
                                        color: "white"
                                    }
                                }
                                HoverHandler {
                                    id: buildBtnHover
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                }
                            }
                        }
                    }

                    // ── BUILD LOG ─────────────────────────────────
                    Rectangle {
                        Layout.fillWidth: true
                        height: root.medium ? 240 : 200
                        color: root.surface

                        Rectangle {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 1
                            color: root.line
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: root.wide ? 36 : 20
                            anchors.rightMargin: root.wide ? 36 : 20
                            anchors.topMargin: 18
                            anchors.bottomMargin: 16
                            spacing: 10

                            // Log header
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
                                            duration: 900
                                        }
                                        NumberAnimation {
                                            to: 1.0
                                            duration: 900
                                        }
                                    }
                                }
                                Label {
                                    text: "Build Output"
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: root.txt
                                }
                                Rectangle {
                                    visible: root.medium
                                    width: elapsedLbl.implicitWidth + 16
                                    height: 22
                                    radius: 4
                                    color: root.surfaceHi
                                    Label {
                                        id: elapsedLbl
                                        anchors.centerIn: parent
                                        text: "00:01:23 elapsed"
                                        font.pixelSize: 10
                                        color: root.txtSub
                                        font.family: "Courier New"
                                    }
                                }
                                Item {
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: "Clear"
                                    font.pixelSize: 12
                                    color: root.txtSub
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                }
                            }

                            // Log body
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                color: root.bg
                                radius: 8
                                border.color: root.line
                                border.width: 1

                                ScrollView {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    clip: true

                                    Column {
                                        spacing: 4
                                        width: parent.width

                                        Repeater {
                                            model: ListModel {
                                                ListElement {
                                                    ts: "12:04:01"
                                                    lvl: "INFO"
                                                    msg: "Build started — EOSAuth v1.2.0"
                                                }
                                                ListElement {
                                                    ts: "12:04:02"
                                                    lvl: "INFO"
                                                    msg: "Resolving plugin dependencies…"
                                                }
                                                ListElement {
                                                    ts: "12:04:03"
                                                    lvl: "INFO"
                                                    msg: "UBT: Compiling Win64 / UE 5.3"
                                                }
                                                ListElement {
                                                    ts: "12:04:18"
                                                    lvl: "WARN"
                                                    msg: "Missing optional module: OnlineSubsystem"
                                                }
                                                ListElement {
                                                    ts: "12:04:45"
                                                    lvl: "INFO"
                                                    msg: "Packaging binaries — 45% complete"
                                                }
                                                ListElement {
                                                    ts: "12:04:46"
                                                    lvl: "SUCCESS"
                                                    msg: "Shader compilation finished (0 errors)"
                                                }
                                            }

                                            RowLayout {
                                                spacing: 10
                                                Label {
                                                    text: ts
                                                    font.pixelSize: 11
                                                    font.family: "Courier New"
                                                    color: root.txtHint
                                                    visible: root.medium
                                                }
                                                Rectangle {
                                                    width: 56
                                                    height: 18
                                                    radius: 3
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    color: lvl === "WARN" ? root.orangeSoft : lvl === "ERROR" ? root.redSoft : lvl === "SUCCESS" ? root.greenSoft : Qt.rgba(1, 1, 1, 0.04)
                                                    Label {
                                                        anchors.centerIn: parent
                                                        text: lvl
                                                        font.pixelSize: 9
                                                        font.bold: true
                                                        font.family: "Courier New"
                                                        color: lvl === "WARN" ? root.orange : lvl === "ERROR" ? root.red : lvl === "SUCCESS" ? root.green : root.txtSub
                                                    }
                                                }
                                                Label {
                                                    text: msg
                                                    font.pixelSize: 11
                                                    font.family: "Courier New"
                                                    color: root.txt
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
    }
}
