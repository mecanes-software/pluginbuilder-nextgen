import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

RowLayout {
    id: root
    spacing: 12

    // ── États ──────────────────────────────────────────────────────
    property bool viewingEditable: false
    property bool formValid:       false
    property bool isBuilding:      false

    // ── Signaux ────────────────────────────────────────────────────
    signal primaryActionRequested()
    signal buildNowRequested()

    // ── Couleurs ───────────────────────────────────────────────────
    property color colorAccent:    "#5aa9ff"
    property color colorAccentHov: "#3d8ef0"
    property color colorPanelHi:   "#1e2636"
    property color colorPanelSoft: "#232e40"
    property color colorLine:      "#2a3447"
    property color colorLineSoft:  "#344055"
    property color colorTxt:       "#eef2fb"
    property color colorTxtSoft:   "#b3bdd0"

    // ── Add to Queue / Save Changes ────────────────────────────────
    Rectangle {
        id: addQBtn
        Layout.preferredWidth:  addQLbl.implicitWidth + 44
        Layout.preferredHeight: 44
        Layout.alignment:       Qt.AlignVCenter
        radius:  12
        opacity: (root.viewingEditable || root.formValid) ? 1.0 : 0.4
        color:        addQH.hovered ? root.colorPanelSoft : root.colorPanelHi
        border.color: addQH.hovered ? root.colorLineSoft  : root.colorLine
        border.width: 1

        Behavior on color        { ColorAnimation { duration: 100 } }
        Behavior on border.color { ColorAnimation { duration: 100 } }

        RowLayout {
            anchors.centerIn: parent
            spacing: 8

            Label {
                text:           root.viewingEditable ? "💾" : "+"
                font.pixelSize: 16
                color: addQH.hovered ? root.colorTxt : root.colorTxtSoft
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            Label {
                id: addQLbl
                text:           root.viewingEditable ? "Save changes" : "Add to queue"
                font.pixelSize: 13
                font.bold:      true
                color: addQH.hovered ? root.colorTxt : root.colorTxtSoft
                Behavior on color { ColorAnimation { duration: 100 } }
            }
        }

        HoverHandler { id: addQH }

        MouseArea {
            anchors.fill: parent
            cursorShape:  (root.viewingEditable || root.formValid)
                          ? Qt.PointingHandCursor : Qt.ArrowCursor
            enabled:      root.viewingEditable || root.formValid
            onClicked:    root.primaryActionRequested()
        }
    }

    // ── Build Now ──────────────────────────────────────────────────
    Rectangle {
        id: buildBtn
        Layout.preferredWidth:  buildLbl.implicitWidth + 54
        Layout.preferredHeight: 44
        radius:  12
        opacity: (root.formValid && !root.isBuilding) ? 1.0 : 0.4
        color:   buildH.hovered ? root.colorAccentHov : root.colorAccent

        Behavior on color { ColorAnimation { duration: 100 } }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.09) }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.09) }
            }
        }

        RowLayout {
            anchors.centerIn: parent
            spacing: 10
            Label { text: "▶"; font.pixelSize: 13; color: "white" }
            Label {
                id: buildLbl
                text:           "Build now"
                font.pixelSize: 14
                font.bold:      true
                color:          "white"
            }
        }

        HoverHandler { id: buildH }

        MouseArea {
            anchors.fill: parent
            enabled: root.formValid && !root.isBuilding
            cursorShape: (root.formValid && !root.isBuilding) ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked:    root.buildNowRequested()
        }
    }
}
