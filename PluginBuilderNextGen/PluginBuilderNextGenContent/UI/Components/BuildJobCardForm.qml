// BuildJobCard.qml
/*
 * EN: BuildJobCardForm.qml — compact card used as the ListView delegate in the
 *     queue sidebar. It is a dumb view: every value and color arrives through
 *     properties, clicks are re-emitted as signals, and it never touches the
 *     backend directly.
 * FR: BuildJobCardForm.qml — carte compacte utilisée comme délégué de ListView
 *     dans la sidebar de file. C'est une vue passive : chaque valeur et couleur
 *     arrive par propriété, les clics sont réémis en signaux, et elle ne touche
 *     jamais directement au backend.
 */
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

/*
 * EN: Root card. A rounded Rectangle whose height derives from its content
 *     column and whose background reacts to hover.
 * FR: Carte racine. Un Rectangle arrondi dont la hauteur dérive de sa colonne
 *     de contenu et dont le fond réagit au survol.
 */
Rectangle {
    id: root

    // EN: Left-click selects the job; right-click opens the context menu.
    // FR: Le clic gauche sélectionne le job ; le clic droit ouvre le menu
    //     contextuel.
    signal clicked
    // EN: Emitted by the context menu "Delete" entry, handled by the parent.
    // FR: Émis par l'entrée « Delete » du menu contextuel, traité par le parent.
    signal deleteRequested()

    // ── EN: Properties ──────────────────────────────────────────
    // ── FR: Propriétés ──────────────────────────────────────────
    /*
     * EN: Job data contract, filled from the model roles by the sidebar
     *     delegate. `jobMeta` is currently unused by the layout but kept for
     *     compatibility.
     * FR: Contrat de données du job, rempli depuis les rôles du modèle par le
     *     délégué de la sidebar. `jobMeta` n'est pas utilisé par la mise en page
     *     actuelle mais conservé pour compatibilité.
     */
    property string jobName
    property string jobMeta

    // EN: e.g. "building" | "queued" | "failed" | "done"
    // FR: ex. "building" | "queued" | "failed" | "done"
    // EN: Status key driving colors and the status label.
    // FR: Clé de statut pilotant les couleurs et le libellé de statut.
    property string jobStatus

    // EN: e.g. 0–100
    // FR: ex. 0–100
    // EN: Progress percentage used by the bar and the right-hand label.
    // FR: Pourcentage de progression utilisé par la barre et le libellé de
    //     droite.
    property int jobProgress
    // EN: Latest build message, elided on a single line.
    // FR: Dernier message de build, élidé sur une seule ligne.
    property string jobMessage

    // EN: e.g. 1.0
    // FR: ex. 1.0
    // EN: Plugin version displayed nowhere on the card today but kept in the
    //     contract for future use.
    // FR: Version du plugin, non affichée sur la carte aujourd'hui mais conservée
    //     dans le contrat pour un usage futur.
    property string jobVersion

    // [ 'production', 'Debug']
    // EN: Build profile string (not rendered by this card).
    // FR: Chaîne du profil de build (non rendue par cette carte).
    property string jobBuildProfile

    // ["Normal", "High", "Urgent"]
    // EN: Priority string (not rendered by this card).
    // FR: Chaîne de priorité (non rendue par cette carte).
    property string jobPriority

    // EN: CSV strings preformatted by the backend; the card only replaces the
    //     commas with double spaces for display.
    // FR: Chaînes CSV préformatées par le backend ; la carte ne fait que
    //     remplacer les virgules par des doubles espaces pour l'affichage.
    // EN: e.g. "5.3,5.4"
    // FR: ex. "5.3,5.4"
    property string jobUEVersions
    // EN: e.g. "Win64,Linux"
    // FR: ex. "Win64,Linux"
    property string jobPlatforms


    // ── EN: Colors (to bind to the parent/theme colors) ────────
    // ── FR: Couleurs (à binder sur celles du parent/theme) ─────
    /*
     * EN: Theme injection. Every color has a dark-theme default so the card can
     *     be previewed standalone, but the sidebar always overrides them.
     * FR: Injection du thème. Chaque couleur a une valeur sombre par défaut pour
     *     que la carte soit prévisualisable seule, mais la sidebar les remplace
     *     toujours.
     */
    property color colorAccent: "#4d7cfe"
    property color colorAccentSoft: Qt.rgba(0.302, 0.486, 0.996, 0.12)
    property color colorGreen: "#34d399"
    property color colorGreenSoft: Qt.rgba(0.204, 0.831, 0.600, 0.12)
    // property color colorRed: "#f87171"
    property color colorPanel: "#111827"
    property color colorPanelHi: "#1a2235"
    property color colorLine: Qt.rgba(1, 1, 1, 0.08)
    property color colorTxt: "#e2e8f0"
    property color colorTxtSoft: "#94a3b8"
    property color colorTxtDim: "#4b5563"
    property color colorRed:    "#ff6d7a"
    property color colorRedSoft:"#421921"
    property color colorAmber:  "#ffbe55"
    property color colorAmberSoft: "#3a2a10"

    // ── EN: Computed helpers ─────────────────────────────────────
    // ── FR: Helpers calculés ─────────────────────────────────────
    /*
     * EN: Status-driven palette/label mapping, identical semantics to the stat
     *     cards: building → accent, done → green, failed → red, partial → amber,
     *     queued/unknown → dim text.
     * FR: Correspondance palette/libellé pilotée par le statut, sémantique
     *     identique aux stat cards : building → accent, done → vert,
     *     failed → rouge, partial → ambre, queued/inconnu → texte atténué.
     */
    readonly property color statusColor: jobStatus === "building" ? colorAccent : jobStatus === "done" ? colorGreen : jobStatus === "failed" ? colorRed : jobStatus === "partial" ? colorAmber : colorTxtDim

    readonly property color statusColorSoft: jobStatus === "building" ? colorAccentSoft : jobStatus === "done" ? colorGreenSoft : jobStatus === "failed" ? colorRedSoft : jobStatus === "partial" ? colorAmberSoft : Qt.rgba(1, 1, 1, 0.05)

    readonly property string statusLabel: jobStatus === "building" ? "Building" : jobStatus === "done" ? "Done" : jobStatus === "failed" ? "Failed" : jobStatus === "partial" ? "Partial" : "Queued"

    // EN: Progress fill (failed stays red, partial amber, otherwise accent).
    // FR: Remplissage de progression (échec rouge, partiel ambre, sinon accent).
    readonly property color progressBarColor: jobStatus === "failed" ? colorRed : jobStatus === "done" ? colorGreen : jobStatus === "partial" ? colorAmber : colorAccent

    // ── EN: Geometry & style ─────────────────────────────────────
    // ── FR: Géométrie et style ───────────────────────────────────
    /*
     * EN: Card sizing/style: content height + 26 px padding, hover raises the
     *     background, and a building job gets a translucent accent border.
     * FR: Taille/style de la carte : hauteur du contenu + 26 px de marge, le
     *     survol éclaircit le fond, et un job en build reçoit une bordure accent
     *     translucide.
     */
    height: jInner.implicitHeight + 26
    radius: 14
    color: jHov.hovered ? colorPanelHi : colorPanel
    border.width: 1
    border.color: jobStatus === "building" ? Qt.rgba(0.353, 0.663, 1.0,
                                                     0.42) : colorLine

    Behavior on color {
        ColorAnimation {
            duration: 100
        }
    }
    Behavior on border.color {
        ColorAnimation {
            duration: 100
        }
    }

    // ── EN: Content ──────────────────────────────────────────────
    // ── FR: Contenu ──────────────────────────────────────────────
    /*
     * EN: Inner content column (13 px padding, 6 px spacing between rows).
     * FR: Colonne de contenu interne (13 px de marge, 6 px d'espacement entre
     *     les rangées).
     */
    ColumnLayout {
        id: jInner
        anchors.fill: parent
        anchors.margins: 13
        spacing: 6

        // EN: Row: dot · name/meta · status pill
        // FR: Rangée : point · nom/méta · pill de statut
        /*
         * EN: Header row: status dot, job name with UE/OS summaries, flexible
         *     spacer and the colored status pill.
         * FR: Rangée d'en-tête : point de statut, nom du job avec résumés UE/OS,
         *     espace flexible et pill de statut colorée.
         */
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 9
                Layout.preferredHeight: 9
                radius: 5
                color: statusColor
            }

            ColumnLayout {
                spacing: 2

                Label {
                    text: root.jobName
                    font.pixelSize: 12
                    font.bold: true
                    color: root.colorTxt
                }

                // EN: UE versions
                // FR: Versions UE
                /*
                 * EN: UE summary: the CSV string is split on commas and rejoined
                 *     with two spaces so versions read "5.3  5.4" without chips.
                 * FR: Résumé UE : la chaîne CSV est découpée sur les virgules et
                 *     recomposée avec deux espaces pour lire « 5.3  5.4 » sans
                 *     chips.
                 */
                RowLayout {
                    spacing: 4
                    Label {
                        text: "UE"
                        font.pixelSize: 11
                        font.bold: true
                        color: root.colorAccent
                        font.family: "Consolas"
                    }
                    Label {
                        text: root.jobUEVersions.split(",").join("  ")
                        font.pixelSize: 9
                        color: root.colorTxtDim
                        font.family: "Consolas"
                    }
                }

                // EN: Platforms
                // FR: Plateformes
                // EN: Same CSV-to-spaced-text rendering for target platforms.
                // FR: Même rendu CSV → texte espacé pour les plateformes cibles.
                RowLayout {
                    spacing: 4
                    Label {
                        text: "OS"
                        font.pixelSize: 11
                        font.bold: true
                        color: root.colorTxtSoft
                        font.family: "Consolas"
                    }
                    Label {
                        text: root.jobPlatforms.split(",").join("  ")
                        font.pixelSize: 9
                        color: root.colorTxtDim
                        font.family: "Consolas"
                    }
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Rectangle {
                Layout.preferredWidth: pillLbl.implicitWidth + 14
                Layout.preferredHeight: 20
                radius: 10
                color: statusColorSoft
                Label {
                    id: pillLbl
                    anchors.centerIn: parent
                    text: statusLabel
                    font.pixelSize: 10
                    font.bold: true
                    color: statusColor
                }
            }
        }

        // EN: Progress bar
        // FR: Barre de progression
        /*
         * EN: Thin progress track with a fill width equal to jobProgress%.
         *     Width changes are animated over 300 ms (OutCubic).
         * FR: Rail de progression fin avec une largeur de remplissage égale à
         *     jobProgress %. Les changements de largeur sont animés sur 300 ms
         *     (OutCubic).
         */
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 7
            radius: 4
            color: "#0a0e15"
            border.color: Qt.rgba(1, 1, 1, 0.03)
            border.width: 1

            Rectangle {
                width: parent.width * (root.jobProgress / 100)
                height: parent.height
                radius: 4
                color: progressBarColor
                Behavior on width {
                    NumberAnimation {
                        duration: 300
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }

        // EN: Row: message · percentage
        // FR: Row : message · pourcentage
        /*
         * EN: Last line: elided build message and the numeric percentage.
         * FR: Dernière ligne : message de build élidé et pourcentage numérique.
         */
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: root.jobMessage
                font.pixelSize: 10
                color: root.colorTxtDim
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Label {
                text: root.jobProgress + "%"
                font.pixelSize: 10
                font.bold: true
                color: root.colorTxtSoft
            }
        }
    }

    // ── EN: Interactions ─────────────────────────────────────────
    // ── FR: Interactions ─────────────────────────────────────────
    /*
     * EN: Hover handler changes the card background; the full-card MouseArea
     *     selects on left click and opens the context menu on right click.
     *     Accessibility exposes the card as a list item with a spoken summary.
     * FR: Le HoverHandler change le fond de la carte ; la MouseArea plein écran
     *     sélectionne au clic gauche et ouvre le menu contextuel au clic droit.
     *     L'accessibilité expose la carte comme un élément de liste avec un
     *     résumé vocal.
     */
    HoverHandler {
        id: jHov
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton)
                    contextMenu.popup()
                else
                    root.clicked()
            }
        Accessible.role: Accessible.ListItem
        Accessible.name: root.jobName + ", " + statusLabel + ", " + root.jobProgress + "%"
        Accessible.onPressAction: root.clicked()
    }


    Menu {
        id: contextMenu

        // EN: Rounded popup panel using the card palette.
        // FR: Panneau déroulant arrondi utilisant la palette de la carte.
        background: Rectangle {
            implicitWidth: 190
            radius:        10
            color:         root.colorPanel
            border.color:  root.colorLine
            border.width:  1
        }

        // ── EN: Info (non-clickable) ────────────────────────────
        // ── FR: Info (non-cliquable) ────────────────────────────
        /*
         * EN: Disabled header item repeating the job name, used as a title for
         *     the context menu.
         * FR: Élément d'en-tête désactivé répétant le nom du job, utilisé comme
         *     titre du menu contextuel.
         */
        MenuItem {
            enabled: false
            contentItem: Label {
                text:           root.jobName
                font.pixelSize: 12
                font.bold:      true
                color:          root.colorTxtSoft
                leftPadding:    12
                verticalAlignment: Text.AlignVCenter
            }
            background: Item { implicitHeight: 36 }
        }

        // ── EN: Separator ───────────────────────────────────────
        // ── FR: Séparateur ──────────────────────────────────────
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: root.colorLine
            }
        }

        // ── EN: Delete ──────────────────────────────────────────
        // ── FR: Supprimer ───────────────────────────────────────
        /*
         * EN: Destructive red entry; it does not remove anything itself, it only
         *     emits deleteRequested() so the queue model stays owned by the
         *     parent.
         * FR: Entrée destructive rouge ; elle ne supprime rien elle-même, elle
         *     émet seulement deleteRequested() pour que le modèle de file reste
         *     la propriété du parent.
         */
        MenuItem {
            onTriggered: root.deleteRequested()

            contentItem: Label {
                text:           "Delete"
                font.pixelSize: 13
                color:          parent.highlighted ? root.colorRed : root.colorTxtSoft
                leftPadding:    12
                verticalAlignment: Text.AlignVCenter
                Behavior on color { ColorAnimation { duration: 80 } }
            }

            background: Rectangle {
                implicitHeight: 40
                radius:         6
                color:          parent.highlighted ? root.colorRedSoft : "transparent"
                Behavior on color { ColorAnimation { duration: 80 } }
            }
        }
    }
}



