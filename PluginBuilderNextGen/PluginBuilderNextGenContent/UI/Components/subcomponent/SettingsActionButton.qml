// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

/*!
 * \brief Flat button used by the Settings pages.
 *
 * EN: The same twenty lines of Rectangle, Label, HoverHandler and MouseArea
 *     were copied for every button in the Settings dialog, so each new one was
 *     a chance to drift: a different radius here, a hover colour that was not
 *     quite the others there. This is that shape, once.
 *
 *     `danger` is for an action that destroys something. It only changes the
 *     colours -- the confirmation is the caller's business, since what needs
 *     confirming differs from one button to the next.
 *
 * FR: Les memes vingt lignes de Rectangle, Label, HoverHandler et MouseArea
 *     etaient recopiees pour chaque bouton du dialogue Settings, si bien que
 *     chaque nouveau bouton etait une occasion de deriver : un rayon different
 *     ici, une couleur de survol pas tout a fait la meme la. Voici cette forme,
 *     une seule fois.
 *
 *     `danger` sert aux actions qui detruisent quelque chose. Il ne change que
 *     les couleurs -- la confirmation regarde l appelant, puisque ce qu il faut
 *     confirmer differe d un bouton a l autre.
 */
Rectangle {
    id: root

    //! EN: Text shown on the button.
    //! FR: Texte affiché sur le bouton.
    property string label: ""

    //! EN: Width the layout should give it; the height is fixed.
    //! FR: Largeur que la mise en page doit lui donner ; la hauteur est fixe.
    property int preferredWidth: 140

    //! EN: Paint it as a destructive action.
    //! FR: L affiche comme une action destructrice.
    property bool danger: false

    /*!
     * EN: The action is running; the button is dimmed and ignores clicks.
     *
     *     Blocking the click matters as much as the dimming: without it a
     *     second click queues a second run of something already in progress.
     *
     * FR: L action est en cours ; le bouton est atténué et ignore les clics.
     *
     *     Bloquer le clic compte autant que l atténuation : sans cela un second
     *     clic met en file une seconde exécution de quelque chose déjà en cours.
     */
    property bool busy: false

    // EN: Emitted on click; ignored while busy.
    // FR: Émis au clic ; ignoré pendant que busy est vrai.
    signal clicked()

    Layout.preferredWidth: root.preferredWidth
    implicitWidth:  root.preferredWidth
    implicitHeight: 34
    radius: 8

    opacity: busy ? 0.55 : 1.0

    color: danger
             ? ((hover.hovered && !busy) ? "#3a1d22" : "#2a151a")
             : ((hover.hovered && !busy) ? "#1e2636" : "#181f2b")
    border.color: danger ? "#7d3440" : "#344055"
    border.width: 1

    // EN: The hover colour change is the button's only visual feedback: without
    //     a transition it blinks.
    // FR: Le changement de couleur au survol est le seul retour visuel du bouton :
    //     sans transition il clignote.
    Behavior on color { ColorAnimation { duration: 90 } }

    Label {
        anchors.centerIn: parent
        text: root.label
        font.pixelSize: 12
        color: root.danger ? "#ff6b81" : "#b3bdd0"
    }

    HoverHandler { id: hover }

    MouseArea {
        anchors.fill: parent
        enabled: !root.busy
        cursorShape: root.busy ? Qt.ArrowCursor : Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
