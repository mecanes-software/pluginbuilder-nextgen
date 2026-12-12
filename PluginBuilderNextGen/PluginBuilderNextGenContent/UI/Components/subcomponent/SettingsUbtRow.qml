// EN: SettingsUbtRow.qml — one Unreal Engine installation row in the Settings
//     dialog: name, resolved RunUAT.bat path, warning flag, Browse and Remove.
// FR: SettingsUbtRow.qml — une ligne d installation Unreal Engine dans le
//     dialogue Settings : nom, chemin RunUAT.bat resolu, drapeau d
//     avertissement, Browse et Remove.
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Rectangle {
    id: root
    height: 54
    color: "transparent"

    // EN: Engine display name (e.g. "UE_5.4").
    // FR: Nom affiché du moteur (ex. « UE_5.4 »).
    property string label:    ""
    // EN: Resolved path to RunUAT.bat; empty when not configured.
    // FR: Chemin résolu vers RunUAT.bat ; vide si non configuré.
    property string pathText: ""

    // EN: removable: shows the remove button. Rows now come from a dynamic
    //     list, so each one must be removable.
    // FR: removable : affiche le bouton de suppression. Les lignes viennent
    //     desormais d une liste dynamique, donc chacune doit pouvoir etre retiree.
    property bool removable: false

    // EN: warning: the path is stored but contains no usable RunUAT.bat.
    //     Flagging it here avoids a failure ten minutes later.
    // FR: warning : le chemin est enregistre mais ne contient pas de RunUAT.bat
    //     exploitable. Le signaler ici evite un echec dix minutes plus tard.
    property bool warning: false

    // EN: Browse / Remove clicked; the caller picks a path or removes the row.
    // FR: Browse / Remove cliqué ; l appelant choisit un chemin ou retire la ligne.
    signal browseClicked()
    signal removeClicked()

    // EN: Palette inherited from App.qml through the parent chain -> not available
    //     here. The needed colours are duplicated.
    // FR: Palette héritée depuis App.qml via attachement parent → non disponible
    //     On duplique les couleurs nécessaires
    property color colorLine:    "#2a3447"
    property color colorBgSoft:  "#131820"
    property color colorLineSoft:"#344055"
    property color colorTxtSoft: "#b3bdd0"
    property color colorTxtDim:  "#7f8aa1"
    property color colorPanelHi: "#1e2636"
    property color colorAmber:   "#ffbe55"
    property color colorAccent:     "#5aa9ff"
    property color colorAccentSoft: "#1b3450"
    property color colorRed:     "#ff6d7a"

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

        // EN: Path field — read from settingsManager through pathText.
        // FR: Champ chemin — lit depuis settingsManager via pathText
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
                // EN: 12 was readable while the field was narrow; it now takes all the
                //     remaining width.
                // FR: 12 etait lisible tant que le champ etait etroit ; il occupe
                //     maintenant toute la largeur laissee libre.
                font.pixelSize: 13; font.family: "Courier New"
                color: root.pathText !== "" ? root.colorTxtSoft : root.colorTxtDim
                elide: Text.ElideMiddle
                width: parent.width - 24
            }
        }

        // EN: Warns when the folder does not contain a RunUAT.bat.
        // FR: Avertit quand le dossier ne contient pas de RunUAT.bat.
        Label {
            visible: root.warning
            text: qsTr("no RunUAT")
            font.pixelSize: 11
            color: root.colorAmber
        }

        // EN: Browse button — calls settingsManager.browseUbtPath().
        //
        //     It turns blue on hover, just as the cross turns red: without visual
        //     feedback nothing says it is clickable.
        // FR: Bouton Browse — appelle settingsManager.browseUbtPath()
        //
        //     Il vire au bleu au survol, comme la croix vire au rouge : sans retour
        //     visuel rien ne dit qu il est cliquable.
        Rectangle {
            width: 80; height: 36; radius: 10
            color: browseHov.hovered ? root.colorAccentSoft : root.colorPanelHi
            border.color: browseHov.hovered ? root.colorAccent : root.colorLineSoft
            border.width: 1

            Behavior on color        { ColorAnimation { duration: 100 } }
            Behavior on border.color { ColorAnimation { duration: 100 } }

            Label {
                anchors.centerIn: parent
                text: qsTr("Browse")
                font.pixelSize: 12; font.bold: true
                color: browseHov.hovered ? root.colorAccent : root.colorTxtSoft
            }

            HoverHandler { id: browseHov }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.browseClicked()
            }
        }

        // EN: Remove button for this installation.
        // FR: Bouton de suppression de l installation.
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
