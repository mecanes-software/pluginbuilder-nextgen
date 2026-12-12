import QtQuick
import QtQuick.Controls

/*
 * EN: PlatformChips.qml — wrapping row of toggle chips bound to the `platforms`
 *     ListModel. Each chip toggles the `platChecked` role of its row in place;
 *     nothing is copied locally, so the form aliases read the model directly.
 * FR: PlatformChips.qml — rangée de chips à bascule liée au ListModel
 *     `platforms`. Chaque chip bascule le rôle `platChecked` de sa ligne sur
 *     place ; rien n'est copié localement, les alias du formulaire lisent donc
 *     directement le modèle.
 */
Flow {
    id: root
    spacing: 8

    // EN: Model expected to provide `plat` (label) and `platChecked` roles.
    // FR: Modèle censé fournir les rôles `plat` (libellé) et `platChecked`.
    property var  chipsModel
    // EN: When true, chips are dimmed and clicks are ignored.
    // FR: Quand vrai, les chips sont atténuées et les clics ignorés.
    property bool readOnly: false

    /*
     * EN: Theme injection; defaults reproduce the application dark palette.
     * FR: Injection du thème ; les valeurs par défaut reproduisent la palette
     *     sombre de l'application.
     */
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
            /*
             * EN: Local mirror of the model role, used by bindings and by the
             *     accessibility state. Writing goes through chipsModel
             *     .setProperty() so the source of truth remains the model.
             * FR: Miroir local du rôle du modèle, utilisé par les bindings et
             *     l'état d'accessibilité. L'écriture passe par
             *     chipsModel.setProperty() pour que la source de vérité reste le
             *     modèle.
             */
            property bool checked: model.platChecked
            Accessible.role: Accessible.CheckBox
            Accessible.name: "Platform " + model.plat
            Accessible.checked: checked
            // EN: Keyboard/screen-reader activation follows the same toggle path.
            // FR: L'activation clavier/lecteur d'écran suit le même chemin de
            //     bascule.
            Accessible.onPressAction: if (!root.readOnly)
                root.chipsModel.setProperty(index, "platChecked", !model.platChecked)

            /*
             * EN: Chip geometry: label width + 28 px horizontal padding, 34 px
             *     tall, fully rounded (radius 17). Read-only halves the opacity.
             * FR: Géométrie de la chip : largeur du libellé + 28 px de padding
             *     horizontal, 34 px de haut, entièrement arrondie (rayon 17). Le
             *     mode lecture seule réduit l'opacité de moitié.
             */
            width:  platLbl.implicitWidth + 28
            height: 34
            radius: 17
            opacity: root.readOnly ? 0.5 : 1.0

            color:        checked ? root.colorAccentSoft
                                  : (platHov.hovered ? root.colorPanelHi : root.colorPanel)
            border.color: checked ? root.colorAccent
                                  : (platHov.hovered ? root.colorLineSoft : root.colorLine)
            border.width: 1

            Behavior on color        { ColorAnimation { duration: 100 } }
            Behavior on border.color { ColorAnimation { duration: 100 } }

            Label {
                id: platLbl
                anchors.centerIn: parent
                text:           model.plat
                font.pixelSize: 13
                font.bold:      checked
                color: checked ? root.colorAccent
                               : (platHov.hovered ? root.colorTxt : root.colorTxtSoft)
                Behavior on color { ColorAnimation { duration: 100 } }
            }

            HoverHandler { id: platHov }

            MouseArea {
                anchors.fill: parent
                cursorShape:  root.readOnly ? Qt.ArrowCursor : Qt.PointingHandCursor
                enabled:      !root.readOnly
                // EN: Toggle the model role in place; bindings update the chip.
                // FR: Bascule le rôle du modèle sur place ; les bindings mettent
                //     à jour la chip.
                onClicked:    root.chipsModel.setProperty(
                                  index, "platChecked", !model.platChecked)
            }
        }
    }
}
