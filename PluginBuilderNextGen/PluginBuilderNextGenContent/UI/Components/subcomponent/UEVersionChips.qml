import QtQuick
import QtQuick.Controls

Flow {
    id: root
    spacing: 8

    property var  chipsModel
    property bool readOnly: false

    property color colorAccent:     "#5aa9ff"
    property color colorAccentSoft: "#1b3450"
    property color colorPanel:      "#181f2b"
    property color colorPanelHi:    "#1e2636"
    property color colorLine:       "#2a3447"
    property color colorLineSoft:   "#344055"
    property color colorTxt:        "#eef2fb"
    property color colorTxtSoft:    "#b3bdd0"

    Repeater {
        model: root.chipsModel

        delegate: Rectangle {
            property bool checked: model.versionChecked

            width:  chipLbl.implicitWidth + 28
            height: 34
            radius: 17
            opacity: root.readOnly ? 0.5 : 1.0

            color:        checked ? root.colorAccentSoft
                                  : (chipHov.hovered ? root.colorPanelHi : root.colorPanel)
            border.color: checked ? root.colorAccent
                                  : (chipHov.hovered ? root.colorLineSoft : root.colorLine)
            border.width: 1

            Behavior on color        { ColorAnimation { duration: 100 } }
            Behavior on border.color { ColorAnimation { duration: 100 } }

            Label {
                id: chipLbl
                anchors.centerIn: parent
                text:           "UE " + model.ver
                font.pixelSize: 13
                font.bold:      checked
                color: checked ? root.colorAccent
                               : (chipHov.hovered ? root.colorTxt : root.colorTxtSoft)
                Behavior on color { ColorAnimation { duration: 100 } }
            }

            HoverHandler { id: chipHov }

            MouseArea {
                anchors.fill: parent
                cursorShape:  root.readOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                enabled:      !root.readOnly
                onClicked:    root.chipsModel.setProperty(
                                  index, "versionChecked", !model.versionChecked)
            }
        }
    }
}
