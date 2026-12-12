import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/*
 * EN: BuildLogPanel.qml — bottom live-log panel. It renders the shared log model
 *     (ListModel with timeString/level/message roles), animates an activity dot,
 *     shows elapsed time when the backend provides it and exposes a Clear
 *     action as a signal.
 * FR: BuildLogPanel.qml — panneau de log temps réel en bas. Il rend le modèle de
 *     log partagé (ListModel avec les rôles timeString/level/message), anime un
 *     point d'activité, affiche le temps écoulé quand le backend le fournit et
 *     expose une action Clear sous forme de signal.
 */
Rectangle {
    id: root

    // ── EN: Signals ───────────────────────────────────────────────
    // ── FR: Signaux ───────────────────────────────────────────────
    // EN: Emitted by the Clear label; MainScreen clears the log model.
    // FR: Émis par le libellé Clear ; MainScreen vide le modèle de log.
    signal clearLogRequested()

    // ── EN: Context props ──────────────────────────────────────────
    // ── FR: Propriétés de contexte ─────────────────────────────────
    /*
     * EN: Context inputs:
     *       viewingJob — true when the log is filtered on a selected job;
     *       wide/medium — responsive flags for margins/timestamp/elapsed pill;
     *       jobName — title suffix in job mode;
     *       elapsedText — formatted duration supplied by the backend;
     *       logSource — the ListModel to display.
     * FR: Entrées de contexte :
     *       viewingJob — vrai quand le log est filtré sur un job sélectionné ;
     *       wide/medium — drapeaux responsive pour marges/timestamp/pill ;
     *       jobName — suffixe du titre en mode job ;
     *       elapsedText — durée formatée fournie par le backend ;
     *       logSource — le ListModel à afficher.
     */
    property bool   viewingJob:  false
    property bool   wide:        false
    property bool   medium:      false
    property string jobName:     ""
    // EN: Provided by the backend while a build is running
    // FR: Fourni par le backend quand un build tourne
    property string elapsedText: ""

    // EN: Will be passed from MainScreenForm
    // FR: Sera passé depuis MainScreenForm
    property var logSource: null

    // ── EN: Colors ────────────────────────────────────────────────
    // ── FR: Couleurs ──────────────────────────────────────────────
    /*
     * EN: Theme injection; defaults match the application dark palette.
     * FR: Injection du thème ; les valeurs par défaut correspondent à la palette
     *     sombre de l'application.
     */
    property color colorBg:       "#0d1017"
    property color colorBgSoft:   "#131820"
    property color colorLine:     "#2a3447"
    property color colorGreen:    "#39d08f"
    property color colorAmber:    "#ffbe55"
    property color colorAmberSoft:"#3a2a10"
    property color colorGreenSoft:"#153728"
    property color colorRed:      "#ff6d7a"
    property color colorRedSoft:  "#421921"
    property color colorTxt:      "#eef2fb"
    property color colorTxtSoft:  "#b3bdd0"
    property color colorTxtDim:   "#7f8aa1"
    property color colorTxtHint:  "#3d4e66"

    // ── EN: Style ─────────────────────────────────────────────────
    // ── FR: Style ─────────────────────────────────────────────────
    // EN: Panel background plus a top rule separating it from the editor form.
    // FR: Fond du panneau plus un filet supérieur le séparant du formulaire.
    color: root.colorBgSoft

    Rectangle {
        anchors.top:   parent.top
        anchors.left:  parent.left
        anchors.right: parent.right
        height: 1
        color:  root.colorLine
    }

    ColumnLayout {
        anchors.fill:        parent
        /*
         * EN: Horizontal margins follow the same responsive rule as the editor
         *     (28 px wide / 18 px otherwise), with 14 px top/bottom padding.
         * FR: Les marges horizontales suivent la même règle responsive que
         *     l'éditeur (28 px en large / 18 px sinon), avec 14 px en haut/bas.
         */
        anchors.leftMargin:  root.wide ? 28 : 18
        anchors.rightMargin: root.wide ? 28 : 18
        anchors.topMargin:    14
        anchors.bottomMargin: 14
        spacing: 12

        // ── EN: Header ─────────────────────────────────────────────
        // ── FR: En-tête ────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            // EN: Animated dot
            // FR: Dot animé
            /*
             * EN: Activity dot: green and pulsing when no specific job is
             *     selected (live output), dim and static when a job is shown.
             * FR: Point d'activité : vert et pulsant quand aucun job précis n'est
             *     sélectionné (sortie live), atténué et fixe quand un job est
             *     affiché.
             */
            Rectangle {
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: root.viewingJob ? root.colorTxtDim : root.colorGreen

                SequentialAnimation on opacity {
                    running: !root.viewingJob
                    loops:   Animation.Infinite
                    NumberAnimation { to: 0.15; duration: 850 }
                    NumberAnimation { to: 1.0;  duration: 850 }
                }
            }

            // EN: Title
            // FR: Titre
            /*
             * EN: Title switches between "Log — <job>" and "Live build output".
             * FR: Le titre bascule entre « Log — <job> » et « Live build output ».
             */
            Label {
                text: root.viewingJob
                      ? ("Log  —  " + root.jobName)
                      : "Live build output"
                font.pixelSize: 14
                font.bold:      true
                color:          root.colorTxt
            }

            // EN: Elapsed timer (hidden while the backend does not provide the value)
            // FR: Timer elapsed (masqué tant que le backend ne fournit pas la valeur)
            /*
             * EN: Elapsed-time pill, only visible on medium+ widths and when
             *     elapsedText is non-empty.
             * FR: Pill de temps écoulé, visible seulement à partir de la largeur
             *     medium et si elapsedText n'est pas vide.
             */
            Rectangle {
                visible: root.medium && root.elapsedText !== ""
                Layout.preferredWidth: runtimeLbl.implicitWidth + 16
                Layout.preferredHeight: 22
                radius:  11
                color:   Qt.rgba(1, 1, 1, 0.05)
                Label {
                    id: runtimeLbl
                    anchors.centerIn: parent
                    text:           root.elapsedText + " elapsed"
                    font.pixelSize: 10
                    font.family:    "Consolas"
                    color:          root.colorTxtSoft
                }
            }

            Item { Layout.fillWidth: true }

            // EN: Clear button
            // FR: Bouton Clear
            /*
             * EN: "Clear" is a styled Label with a MouseArea, not a Button; it
             *     only emits clearLogRequested().
             * FR: « Clear » est un Label stylé avec une MouseArea, pas un Button ;
             *     il émet seulement clearLogRequested().
             */
            Label {
                text:           "Clear"
                font.pixelSize: 11
                color:          root.colorTxtDim

                MouseArea {
                    anchors.fill: parent
                    cursorShape:  Qt.PointingHandCursor
                    onClicked:    root.clearLogRequested()
                    Accessible.role: Accessible.Button
                    Accessible.name: "Clear build log"
                    Accessible.onPressAction: root.clearLogRequested()
                }
            }
        }

        // ── EN: Log entries ────────────────────────────────────────
        // ── FR: Entrées de log ─────────────────────────────────────
        /*
         * EN: Rounded log viewport. The ListView scrolls to the end whenever the
         *     entry count changes (onCountChanged), so new lines stay visible.
         * FR: Zone de log arrondie. La ListView défile vers la fin à chaque
         *     changement du nombre d'entrées (onCountChanged), gardant les
         *     nouvelles lignes visibles.
         */
        Rectangle {
            Layout.fillWidth:  true
            Layout.fillHeight: true
            radius:       16
            color:        root.colorBg
            border.color: root.colorLine
            border.width: 1

            ListView {
                id: logView
                anchors.fill:    parent
                anchors.margins: 12
                clip: true
                model: root.logSource
                spacing: 6
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                onCountChanged: positionViewAtEnd()

                delegate: RowLayout {
                    id: logRow
                    /*
                     * EN: Required roles supplied by the log ListModel. Using
                     *     required properties makes the delegate fail loudly if
                     *     a role is missing and avoids costly lookups.
                     * FR: Rôles requis fournis par le ListModel de log.
                     *     L'utilisation de propriétés required fait échouer
                     *     clairement le délégué si un rôle manque et évite des
                     *     recherches coûteuses.
                     */
                    required property string timeString
                    required property string level
                    required property string message

                    width:   ListView.view.width
                    spacing: 10

                    // EN: Timestamp
                    // FR: Horodatage
                    Label {
                        text:           logRow.timeString
                        font.pixelSize: 11
                        font.family:    "Consolas"
                        color:          root.colorTxtHint
                        visible:        root.medium
                    }

                    // EN: Level badge
                    // FR: Badge niveau
                    /*
                     * EN: Level badge with per-level colors:
                     *       WARN → amber · SUCCESS → green · ERROR → red ·
                     *       INFO/other → neutral translucent white.
                     * FR: Badge de niveau avec couleurs par niveau :
                     *       WARN → ambre · SUCCESS → vert · ERROR → rouge ·
                     *       INFO/autre → blanc translucide neutre.
                     */
                    Rectangle {
                        Layout.preferredWidth: 64
                        Layout.preferredHeight: 20
                        radius: 10
                        color: logRow.level === "WARN"    ? root.colorAmberSoft
                             : logRow.level === "SUCCESS" ? root.colorGreenSoft
                             : logRow.level === "ERROR"   ? root.colorRedSoft
                             : Qt.rgba(1, 1, 1, 0.05)

                        Label {
                            anchors.centerIn: parent
                            text:           logRow.level
                            font.pixelSize: 9
                            font.bold:      true
                            font.family:    "Consolas"
                            color: logRow.level === "WARN"    ? root.colorAmber
                                 : logRow.level === "SUCCESS" ? root.colorGreen
                                 : logRow.level === "ERROR"   ? root.colorRed
                                 : root.colorTxtSoft
                        }
                    }

                    // EN: Message
                    // FR: Message
                    /*
                     * EN: Log text wraps anywhere (long paths/commands), takes the
                     *     remaining width, and is tinted for WARN/SUCCESS while
                     *     ERROR keeps the default text color.
                     * FR: Le texte du log se coupe n'importe où (chemins/commandes
                     *     longs), occupe la largeur restante et est teinté pour
                     *     WARN/SUCCESS tandis qu'ERROR garde la couleur de texte
                     *     par défaut.
                     */
                    Label {
                        text:           logRow.message
                        font.pixelSize: 11
                        font.family:    "Consolas"
                        wrapMode:       Text.WrapAnywhere
                        Layout.fillWidth: true
                        color: logRow.level === "WARN"    ? root.colorAmber
                             : logRow.level === "SUCCESS" ? root.colorGreen
                             : root.colorTxt
                    }
                }
            }
        }
    }
}
