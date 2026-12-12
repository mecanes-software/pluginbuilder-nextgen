import QtQuick
import QtQuick.Controls

/*
 * EN: UEVersionChips.qml — same chip mechanism as PlatformChips, but bound to
 *     the dynamic `ueVersions` ListModel and to the `versionChecked` role. The
 *     "UE " prefix is added at render time; the model stores bare versions.
 * FR: UEVersionChips.qml — même mécanisme de chips que PlatformChips, mais lié
 *     au ListModel dynamique `ueVersions` et au rôle `versionChecked`. Le préfixe
 *     « UE » est ajouté au rendu ; le modèle stocke les versions brutes.
 */
Flow {
    id: root
    spacing: 8

    // EN: Model expected to provide `ver` and `versionChecked` roles.
    // FR: Modèle censé fournir les rôles `ver` et `versionChecked`.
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
             * EN: Local mirror of `versionChecked`, used by bindings and by the
             *     accessibility state. Toggles write back through
             *     chipsModel.setProperty().
             * FR: Miroir local de `versionChecked`, utilisé par les bindings et
             *     l'état d'accessibilité. Les bascules réécrivent via
             *     chipsModel.setProperty().
             */
            property bool checked: model.versionChecked
            Accessible.role: Accessible.CheckBox
            Accessible.name: "Unreal Engine " + model.ver
            Accessible.checked: checked
            Accessible.onPressAction: if (!root.readOnly)
                root.chipsModel.setProperty(index, "versionChecked", !model.versionChecked)

            /*
             * EN: Chip geometry: label width + 28 px, 34 px tall, pill radius.
             * FR: Géométrie de la chip : largeur du libellé + 28 px, 34 px de
             *     haut, rayon de pill.
             */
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
                // EN: Toggle the model role; MainScreen later reads the checked
                //     rows to build the version list sent to the backend.
                // FR: Bascule le rôle du modèle ; MainScreen lit ensuite les
                //     lignes cochées pour construire la liste de versions envoyée
                //     au backend.
                onClicked:    root.chipsModel.setProperty(
                                  index, "versionChecked", !model.versionChecked)
            }
        }
    }
}
