import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Rectangle {
    id: root
    height: 54
    color: "transparent"

    property string label:    ""
    property string pathText: ""

    // removable : affiche le bouton de suppression. Les lignes viennent
    // desormais d une liste dynamique, donc chacune doit pouvoir etre retiree.
    property bool removable: false

    // warning : le chemin est enregistre mais ne contient pas de RunUAT.bat
    // exploitable. Le signaler ici evite un echec dix minutes plus tard.
    property bool warning: false

    signal browseClicked()
    signal removeClicked()

    // Palette héritée depuis App.qml via attachement parent → non disponible
    // On duplique les couleurs nécessaires
    property color colorLine:    "#2a3447"
    property color colorBgSoft:  "#131820"
    property color colorLineSoft:"#344055"
    property color colorTxtSoft: "#b3bdd0"
    property color colorTxtDim:  "#7f8aa1"
    property color colorPanelHi: "#1e2636"
    property color colorAmber:   "#ffbe55"
    property color colorRed:     "#ff6d7a"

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
            border.color: root.warning ? root.colorAmber : root.colorLineSoft
            border.width: 1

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

        // Avertit quand le dossier ne contient pas de RunUAT.bat.
        Label {
            visible: root.warning
            text: qsTr("no RunUAT")
            font.pixelSize: 11
            color: root.colorAmber
        }

        // Bouton Browse — appelle settingsManager.browseUbtPath()
        Rectangle {
            width: 80; height: 36; radius: 10
            color: root.colorPanelHi
            border.color: root.colorLineSoft; border.width: 1

            Label {
                anchors.centerIn: parent
                text: qsTr("Browse")
                font.pixelSize: 12; font.bold: true
                color: root.colorTxtSoft
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.browseClicked()
            }
        }

        // Bouton de suppression de l installation.
        Rectangle {
            visible: root.removable
            width: 36; height: 36; radius: 10
            color: removeHov.hovered ? "#421921" : root.colorPanelHi
            border.color: removeHov.hovered ? root.colorRed : root.colorLineSoft
            border.width: 1

            Behavior on color        { ColorAnimation { duration: 100 } }
            Behavior on border.color { ColorAnimation { duration: 100 } }

            Label {
                anchors.centerIn: parent
                text: "✕"
                font.pixelSize: 13
                color: removeHov.hovered ? root.colorRed : root.colorTxtDim
            }

            HoverHandler { id: removeHov }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.removeClicked()
            }
        }
    }
}
