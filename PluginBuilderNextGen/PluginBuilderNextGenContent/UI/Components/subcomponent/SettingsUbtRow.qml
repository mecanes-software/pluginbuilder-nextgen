import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Rectangle {
    id: root
    height: 54
    color: "transparent"

    property string label:    ""
    property string pathText: ""
    signal browseClicked()

    // Palette héritée depuis App.qml via attachement parent → non disponible
    // On duplique les couleurs nécessaires
    property color colorLine:    "#2a3447"
    property color colorBgSoft:  "#131820"
    property color colorLineSoft:"#344055"
    property color colorTxtSoft: "#b3bdd0"
    property color colorTxtDim:  "#7f8aa1"
    property color colorPanelHi: "#1e2636"

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left; anchors.right: parent.right
        height: 1; color: root.colorLine
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            text: root.label
            font.pixelSize: 13; font.bold: true
            color: root.colorTxtSoft
            Layout.minimumWidth: 52
        }

        // Champ chemin — lit depuis settingsManager via pathText
        Rectangle {
            Layout.fillWidth: true
            height: 36; radius: 10
            color: root.colorBgSoft
            border.color: root.colorLineSoft; border.width: 1

            Label {
                anchors.left: parent.left; anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: root.pathText !== "" ? root.pathText : "Not configured"
                font.pixelSize: 12; font.family: "Courier New"
                color: root.pathText !== "" ? root.colorTxtSoft : root.colorTxtDim
                elide: Text.ElideMiddle
                width: parent.width - 24
            }
        }

        // Bouton Browse — appelle settingsManager.browseUbtPath()
        Rectangle {
            width: 80; height: 36; radius: 10
            color: root.colorPanelHi
            border.color: root.colorLineSoft; border.width: 1

            Label {
                anchors.centerIn: parent
                text: "Browse"
                font.pixelSize: 12; font.bold: true
                color: root.colorTxtSoft
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.browseClicked()
            }
        }
    }
}
