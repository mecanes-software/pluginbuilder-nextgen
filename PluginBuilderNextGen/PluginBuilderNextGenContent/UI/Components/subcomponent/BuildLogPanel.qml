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

    // ── Modèle log (sera remplacé par un C++ model plus tard) ──────
    property alias logModel: logRepeater.model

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

                        model: ListModel {
                            ListElement {
                                t: "12:04:01"; level: "INFO"
                                message: "Queue initialized with EOSAuth and Achievements"
                            }
                            ListElement {
                                t: "12:04:03"; level: "INFO"
                                message: "Reading descriptor file and validating target platforms"
                            }
                            ListElement {
                                t: "12:04:08"; level: "WARN"
                                message: "Optional module OnlineSubsystem not found for one target"
                            }
                            ListElement {
                                t: "12:04:15"; level: "INFO"
                                message: "Building UE 5.3 / Win64 worker #1"
                            }
                            ListElement {
                                t: "12:04:21"; level: "SUCCESS"
                                message: "ZIP package generated for EOSAuth"
                            }
                            ListElement {
                                t: "12:04:24"; level: "INFO"
                                message: "Preparing FAB export structure for next artifact"
                            }
                        }

                        delegate: RowLayout {
                            width:   parent.width
                            spacing: 10

                            // Timestamp
                            Label {
                                text:           t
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
                                color: level === "WARN"    ? root.colorAmberSoft
                                     : level === "SUCCESS" ? root.colorGreenSoft
                                     : level === "ERROR"   ? root.colorRedSoft
                                     : Qt.rgba(1, 1, 1, 0.05)

                                Label {
                                    anchors.centerIn: parent
                                    text:           level
                                    font.pixelSize: 9
                                    font.bold:      true
                                    font.family:    "Courier New"
                                    color: level === "WARN"    ? root.colorAmber
                                         : level === "SUCCESS" ? root.colorGreen
                                         : level === "ERROR"   ? root.colorRed
                                         : root.colorTxtSoft
                                }
                            }

                            // Message
                            Label {
                                text:           message
                                font.pixelSize: 11
                                font.family:    "Courier New"
                                wrapMode:       Text.WrapAnywhere
                                Layout.fillWidth: true
                                color: level === "WARN"    ? root.colorAmber
                                     : level === "SUCCESS" ? root.colorGreen
                                     : root.colorTxt
                            }
                        }
                    }
                }
            }
        }
    }
}
