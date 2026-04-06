import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    // ── Signaux ────────────────────────────────────────────────────
    signal clearLogRequested()

    // ── Props contexte ─────────────────────────────────────────────
    property bool   viewingJob:  false
    property bool   wide:        false
    property bool   medium:      false
    property string jobName:     ""

    property var logSource: null // sera passé depuis MainScreenForm

    // ── Couleurs ───────────────────────────────────────────────────
    property color colorBg:       "#0d1017"
    property color colorBgSoft:   "#131820"
    property color colorLine:     "#2a3447"
    property color colorGreen:    "#39d08f"
    property color colorAmber:    "#ffbe55"
    property color colorAmberSoft:"#3a2a10"
    property color colorGreenSoft:"#153728"
    property color colorRed:      "#ff6d7a"
    property color colorRedSoft:  "#421921"
    property color colorTxt:      "#eef2fb"
    property color colorTxtSoft:  "#b3bdd0"
    property color colorTxtDim:   "#7f8aa1"
    property color colorTxtHint:  "#3d4e66"

    // ── Style ──────────────────────────────────────────────────────
    color: root.colorBgSoft

    Rectangle {
        anchors.top:   parent.top
        anchors.left:  parent.left
        anchors.right: parent.right
        height: 1
        color:  root.colorLine
    }

    ColumnLayout {
        anchors.fill:        parent
        anchors.leftMargin:  root.wide ? 28 : 18
        anchors.rightMargin: root.wide ? 28 : 18
        anchors.topMargin:    14
        anchors.bottomMargin: 14
        spacing: 12

        // ── Header ─────────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            // Dot animé
            Rectangle {
                width: 8; height: 8; radius: 4
                color: root.viewingJob ? root.colorTxtDim : root.colorGreen

                SequentialAnimation on opacity {
                    running: !root.viewingJob
                    loops:   Animation.Infinite
                    NumberAnimation { to: 0.15; duration: 850 }
                    NumberAnimation { to: 1.0;  duration: 850 }
                }
            }

            // Titre
            Label {
                text: root.viewingJob
                      ? ("Log  —  " + root.jobName)
                      : "Live build output"
                font.pixelSize: 14
                font.bold:      true
                color:          root.colorTxt
            }

            // Timer elapsed
            Rectangle {
                visible: root.medium
                width:   runtimeLbl.implicitWidth + 16
                height:  22
                radius:  11
                color:   Qt.rgba(1, 1, 1, 0.05)
                Label {
                    id: runtimeLbl
                    anchors.centerIn: parent
                    text:           "00:01:23 elapsed"
                    font.pixelSize: 10
                    font.family:    "Courier New"
                    color:          root.colorTxtSoft
                }
            }

            Item { Layout.fillWidth: true }

            // Bouton Clear
            Label {
                text:           "Clear"
                font.pixelSize: 11
                color:          root.colorTxtDim

                MouseArea {
                    anchors.fill: parent
                    cursorShape:  Qt.PointingHandCursor
                    onClicked:    root.clearLogRequested()
                }
            }
        }

        // ── Log entries ────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth:  true
            Layout.fillHeight: true
            radius:       16
            color:        root.colorBg
            border.color: root.colorLine
            border.width: 1

            ScrollView {
                anchors.fill:    parent
                anchors.margins: 12
                clip: true

                Column {
                    width:   parent.width
                    spacing: 8

                    Repeater {
                        id: logRepeater

                        model: root.logSource

                        delegate: RowLayout {
                            width:   parent.width
                            spacing: 10

                            // Timestamp
                            Label {
                                text: model.timeString
                                font.pixelSize: 11
                                font.family:    "Courier New"
                                color:          root.colorTxtHint
                                visible:        root.medium
                            }

                            // Badge niveau
                            Rectangle {
                                width:  64
                                height: 20
                                radius: 10
                                color: model.level === "WARN"    ? root.colorAmberSoft
                                     : model.level === "SUCCESS" ? root.colorGreenSoft
                                     : model.level === "ERROR"   ? root.colorRedSoft
                                     : Qt.rgba(1, 1, 1, 0.05)

                                Label {
                                    anchors.centerIn: parent
                                    text:           model.level
                                    font.pixelSize: 9
                                    font.bold:      true
                                    font.family:    "Courier New"
                                    color: model.level === "WARN"    ? root.colorAmber
                                         : model.level === "SUCCESS" ? root.colorGreen
                                         : model.level === "ERROR"   ? root.colorRed
                                         : root.colorTxtSoft
                                }
                            }

                            // Message
                            Label {
                                text:           model.message
                                font.pixelSize: 11
                                font.family:    "Courier New"
                                wrapMode:       Text.WrapAnywhere
                                Layout.fillWidth: true
                                color: model.level === "WARN"    ? root.colorAmber
                                     : model.level === "SUCCESS" ? root.colorGreen
                                     : root.colorTxt
                            }
                        }
                    }
                }
            }
        }
    }
}
