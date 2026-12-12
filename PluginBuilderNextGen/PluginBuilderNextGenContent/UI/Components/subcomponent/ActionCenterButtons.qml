import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

/*
 * EN: ActionCenterButtons.qml — the two primary actions of the editor:
 *     "Add to queue" / "Save changes" (secondary style) and "Build now"
 *     (accent style). The component is purely presentational: it exposes state
 *     properties and re-emits clicks as signals.
 * FR: ActionCenterButtons.qml — les deux actions principales de l'éditeur :
 *     « Add to queue » / « Save changes » (style secondaire) et « Build now »
 *     (style accent). Le composant est purement présentationnel : il expose des
 *     propriétés d'état et réémet les clics en signaux.
 */
RowLayout {
    id: root
    spacing: 12

    // ── EN: States ────────────────────────────────────────────────
    // ── FR: États ─────────────────────────────────────────────────
    /*
     * EN: State contract driven by MainScreenForm:
     *       viewingEditable — a queued job is selected and can be saved;
     *       readOnly        — a running/finished job is displayed;
     *       formValid       — minimum required fields are filled;
     *       isBuilding      — a build is running somewhere in the queue.
     * FR: Contrat d'état piloté par MainScreenForm :
     *       viewingEditable — un job en file est sélectionné et peut être
     *                         enregistré ;
     *       readOnly        — un job en cours/terminé est affiché ;
     *       formValid       — les champs minimaux requis sont remplis ;
     *       isBuilding      — un build tourne quelque part dans la file.
     */
    property bool viewingEditable: false
    property bool readOnly:        false
    property bool formValid:       false
    property bool isBuilding:      false

    /*
     * EN: Primary button is enabled when saving an editable job, or when the
     *     form is valid and not read-only.
     * FR: Le bouton primaire est actif lors de l'enregistrement d'un job
     *     éditable, ou quand le formulaire est valide et non en lecture seule.
     */
    readonly property bool addEnabled: viewingEditable || (formValid && !readOnly)

    // ── EN: Signals ───────────────────────────────────────────────
    // ── FR: Signaux ───────────────────────────────────────────────
    // EN: Emitted by the primary button (Add or Save); handled by MainScreen.
    // FR: Émis par le bouton primaire (Add ou Save) ; traité par MainScreen.
    signal primaryActionRequested()
    // EN: Emitted by "Build now"; handled by MainScreen.
    // FR: Émis par « Build now » ; traité par MainScreen.
    signal buildNowRequested()

    // ── EN: Colors ────────────────────────────────────────────────
    // ── FR: Couleurs ──────────────────────────────────────────────
    /*
     * EN: Theme injection with dark defaults so the row can be previewed alone.
     * FR: Injection du thème avec valeurs sombres par défaut pour prévisualiser
     *     la rangée seule.
     */
    property color colorAccent:    "#5aa9ff"
    property color colorAccentHov: "#3d8ef0"
    property color colorPanelHi:   "#1e2636"
    property color colorPanelSoft: "#232e40"
    property color colorLine:      "#2a3447"
    property color colorLineSoft:  "#344055"
    property color colorTxt:       "#eef2fb"
    property color colorTxtSoft:   "#b3bdd0"

    // ── EN: Add to queue / Save changes ────────────────────────────
    // ── FR: Ajouter à la file / Enregistrer ────────────────────────
    /*
     * EN: Secondary button. Label and icon flip between "+ Add to queue" and
     *     "💾 Save changes" depending on viewingEditable. Opacity drops to 0.4
     *     when disabled; hover lightens the panel and the border.
     * FR: Bouton secondaire. Libellé et icône basculent entre « + Add to queue »
     *     et « 💾 Save changes » selon viewingEditable. L'opacité tombe à 0.4
     *     quand il est désactivé ; le survol éclaircit le panneau et la bordure.
     */
    Rectangle {
        id: addQBtn
        Layout.preferredWidth:  addQLbl.implicitWidth + 44
        Layout.preferredHeight: 44
        Layout.alignment:       Qt.AlignVCenter
        radius:  12
        opacity: root.addEnabled ? 1.0 : 0.4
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
            cursorShape:  root.addEnabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            enabled:      root.addEnabled
            // EN: Emits the intent; MainScreen decides whether it is an update or
            //     a new job.
            // FR: Émet l'intention ; MainScreen décide s'il s'agit d'une mise à
            //     jour ou d'un nouveau job.
            onClicked:    root.primaryActionRequested()
            Accessible.role: Accessible.Button
            Accessible.name: root.viewingEditable ? "Save changes" : "Add to queue"
            Accessible.onPressAction: if (enabled) clicked(null)
        }
    }

    // ── EN: Build now ──────────────────────────────────────────────
    // ── FR: Construire maintenant ──────────────────────────────────
    /*
     * EN: Primary accent button. Enabled only when the form is valid and no
     *     build is already running; opacity 0.4 otherwise. A subtle vertical
     *     gradient overlay gives it depth.
     * FR: Bouton principal accent. Actif seulement si le formulaire est valide
     *     et qu'aucun build ne tourne déjà ; opacité 0.4 sinon. Un léger dégradé
     *     vertical lui donne du relief.
     */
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
            // EN: Emits the build intent; MainScreen builds the selected job or
            //     creates one on the fly.
            // FR: Émet l'intention de build ; MainScreen construit le job
            //     sélectionné ou en crée un à la volée.
            onClicked:    root.buildNowRequested()
            Accessible.role: Accessible.Button
            Accessible.name: "Build now"
            Accessible.onPressAction: if (enabled) clicked(null)
        }
    }
}
