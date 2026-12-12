import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    // ── EN: Signals ────────────────────────────────────────────────
    // ── FR: Signaux ────────────────────────────────────────────────
    signal clearLogRequested()

    // EN: Copy of the log. Reporting a failure means pasting the output
    //     somewhere; retyping it from a screenshot is not a workflow.
    // FR: Copie du journal. Signaler un echec suppose de coller la sortie
    //     quelque part ; la retaper depuis une capture n est pas un flux de
    //     travail.
    signal copyAllRequested()
    signal copyLineRequested(int row)

    // ── EN: Context properties ─────────────────────────────────────
    // ── FR: Props contexte ─────────────────────────────────────────
    // EN: A job is selected: the header names it and the dot stops blinking.
    // FR: Un job est sélectionné : l en-tête le nomme et la pastille cesse de clignoter.
    property bool   viewingJob:  false
    // EN: Layout breakpoints passed down by MainScreenForm.
    // FR: Points de rupture de mise en page transmis par MainScreenForm.
    property bool   wide:        false
    property bool   medium:      false
    // EN: Name shown in the header when a job is selected.
    // FR: Nom affiché dans l en-tête quand un job est sélectionné.
    property string jobName:     ""

    // EN: Log model, fed by MainScreenForm (logModel).
    // FR: sera passé depuis MainScreenForm
    property var logSource: null

    // EN: Compiler diagnostics extracted from the log (file, line, message).
    // FR: Diagnostics compilateur extraits du journal (fichier, ligne, message).
    property var diagnosticSource: null

    // EN: Active tab of the panel: full log or errors only.
    // FR: Onglet actif du panneau : journal complet ou erreurs seules.
    property bool showingErrors: false

    // EN: Real stopwatch for the current build (the remote used to show a fixed
    //     "00:01:23"). It restarts from zero on every new build.
    // FR: Chronomètre réel du build courant (le remote affichait auparavant une
    //     valeur fixe "00:01:23"). Il repart de zéro à chaque nouveau build.
    property int  elapsedSeconds: 0
    property bool buildWasRunning: false

    // EN: Formats a duration in seconds as HH:MM:SS.
    // FR: Formate une durée en secondes en HH:MM:SS.
    function formatElapsed(seconds) {
        var h = Math.floor(seconds / 3600)
        var m = Math.floor((seconds % 3600) / 60)
        var s = seconds % 60
        return (h < 10 ? "0" : "") + h + ":"
             + (m < 10 ? "0" : "") + m + ":"
             + (s < 10 ? "0" : "") + s
    }

    // ── EN: Colours ────────────────────────────────────────────────
    // ── FR: Couleurs ───────────────────────────────────────────────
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

    // ── EN: Style ──────────────────────────────────────────────────
    // ── FR: Style ──────────────────────────────────────────────────
    color: root.colorBgSoft

    // EN: One-second tick that drives the elapsed counter while a build runs.
    // FR: Tic d une seconde qui fait avancer le compteur tant qu un build tourne.
    Timer {
        id: elapsedTimer
        interval: 1000
        repeat: true
        running: (typeof buildQueue !== "undefined") && buildQueue
                 ? buildQueue.running : false
        onTriggered: root.elapsedSeconds++
    }

    // EN: A build starts: the stopwatch goes back to zero.
    // FR: Un build démarre : le chrono repart de zéro.
    Connections {
        target: (typeof buildQueue !== "undefined") ? buildQueue : null
        function onRunningChanged() {
            if (buildQueue.running && !root.buildWasRunning)
                root.elapsedSeconds = 0
            root.buildWasRunning = buildQueue.running
        }
    }

    Rectangle {
        anchors.top:   parent.top
        anchors.left:  parent.left
        anchors.right: parent.right
        height: 1
        color:  root.colorLine
    }

    ColumnLayout {
        anchors.fill:        parent
        anchors.leftMargin:  root.wide ? 28 : 18
        anchors.rightMargin: root.wide ? 28 : 18
        anchors.topMargin:    14
        anchors.bottomMargin: 14
        spacing: 12

        // ── EN: Header ─────────────────────────────────────────────────
        // ── FR: En-tête ────────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            // EN: Animated dot.
            // FR: Dot animé
            Rectangle {
                width: 8; height: 8; radius: 4
                color: root.viewingJob ? root.colorTxtDim : root.colorGreen

                SequentialAnimation on opacity {
                    running: !root.viewingJob
                    loops:   Animation.Infinite
                    NumberAnimation { to: 0.15; duration: 850 }
                    NumberAnimation { to: 1.0;  duration: 850 }
                }
            }

            // EN: Title.
            // FR: Titre.
            Label {
                text: root.viewingJob
                      ? ("Log  —  " + root.jobName)
                      : "Live build output"
                font.pixelSize: 14
                font.bold:      true
                color:          root.colorTxt
            }

            // EN: Real elapsed timer.
            // FR: Timer elapsed (réel)
            Rectangle {
                visible: root.medium && root.elapsedSeconds > 0
                width:   runtimeLbl.implicitWidth + 16
                height:  22
                radius:  11
                color:   Qt.rgba(1, 1, 1, 0.05)
                Label {
                    id: runtimeLbl
                    anchors.centerIn: parent
                    text: root.formatElapsed(root.elapsedSeconds) + " elapsed"
                    font.pixelSize: 10
                    font.family:    "Consolas"
                    color:          root.colorTxtSoft
                }
            }

            Item { Layout.fillWidth: true }

            // EN: Log / Errors toggle. Only shown when there is something to show:
            //     a permanently empty tab helps no one.
            // FR: Bascule Log / Errors. N apparait que s il y a quelque chose a
            //     montrer : un onglet vide en permanence n aide personne.
            Row {
                spacing: 6
                visible: root.diagnosticSource && root.diagnosticSource.count > 0

                Rectangle {
                    width:  52
                    height: 22
                    radius: 11
                    color: root.showingErrors ? "transparent" : Qt.rgba(1, 1, 1, 0.08)
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Log")
                        font.pixelSize: 10
                        color: root.showingErrors ? root.colorTxtDim : root.colorTxt
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showingErrors = false
                    }
                }

                Rectangle {
                    width:  Math.max(72, errLbl.implicitWidth + 20)
                    height: 22
                    radius: 11
                    color: root.showingErrors ? root.colorRedSoft : "transparent"
                    border.color: root.showingErrors ? root.colorRed : "transparent"
                    border.width: 1
                    Label {
                        id: errLbl
                        anchors.centerIn: parent
                        text: qsTr("Errors") + " " + (root.diagnosticSource
                                                      ? root.diagnosticSource.count : 0)
                        font.pixelSize: 10
                        color: root.showingErrors ? root.colorRed : root.colorTxtDim
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showingErrors = true
                    }
                }
            }

            // EN: Copy-all button.
            // FR: Bouton Copy all
            Label {
                text: qsTr("Copy all")
                font.pixelSize: 11
                color: copyHov.hovered ? root.colorTxt : root.colorTxtDim
                visible: root.logSource && root.logSource.count > 0

                Behavior on color { ColorAnimation { duration: 100 } }
                HoverHandler { id: copyHov }

                MouseArea {
                    anchors.fill: parent
                    cursorShape:  Qt.PointingHandCursor
                    onClicked:    root.copyAllRequested()
                }
            }

            // EN: Clear button (empties the C++ log model).
            // FR: Bouton Clear (vide le modèle de log C++).
            Label {
                text: qsTr("Clear")
                font.pixelSize: 11
                color:          root.colorTxtDim

                MouseArea {
                    anchors.fill: parent
                    cursorShape:  Qt.PointingHandCursor
                    onClicked:    root.clearLogRequested()
                }
            }
        }

        // ── EN: Log entries ────────────────────────────────────────────
        // ── FR: Entrées de log ─────────────────────────────────────────
        Rectangle {
            Layout.fillWidth:  true
            Layout.fillHeight: true
            radius:       16
            color:        root.colorBg
            border.color: root.colorLine
            border.width: 1

            // ── EN: Errors view ──────────────────────────────────────
            // EN: Diagnostics extracted by OutputParser: file, line and message, without
            //     the thousands of progress lines around them.
            // ── FR: Vue Errors ───────────────────────────────────────
            // FR: Les diagnostics extraits par OutputParser : fichier, ligne et
            //     message, sans les milliers de lignes de progression autour.
            ScrollView {
                id: errorScroll

                anchors.fill:    parent
                anchors.margins: 12
                clip: true
                visible: root.showingErrors

                Column {
                    // EN: Same reason as for the log: a width that depends on the ScrollView
                    //     content, which depends on it, ends up resolving to zero.
                    // FR: Meme raison que pour le journal : une largeur qui depend
                    //     du contenu du ScrollView qui depend d elle finit par se
                    //     resoudre a zero.
                    width:   errorScroll.availableWidth
                    spacing: 6

                    Repeater {
                        model: root.showingErrors ? root.diagnosticSource : null

                        delegate: Rectangle {
                            width:  parent.width
                            height: 46
                            radius: 10
                            color: diagHov.hovered ? Qt.rgba(1, 1, 1, 0.04)
                                                   : "transparent"

                            HoverHandler { id: diagHov }

                            Row {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 10

                                Rectangle {
                                    width: 6; height: 6; radius: 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: model.level === "ERROR" ? root.colorRed
                                                                   : root.colorAmber
                                }

                                Column {
                                    width: parent.width - 30
                                    spacing: 2

                                    Label {
                                        text: model.location
                                        font.pixelSize: 11
                                        font.family: "Courier New"
                                        font.bold: true
                                        color: model.level === "ERROR" ? root.colorRed
                                                                       : root.colorAmber
                                    }
                                    Label {
                                        width: parent.width
                                        text: model.message
                                        font.pixelSize: 12
                                        color: root.colorTxtSoft
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            // EN: Opens the folder of the offending file: the path reported by the
                            //     compiler may no longer exist (build on another machine), in which
                            //     case nothing happens.
                            // FR: Ouvre le dossier du fichier fautif : le chemin
                            //     rapporte par le compilateur peut ne plus exister
                            //     (build sur une autre machine), auquel cas rien
                            //     ne se passe.
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.diagnosticSource.revealFile(index)
                            }
                        }
                    }
                }
            }

            // ── EN: Log view ─────────────────────────────────────────
            // ── FR: Vue Log ──────────────────────────────────────────
            ScrollView {
                id: logScroll

                anchors.fill:    parent
                anchors.margins: 12
                clip: true
                visible: !root.showingErrors

                //! EN: True while the view is stuck to the last line.
                //!
                // EN: The log follows its end by default: a build writes thousands of lines
                //     and nobody wants to drag the bar every two seconds. As soon as the user
                //     scrolls up, the follow stops -- reading an error fifty lines above must
                //     not be interrupted by the next line.
                //! FR: Vrai tant que la vue est collee a la derniere ligne.
                //
                // FR: Le journal suit sa fin par defaut : un build ecrit des
                //     milliers de lignes et personne ne veut faire glisser la barre
                //     toutes les deux secondes. Des que l utilisateur remonte, le
                //     suivi s arrete -- lire une erreur cinquante lignes plus haut
                //     ne doit pas etre interrompu par la ligne suivante.
                property bool followTail: true

                //! EN: Sticks the view to the bottom of the content.
                //! FR: Colle la vue au bas du contenu.
                function tail() {
                    const flick = logScroll.contentItem
                    flick.contentY = Math.max(0, flick.contentHeight - flick.height)
                }

                Connections {
                    target: logScroll.contentItem
                    function onContentYChanged() {
                        const flick = logScroll.contentItem
                        // EN: A margin of a few pixels: arriving "almost" at the bottom counts as
                        //     being there, otherwise the follow stopped on a rounding.
                        // FR: Une marge de quelques pixels : arriver "presque" en
                        //     bas compte comme y etre, sinon le suivi se coupait
                        //     sur un arrondi.
                        logScroll.followTail =
                            flick.contentHeight <= flick.height
                            || flick.contentY >= flick.contentHeight - flick.height - 4
                    }
                }

                Column {
                    // EN: Definitely not `parent.width`: ScrollView derives its content size
                    //     from this Column while the Column would take its width from the
                    //     ScrollView content. The loop resolves by luck on first fill, but once
                    //     the column is emptied by "Clear" it falls back to zero -- and every
                    //     line arriving afterwards is laid out on zero pixels of width. The
                    //     lines are there, none is visible: that is exactly what the panel
                    //     displayed.
                    //
                    //     availableWidth is the viewport width minus padding: an input to the
                    //     layout, not its result.
                    // FR: Surtout pas `parent.width` : ScrollView deduit sa taille
                    //     de contenu de cette Column pendant que la Column tirerait
                    //     sa largeur du contenu du ScrollView. La boucle se resout
                    //     par chance au premier remplissage, mais une fois la
                    //     colonne videe par "Clear" elle retombe a zero -- et
                    //     chaque ligne qui arrive ensuite est mise en page sur zero
                    //     pixel de large. Les lignes sont bien la, aucune n est
                    //     visible : c est exactement ce qu affichait le panneau.
                    //
                    //     availableWidth est la largeur du viewport moins le
                    //     padding : une donnee d entree de la mise en page, pas son
                    //     resultat.
                    width:   logScroll.availableWidth
                    spacing: 8

                    // EN: The content grows with every line, and falls back to zero on "Clear".
                    //     In both cases the scroll position must be reviewed: after a clear it
                    //     stayed high, and the following lines fell outside the viewport -- the
                    //     log looked empty while it was filling up.
                    //
                    //     Qt.callLater lets the layout finish, without which contentHeight is
                    //     still the previous one.
                    // FR: Le contenu grandit a chaque ligne, et retombe a zero sur
                    //     "Clear". Dans les deux cas la position de defilement doit
                    //     etre revue : apres un effacement elle restait haute, et
                    //     les lignes suivantes tombaient hors du viewport -- le
                    //     journal paraissait vide alors qu il se remplissait.
                    //
                    //     Qt.callLater laisse la mise en page se terminer, faute de
                    //     quoi contentHeight est encore celle d avant.
                    onHeightChanged: if (logScroll.followTail) Qt.callLater(logScroll.tail)

                    Repeater {
                        id: logRepeater

                        model: root.showingErrors ? null : root.logSource

                        delegate: RowLayout {
                            id: logRow
                            width:   parent.width
                            spacing: 10

                            // EN: Right click on the line: copy that line, or the whole log.
                            //
                            //     TapHandler rather than MouseArea: a MouseArea is an Item, so a child
                            //     of RowLayout becomes a layout element. With anchors.fill it conflicted
                            //     with the layout, which squashed the line and made the whole log
                            //     invisible. A handler is not an Item, and a Menu is not either (it is a
                            //     Popup): neither is laid out.
                            // FR: Clic droit sur la ligne : copier celle-ci, ou
                            //     tout le journal.
                            //
                            //     TapHandler et non MouseArea : un MouseArea est un
                            //     Item, donc un enfant de RowLayout devient un
                            //     element du layout. Avec anchors.fill il entrait en
                            //     conflit avec le layout, ce qui ecrasait la ligne et
                            //     rendait tout le journal invisible. Un handler n est
                            //     pas un Item, un Menu non plus (c est un Popup) :
                            //     ni l un ni l autre n est mis en page.
                            TapHandler {
                                acceptedButtons: Qt.RightButton
                                onTapped: logLineMenu.popup()
                            }

                            Menu {
                                    id: logLineMenu

                                    background: Rectangle {
                                        implicitWidth: 180
                                        radius: 10
                                        color: root.colorBgSoft
                                        border.color: root.colorLine
                                        border.width: 1
                                    }

                                    MenuItem {
                                        text: qsTr("Copy this line")
                                        onTriggered: root.copyLineRequested(index)
                                        contentItem: Text {
                                            text: parent.text
                                            font.pixelSize: 12
                                            color: parent.highlighted ? root.colorTxt
                                                                      : root.colorTxtSoft
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        background: Rectangle {
                                            implicitHeight: 34
                                            radius: 6
                                            color: parent.highlighted ? Qt.rgba(1, 1, 1, 0.08)
                                                                      : "transparent"
                                        }
                                    }

                                    MenuItem {
                                        text: qsTr("Copy whole log")
                                        onTriggered: root.copyAllRequested()
                                        contentItem: Text {
                                            text: parent.text
                                            font.pixelSize: 12
                                            color: parent.highlighted ? root.colorTxt
                                                                      : root.colorTxtSoft
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        background: Rectangle {
                                            implicitHeight: 34
                                            radius: 6
                                            color: parent.highlighted ? Qt.rgba(1, 1, 1, 0.08)
                                                                      : "transparent"
                                        }
                                    }
                                }

                            // EN: Timestamp.
                            // FR: Horodatage.
                            Label {
                                text: model.timeString
                                font.pixelSize: 11
                                font.family:    "Courier New"
                                color:          root.colorTxtHint
                                visible:        root.medium
                            }

                            // EN: Level badge.
                            // FR: Badge de niveau.
                            Rectangle {
                                width:  64
                                height: 20
                                radius: 10
                                color: model.level === "WARN"    ? root.colorAmberSoft
                                     : model.level === "SUCCESS" ? root.colorGreenSoft
                                     : model.level === "ERROR"   ? root.colorRedSoft
                                     : Qt.rgba(1, 1, 1, 0.05)

                                Label {
                                    anchors.centerIn: parent
                                    text:           model.level
                                    font.pixelSize: 9
                                    font.bold:      true
                                    font.family:    "Courier New"
                                    color: model.level === "WARN"    ? root.colorAmber
                                         : model.level === "SUCCESS" ? root.colorGreen
                                         : model.level === "ERROR"   ? root.colorRed
                                         : root.colorTxtSoft
                                }
                            }

                            // Message
                            Label {
                                text:           model.message
                                font.pixelSize: 11
                                font.family:    "Courier New"
                                wrapMode:       Text.WrapAnywhere
                                Layout.fillWidth: true
                                color: model.level === "WARN"    ? root.colorAmber
                                     : model.level === "SUCCESS" ? root.colorGreen
                                     : root.colorTxt
                            }
                        }
                    }
                }
            }
        }
    }
}
