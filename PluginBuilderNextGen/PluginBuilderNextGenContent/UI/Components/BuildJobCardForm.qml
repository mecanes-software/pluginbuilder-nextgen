// BuildJobCard.qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

Rectangle {
    id: root

    signal clicked
    signal deleteRequested()

    // ── Properties ──────────────────────────────────────────────
    property string jobName
    property string jobMeta

    // ex: "building" | "queued" | "failed" | "done"
    property string jobStatus

    // ex: 0–100
    property int jobProgress
    property string jobMessage

    // ex: 1.0
    property string jobVersion

    // [ 'production', 'Debug']
    property string jobBuildProfile

    // ["Normal", "High", "Urgent"]
    property string jobPriority

    property string jobUEVersions   // ex: "5.3,5.4"
    property string jobPlatforms    // ex: "Win64,Linux"


    // ── Couleurs (à binder sur celles du parent/theme) ──────────
    property color colorAccent: "#4d7cfe"
    property color colorAccentSoft: Qt.rgba(0.302, 0.486, 0.996, 0.12)
    property color colorGreen: "#34d399"
    property color colorGreenSoft: Qt.rgba(0.204, 0.831, 0.600, 0.12)
    // property color colorRed: "#f87171"
    property color colorPanel: "#111827"
    property color colorPanelHi: "#1a2235"
    property color colorLine: Qt.rgba(1, 1, 1, 0.08)
    property color colorTxt: "#e2e8f0"
    property color colorTxtSoft: "#94a3b8"
    property color colorTxtDim: "#4b5563"
    property color colorRed:    "#ff6d7a"
    property color colorRedSoft:"#421921"

    // ── Computed helpers ─────────────────────────────────────────
    readonly property color statusColor: jobStatus === "building" ? colorAccent : jobStatus === "done" ? colorGreen : jobStatus === "failed" ? colorRed : colorTxtDim

    readonly property color statusColorSoft: jobStatus === "building" ? colorAccentSoft : jobStatus === "done" ? colorGreenSoft : jobStatus === "failed" ? colorRedSoft : Qt.rgba(1, 1, 1, 0.05)

    readonly property string statusLabel: jobStatus === "building" ? "Building" : jobStatus === "done" ? "Done" : jobStatus === "failed" ? "Failed" : "Queued"

    readonly property color progressBarColor: jobStatus === "failed" ? colorRed : jobStatus === "done" ? colorGreen : colorAccent

    // ── Geometry & style ─────────────────────────────────────────
    height: jInner.implicitHeight + 26
    radius: 14
    color: jHov.hovered ? colorPanelHi : colorPanel
    border.width: 1
    border.color: jobStatus === "building" ? Qt.rgba(0.353, 0.663, 1.0,
                                                     0.42) : colorLine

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

    // ── Content ──────────────────────────────────────────────────
    ColumnLayout {
        id: jInner
        anchors.fill: parent
        anchors.margins: 13
        spacing: 6

        // Row : dot · name/meta · status pill
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                width: 9
                height: 9
                radius: 5
                color: statusColor
            }

            ColumnLayout {
                spacing: 2

                Label {
                    text: root.jobName
                    font.pixelSize: 12
                    font.bold: true
                    color: root.colorTxt
                }

                // UE versions
                RowLayout {
                    spacing: 4
                    Label {
                        text: qsTr("UE")
                        font.pixelSize: 11
                        font.bold: true
                        color: root.colorAccent
                        font.family: "Courier New"
                    }
                    Label {
                        text: root.jobUEVersions.split(",").join("  ")
                        font.pixelSize: 9
                        color: root.colorTxtDim
                        font.family: "Courier New"
                    }
                }

                // Platforms
                RowLayout {
                    spacing: 4
                    Label {
                        text: qsTr("OS")
                        font.pixelSize: 11
                        font.bold: true
                        color: root.colorTxtSoft
                        font.family: "Courier New"
                    }
                    Label {
                        text: root.jobPlatforms.split(",").join("  ")
                        font.pixelSize: 9
                        color: root.colorTxtDim
                        font.family: "Courier New"
                    }
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Rectangle {
                width: pillLbl.implicitWidth + 14
                height: 20
                radius: 10
                color: statusColorSoft
                Label {
                    id: pillLbl
                    anchors.centerIn: parent
                    text: statusLabel
                    font.pixelSize: 10
                    font.bold: true
                    color: statusColor
                }
            }
        }

        // Progress bar
        Rectangle {
            Layout.fillWidth: true
            height: 7
            radius: 4
            color: "#0a0e15"
            border.color: Qt.rgba(1, 1, 1, 0.03)
            border.width: 1

            Rectangle {
                width: parent.width * (root.jobProgress / 100)
                height: parent.height
                radius: 4
                color: progressBarColor
                Behavior on width {
                    NumberAnimation {
                        duration: 300
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }

        // Row : message · pourcentage
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: root.jobMessage
                font.pixelSize: 10
                color: root.colorTxtDim
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Label {
                text: root.jobProgress + "%"
                font.pixelSize: 10
                font.bold: true
                color: root.colorTxtSoft
            }
        }
    }

    // ── Interactions ─────────────────────────────────────────────
    HoverHandler {
        id: jHov
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton)
                    contextMenu.popup()
                else
                    root.clicked()
            }
    }


    Menu {
        id: contextMenu

        background: Rectangle {
            implicitWidth: 190
            radius:        10
            color:         root.colorPanel
            border.color:  root.colorLine
            border.width:  1
        }

        // ── Info (non-cliquable) ────────────────────────────────
        MenuItem {
            enabled: false
            contentItem: Label {
                text:           root.jobName
                font.pixelSize: 12
                font.bold:      true
                color:          root.colorTxtSoft
                leftPadding:    12
                verticalAlignment: Text.AlignVCenter
            }
            background: Item { implicitHeight: 36 }
        }

        // ── Séparateur ──────────────────────────────────────────
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: root.colorLine
            }
        }

        // ── Supprimer ───────────────────────────────────────────
        MenuItem {
            onTriggered: root.deleteRequested()

            contentItem: Label {
                text: qsTr("Delete")
                font.pixelSize: 13
                color:          parent.highlighted ? root.colorRed : root.colorTxtSoft
                leftPadding:    12
                verticalAlignment: Text.AlignVCenter
                Behavior on color { ColorAnimation { duration: 80 } }
            }

            background: Rectangle {
                implicitHeight: 40
                radius:         6
                color:          parent.highlighted ? root.colorRedSoft : "transparent"
                Behavior on color { ColorAnimation { duration: 80 } }
            }
        }
    }
}



