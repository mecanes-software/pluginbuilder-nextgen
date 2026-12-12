import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

/*
 * EN: ThemedComboBox.qml — drop-in ComboBox with the application's dark theme.
 *     Used by the "Build profile" and "Priority" selectors. All colors are
 *     injectable so the component has no dependency on the form's palette.
 * FR: ThemedComboBox.qml — ComboBox prêt à l'emploi au thème sombre de
 *     l'application. Utilisé par les sélecteurs « Build profile » et
 *     « Priority ». Toutes les couleurs sont injectables, le composant n'a donc
 *     aucune dépendance à la palette du formulaire.
 */
ComboBox {
    id: control

    /*
     * EN: Theme tokens. Defaults mirror the App.qml palette; the form overrides
     *     them with root.* values.
     * FR: Jetons de thème. Les valeurs par défaut reprennent la palette
     *     d'App.qml ; le formulaire les remplace par les valeurs root.*.
     */
    property color colorBg:         "#131820"
    property color colorPanel:      "#181f2b"
    property color colorPanelHi:    "#1e2636"
    property color colorLine:       "#2a3447"
    property color colorLineSoft:   "#344055"
    property color colorAccent:     "#5aa9ff"
    property color colorAccentSoft: "#1b3450"
    property color colorTxt:        "#eef2fb"
    property color colorTxtSoft:    "#b3bdd0"
    property color colorTxtDim:     "#7f8aa1"

    implicitHeight: 40
    font.pixelSize: 13
    font.family: "Consolas"

    /*
     * EN: Closed control: rounded dark field; the border turns accent while the
     *     combo has active focus.
     * FR: Contrôle fermé : champ sombre arrondi ; la bordure passe à l'accent
     *     quand le combo a le focus actif.
     */
    background: Rectangle {
        radius: 12
        color: control.colorBg
        border.color: control.activeFocus ? control.colorAccent
                                          : control.colorLineSoft
        border.width: 1
    }

    contentItem: Label {
        leftPadding: 14
        rightPadding: 34
        /*
         * EN: displayText comes from the model; padding reserves room for the
         *     chevron on the right. Disabled state uses the dim text color.
         * FR: displayText provient du modèle ; le padding réserve la place du
         *     chevron à droite. L'état désactivé utilise la couleur de texte
         *     atténuée.
         */
        text: control.displayText
        font: control.font
        color: control.enabled ? control.colorTxt : control.colorTxtDim
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Label {
        /*
         * EN: Text chevron pinned to the right edge and vertically centered; it
         *     is not an image so it scales with fonts/themes.
         * FR: Chevron texte ancré au bord droit et centré verticalement ; ce n'est
         *     pas une image, il suit donc les polices/thèmes.
         */
        x: control.width - width - 14
        y: (control.height - height) / 2
        text: "▾"
        font.pixelSize: 12
        color: control.enabled ? control.colorTxtSoft : control.colorTxtDim
    }

    delegate: ItemDelegate {
        id: item

        width: control.width
        height: 38
        /*
         * EN: Highlight follows both mouse hover and keyboard navigation through
         *     control.highlightedIndex.
         * FR: La surbrillance suit à la fois le survol souris et la navigation
         *     clavier via control.highlightedIndex.
         */
        highlighted: control.highlightedIndex === index

        contentItem: Label {
            text: modelData
            /*
             * EN: Entry label: accent when highlighted, normal text otherwise.
             * FR: Libellé d'entrée : accent si surligné, texte normal sinon.
             */
            font.pixelSize: 13
            font.family: "Consolas"
            color: item.highlighted ? control.colorAccent : control.colorTxt
            verticalAlignment: Text.AlignVCenter
            leftPadding: 12
        }

        background: Rectangle {
            radius: 8
            color: item.highlighted ? control.colorAccentSoft : "transparent"
        }
    }

    popup: Popup {
        id: popup

        /*
         * EN: Popup opens right under the control, spans its width, sizes to the
         *     content with a 280 px cap, and does not dim the background
         *     (dim: false) to keep the rest of the form readable.
         * FR: Le popup s'ouvre juste sous le contrôle, épouse sa largeur, se
         *     dimensionne sur le contenu avec un plafond de 280 px, et n'assombrit
         *     pas l'arrière-plan (dim: false) pour garder le reste du formulaire
         *     lisible.
         */
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 280)
        padding: 4
        dim: false

        background: Rectangle {
            radius: 12
            color: control.colorPanel
            border.color: control.colorLine
            border.width: 1
        }

        contentItem: ListView {
            /*
             * EN: The delegate model is attached only while the popup is visible,
             *     avoiding instantiating every item at startup. currentIndex is
             *     synced with the keyboard highlight and scrolling stops at the
             *     bounds.
             * FR: Le modèle de délégués n'est attaché que pendant la visibilité du
             *     popup, évitant d'instancier tous les éléments au démarrage.
             *     currentIndex est synchronisé avec la surbrillance clavier et le
             *     défilement s'arrête aux bornes.
             */
            clip: true
            implicitHeight: contentHeight
            model: popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds

            ScrollIndicator.vertical: ScrollIndicator { }
        }

        enter: Transition {
            // EN: Quick fade-in (opacity only, 120 ms).
            // FR: Apparition rapide en fondu (opacité seule, 120 ms).
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 }
        }
        exit: Transition {
            // EN: Slightly faster fade-out (80 ms) when closing.
            // FR: Disparition légèrement plus rapide (80 ms) à la fermeture.
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 80 }
        }
    }
}
