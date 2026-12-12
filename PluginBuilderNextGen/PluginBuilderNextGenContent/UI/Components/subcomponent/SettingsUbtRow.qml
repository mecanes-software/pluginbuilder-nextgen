import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

/*
 * EN: SettingsUbtRow.qml — reusable settings row: a label, a read-only path
 *     field (elided in the middle) and Browse / optional Delete actions. Used
 *     both by the Settings dialog (default output folder) and by the Unreal
 *     Engine dialog (one row per configured engine).
 * FR: SettingsUbtRow.qml — ligne de réglage réutilisable : un libellé, un champ
 *     de chemin en lecture seule (élidé au milieu) et des actions Browse /
 *     Delete optionnelle. Utilisée à la fois par le dialogue Settings (dossier de
 *     sortie par défaut) et par le dialogue Unreal Engine (une ligne par moteur
 *     configuré).
 */
Rectangle {
    id: root
    /*
     * EN: Fixed 54 px row height; implicitHeight is set explicitly because the
     *     component is used inside Repeater/Layouts that rely on it.
     * FR: Hauteur de ligne fixe de 54 px ; implicitHeight est défini
     *     explicitement car le composant est utilisé dans des Repeater/Layouts
     *     qui s'appuient dessus.
     */
    height: 54
    implicitHeight: 54
    color: "transparent"

    /*
     * EN: Public contract:
     *       label         — left caption ("UE 5.3", "Output", ...);
     *       pathText      — current path, empty means "Not configured";
     *       showSeparator — draw the bottom rule (true outside popups);
     *       showDelete    — show the Delete button (Unreal Engine rows only).
     * FR: Contrat public :
     *       label         — légende de gauche (« UE 5.3 », « Output », ...) ;
     *       pathText      — chemin courant, vide signifie « Not configured » ;
     *       showSeparator — dessine le filet bas (vrai hors popup) ;
     *       showDelete    — affiche le bouton Delete (lignes Unreal Engine
     *                       uniquement).
     */
    property string label:    ""
    property string pathText: ""
    property bool showSeparator: true
    property bool showDelete:    false
    // EN: Browse was clicked; the owner opens the appropriate file dialog.
    // FR: Browse a été cliqué ; le propriétaire ouvre le dialogue adapté.
    signal browseClicked()
    // EN: Delete was clicked; the owner removes this path from settings.
    // FR: Delete a été cliqué ; le propriétaire retire ce chemin des réglages.
    signal deleteClicked()

    /*
     * EN: The component is instantiated from dialogs that do not inherit the App
     *     palette, so the few colors it needs are duplicated here as injectable
     *     properties with dark defaults.
     * FR: Le composant est instancié depuis des dialogues qui n'héritent pas de
     *     la palette d'App.qml ; les quelques couleurs nécessaires sont donc
     *     dupliquées ici en propriétés injectables avec des défauts sombres.
     */
    // EN: Palette inherited from App.qml through parent attachment → not available
    // EN: The necessary colors are duplicated here
    // FR: Palette héritée depuis App.qml via attachement parent → non disponible
    // FR: On duplique les couleurs nécessaires
    property color colorLine:    "#2a3447"
    property color colorBgSoft:  "#131820"
    property color colorLineSoft:"#344055"
    property color colorTxtSoft: "#b3bdd0"
    property color colorTxtDim:  "#7f8aa1"
    property color colorPanelHi: "#1e2636"
    property color colorRed:     "#ff6d7a"
    property color colorRedSoft: "#421921"

    Rectangle {
        /*
         * EN: Bottom separator, optional so rows can be stacked inside a
         *     ScrollView without doubling lines.
         * FR: Filet bas, optionnel afin d'empiler des lignes dans un ScrollView
         *     sans doubler les traits.
         */
        visible: root.showSeparator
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
            /*
             * EN: Caption column with a minimum width so paths align between
             *     rows regardless of caption length.
             * FR: Colonne de légende avec largeur minimale pour aligner les
             *     chemins entre les lignes quelle que soit la longueur du
             *     libellé.
             */
            font.pixelSize: 13; font.bold: true
            color: root.colorTxtSoft
            Layout.minimumWidth: 52
        }

        // EN: Path field — reads from settingsManager via pathText
        // FR: Champ chemin — lit depuis settingsManager via pathText
        /*
         * EN: Read-only path box. The label elides in the middle (keeps the
         *     drive/root and the file name visible) and falls back to a dim
         *     "Not configured" when pathText is empty.
         * FR: Boîte de chemin en lecture seule. Le libellé est élidé au milieu
         *     (garde la racine/lecteur et le nom de fichier visibles) et affiche
         *     un « Not configured » atténué quand pathText est vide.
         */
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            radius: 10
            color: root.colorBgSoft
            border.color: root.colorLineSoft; border.width: 1

            Label {
                anchors.left: parent.left; anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: root.pathText !== "" ? root.pathText : "Not configured"
                font.pixelSize: 12; font.family: "Consolas"
                color: root.pathText !== "" ? root.colorTxtSoft : root.colorTxtDim
                elide: Text.ElideMiddle
                width: parent.width - 24
            }
        }

        // EN: Browse button — calls settingsManager.browseUbtPath()
        // FR: Bouton Browse — appelle settingsManager.browseUbtPath()
        /*
         * EN: Browse button. The component only emits the signal; the owner
         *     decides which manager method/dialog to call.
         * FR: Bouton Browse. Le composant émet seulement le signal ; le
         *     propriétaire décide quelle méthode/dialogue du manager appeler.
         */
        Rectangle {
            Layout.preferredWidth: 80
            Layout.preferredHeight: 36
            radius: 10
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
                Accessible.role: Accessible.Button
                Accessible.name: "Browse UBT path for " + root.label
                Accessible.onPressAction: root.browseClicked()
            }
        }

        // EN: Delete button (Unreal Engine popup only)
        // FR: Bouton Delete (uniquement dans le popup Unreal Engine)
        /*
         * EN: Delete button, visible only when showDelete is true. Hover fills
         *     it with the soft red background; the click only emits
         *     deleteClicked().
         * FR: Bouton Delete, visible seulement si showDelete est vrai. Le survol
         *     le remplit du fond rouge doux ; le clic émet seulement
         *     deleteClicked().
         */
        Rectangle {
            visible: root.showDelete
            Layout.preferredWidth: 76
            Layout.preferredHeight: 36
            radius: 10
            color: delHov.hovered ? root.colorRedSoft : "transparent"
            border.color: root.colorLineSoft
            border.width: 1

            Label {
                anchors.centerIn: parent
                text: "Delete"
                font.pixelSize: 12
                font.bold: true
                color: root.colorRed
            }

            HoverHandler { id: delHov }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.deleteClicked()
                Accessible.role: Accessible.Button
                Accessible.name: "Delete " + root.label
                Accessible.onPressAction: root.deleteClicked()
            }
        }
    }
}
