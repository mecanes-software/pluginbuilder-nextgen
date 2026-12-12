import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Dialogs
import "UI/Components/subcomponent/"

/*
 * EN: App.qml — application entry point. Declares the ApplicationWindow, the
 *     global dark palette, the entire menu bar (File / Queue / Data / Tools /
 *     Help), the MainScreen instance and every modal dialog (Unreal Engine,
 *     Settings, Export/Import, Import confirmation, Reset queue, About).
 * FR: App.qml — point d'entrée de l'application. Déclare l'ApplicationWindow,
 *     la palette sombre globale, toute la barre de menus (File / Queue / Data /
 *     Tools / Help), l'instance de MainScreen et toutes les boîtes de dialogue
 *     modales (Unreal Engine, Settings, Export/Import, confirmation d'import,
 *     Reset de la file, À propos).
 *
 * EN: This file only orchestrates UI chrome and dialogs; build/queue logic lives
 *     in the C++ BuildQueue exposed as the `buildQueue` context property.
 * FR: Ce fichier n'orchestre que l'habillage UI et les dialogues ; la logique de
 *     build/file vit dans le BuildQueue C++ exposé via la propriété de contexte
 *     `buildQueue`.
 */
ApplicationWindow {
    id: main

    // EN: Initial window geometry and the minimum size below which the layout
    //     would no longer be usable.
    // FR: Géométrie initiale de la fenêtre et taille minimale en dessous de
    //     laquelle la mise en page ne serait plus exploitable.
    width: 1280
    height: 860
    minimumWidth: 800
    minimumHeight: 700
    visible: true
    title: "Plugin Builder Next Gen"

    // EN: URL of the JSON file chosen in the import dialog, kept between the
    //     file picker and the replace-queue confirmation dialog.
    // FR: URL du fichier JSON choisi dans le dialogue d'import, conservée entre
    //     le sélecteur de fichier et la confirmation de remplacement de file.
    property url pendingImportUrl

    // EN: Force the Material style into dark mode so stock controls (menus,
    //     dialogs, buttons) match the custom palette below.
    // FR: Force le style Material en mode sombre pour que les contrôles natifs
    //     (menus, dialogues, boutons) correspondent à la palette ci-dessous.
    Material.theme: Material.Dark

    /*
     * EN: Design tokens shared by the whole application. Every color used by
     *     MainScreen/MainScreenForm is mirrored here so the menu bar and the
     *     dialogs stay visually consistent with the content area.
     * FR: Jetons de design partagés par toute l'application. Chaque couleur
     *     utilisée par MainScreen/MainScreenForm est dupliquée ici afin que la
     *     barre de menus et les dialogues restent cohérents avec la zone de
     *     contenu.
     */
    // ── EN: Palette (same as MainScreenForm_ui.qml Fusion) ────────
    // ── FR: Palette (identique au MainScreenForm_ui.qml Fusion) ───
    readonly property color bg:         "#0d1017"
    readonly property color bgSoft:     "#131820"
    readonly property color panel:      "#181f2b"
    readonly property color panelHi:    "#1e2636"
    readonly property color panelSoft:  "#232e40"
    readonly property color line:       "#2a3447"
    readonly property color lineSoft:   "#344055"
    readonly property color accent:     "#5aa9ff"
    readonly property color accentSoft: "#1b3450"
    readonly property color txt:        "#eef2fb"
    readonly property color txtSoft:    "#b3bdd0"
    readonly property color txtDim:     "#7f8aa1"
    readonly property color green:      "#39d08f"
    readonly property color greenSoft:  "#153728"
    readonly property color amber:      "#ffbe55"
    readonly property color amberSoft:  "#3a2a10"
    readonly property color red:        "#ff6d7a"
    readonly property color redSoft:    "#421921"

    /*
     * EN: Palette legend — bg/bgSoft: window and chrome backgrounds;
     *     panel/panelHi/panelSoft: stacked card elevations; line/lineSoft:
     *     borders; accent/accentSoft: primary actions and selections;
     *     txt/txtSoft/txtDim: three-level text hierarchy; green/amber/red
     *     (+ *Soft variants): success/warning/error statuses.
     * FR: Légende de la palette — bg/bgSoft : fonds fenêtre et chrome ;
     *     panel/panelHi/panelSoft : élévations des cartes ; line/lineSoft :
     *     bordures ; accent/accentSoft : actions primaires et sélections ;
     *     txt/txtSoft/txtDim : hiérarchie de texte à trois niveaux ;
     *     green/amber/red (+ variantes *Soft) : statuts succès/alerte/erreur.
     */

    // ── EN: Menu bar ──────────────────────────────────────────────
    // ── FR: Barre de menus ────────────────────────────────────────
    /*
     * EN: Native ApplicationWindow menu bar, fully restyled to match the dark
     *     theme. Menus are declared in visual order: File, Queue, Data, Tools,
     *     Help / Infos.
     * FR: Barre de menus native de l'ApplicationWindow, entièrement restylée
     *     pour correspondre au thème sombre. Les menus sont déclarés dans
     *     l'ordre visuel : File, Queue, Data, Tools, Help / Infos.
     */
    menuBar: MenuBar {

        /*
         * EN: Bar background: soft panel color plus a one-pixel bottom rule that
         *     separates the menu bar from the window content.
         * FR: Fond de la barre : couleur de panneau douce plus un filet d'un
         *     pixel en bas qui sépare la barre du contenu de la fenêtre.
         */
        // EN: Background of the whole bar
        // FR: Fond de la barre entière
        background: Rectangle {
            color: main.bgSoft
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left:   parent.left
                anchors.right:  parent.right
                height: 1
                color: main.line
            }
        }

        /*
         * EN: Custom delegate for each top-level menu entry. Text and background
         *     react to hover/highlight state, and an accent underline appears
         *     while the menu is open.
         * FR: Délégué personnalisé pour chaque entrée de premier niveau. Le
         *     texte et le fond réagissent au survol/à l'ouverture, et un
         *     soulignement accent apparaît quand le menu est ouvert.
         */
        // EN: Style of each menu button in the bar
        // FR: Style du bouton de chaque menu dans la barre
        delegate: MenuBarItem {
            id: mbi

            /*
             * EN: Menu title label. Color priority: highlighted (menu open) >
             *     hovered > idle, with a short animated fade between states.
             * FR: Libellé du menu. Priorité des couleurs : ouvert (menu actif) >
             *     survolé > repos, avec un court fondu animé entre les états.
             */
            contentItem: Text {
                text:                  mbi.text
                font.pixelSize:        13
                font.bold:             mbi.highlighted
                color:                 mbi.highlighted ? main.txt
                                     : mbi.hovered    ? main.txtSoft
                                     :                  main.txtDim
                horizontalAlignment:   Text.AlignHCenter
                verticalAlignment:     Text.AlignVCenter

                Behavior on color { ColorAnimation { duration: 120 } }
            }

            background: Rectangle {
                /*
                 * EN: Rounded hover/open plate behind the menu title, plus the
                 *     2 px accent underline shown only when the menu is open.
                 * FR: Plaque arrondie derrière le titre du menu, plus le
                 *     soulignement accent de 2 px visible uniquement à
                 *     l'ouverture.
                 */
                implicitHeight: 40
                radius: 6
                color: mbi.highlighted ? main.accentSoft
                     : mbi.hovered     ? main.panelHi
                     :                   "transparent"

                Behavior on color { ColorAnimation { duration: 120 } }

                // EN: Accent underline while the menu is open
                // FR: Underline accent quand le menu est ouvert
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left:   parent.left
                    anchors.right:  parent.right
                    anchors.leftMargin:  6
                    anchors.rightMargin: 6
                    height: 2
                    radius: 1
                    color:   main.accent
                    opacity: mbi.highlighted ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }
            }

            // EN: Internal padding of the button
            // FR: Padding interne du bouton
            // EN: Horizontal padding around the menu title.
            // FR: Marge horizontale autour du titre du menu.
            leftPadding:  14
            rightPadding: 14
        }

        // ── EN: FILE ──────────────────────────────────────────────
        // ── FR: FICHIER ───────────────────────────────────────────
        /*
         * EN: File menu — create a new job or quit the application. Each item
         *     reuses the same custom pattern: a Text contentItem whose color
         *     reacts to highlight and a rounded Rectangle background; the
         *     pattern is not repeated in comments for every item below.
         * FR: Menu File — créer un job ou quitter l'application. Chaque entrée
         *     réutilise le même motif : un Text dont la couleur réagit à la
         *     surbrillance et un fond Rectangle arrondi ; ce motif n'est pas
         *     recommenté pour chaque entrée ci-dessous.
         */
        Menu {
            title: "File"

            /*
             * EN: Dropdown panel: fixed width, rounded corners and a one-pixel
             *     border matching the application lines.
             * FR: Panneau déroulant : largeur fixe, coins arrondis et bordure
             *     d'un pixel assortie aux lignes de l'application.
             */
            background: Rectangle {
                implicitWidth:  200
                radius:         10
                color:          main.panel
                border.color:   main.line
                border.width:   1
            }

            MenuItem {
                // EN: Ask MainScreen to reset the form and deselect the current
                //     job (File → New Job).
                // FR: Demande à MainScreen de réinitialiser le formulaire et de
                //     désélectionner le job courant (File → New Job).
                text: "New Job"
                icon.name: "document-new"
                onTriggered: mainScreen.newJobRequested()

                contentItem: Text {
                    text:             parent.text
                    font.pixelSize:   13
                    color:            parent.highlighted ? main.txt : main.txtSoft
                    leftPadding:      parent.indicator ? parent.indicator.width : 0
                    verticalAlignment: Text.AlignVCenter
                    Behavior on color { ColorAnimation { duration: 80 } }
                }

                background: Rectangle {
                    implicitHeight: 40
                    radius:  6
                    color:   parent.highlighted ? main.panelHi : "transparent"
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            // EN: Visual separator before Clear
            // FR: Séparateur visuel avant Clear
            /*
             * EN: Separator between "New Job" and the system "Exit" entry.
             * FR: Séparateur entre « New Job » et l'entrée système « Exit ».
             */
            MenuSeparator {
                contentItem: Rectangle {
                    implicitHeight: 1
                    color: main.line
                }
            }


            MenuItem {
                text: "Exit"
                icon.name: "application-exit"
                // EN: Terminate the Qt event loop immediately; pending builds
                //     are handled by the backend, not by this window.
                // FR: Termine immédiatement la boucle d'événements Qt ; les
                //     builds en cours relèvent du backend, pas de cette fenêtre.
                onTriggered: {
                    Qt.quit()
                }

                contentItem: Text {
                    text:             parent.text
                    font.pixelSize:   13
                    color:            parent.highlighted ? main.txt : main.txtSoft
                    leftPadding:      parent.indicator ? parent.indicator.width : 0
                    verticalAlignment: Text.AlignVCenter
                    Behavior on color { ColorAnimation { duration: 80 } }
                }

                background: Rectangle {
                    implicitHeight: 40
                    radius:  6
                    color:   parent.highlighted ? main.panelHi : "transparent"
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }


        }

        // ── EN: QUEUE ─────────────────────────────────────────────
        // ── FR: FILE D'ATTENTE ────────────────────────────────────
        /*
         * EN: Queue menu — add a job, start/pause/resume the queue, cancel the
         *     running build or clear every job. All actions delegate to the C++
         *     `buildQueue` object.
         * FR: Menu Queue — ajouter un job, démarrer/mettre en pause/reprendre
         *     la file, annuler le build en cours ou vider la file. Toutes les
         *     actions délèguent à l'objet C++ `buildQueue`.
         */
        Menu {
            title: "Queue"

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Add"
                icon.name: "list-add"
                // EN: Same effect as File → New Job: reset the editor for a
                //     brand-new job.
                // FR: Même effet que File → New Job : réinitialise l'éditeur
                //     pour un nouveau job.
                onTriggered: mainScreen.newJobRequested()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                /*
                 * EN: "Start" launches the sequential processing of every
                 *     queued job (the backend decides concurrency).
                 * FR: « Start » lance le traitement séquentiel de tous les
                 *     jobs en file (le backend décide de la concurrence).
                 */
                text: "Start"
                onTriggered: buildQueue.startQueue()
                icon.name: "media-playback-start"
                contentItem: Text {
                    text: parent.text;
                    font.pixelSize: 13;
                    color: parent.highlighted ? main.txt : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } }

                }
                background: Rectangle {
                    implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            MenuItem {
                /*
                 * EN: Single toggle entry: label and icon flip according to
                 *     `buildQueue.paused`; the handler resumes or pauses the
                 *     queue accordingly.
                 * FR: Entrée à bascule unique : le libellé et l'icône changent
                 *     selon `buildQueue.paused` ; le handler reprend ou met en
                 *     pause la file en conséquence.
                 */
                text: buildQueue.paused ? "Resume" : "Pause"
                onTriggered: buildQueue.paused ? buildQueue.resumeQueue()
                                               : buildQueue.pauseQueue()
                icon.name: buildQueue.paused ? "media-playback-start"
                                             : "media-playback-pause"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle {
                    implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }

            MenuItem {
                /*
                 * EN: Destructive action styled in red: aborts the build that
                 *     is currently running (queued jobs are preserved).
                 * FR: Action destructive en rouge : interrompt le build en
                 *     cours (les jobs en file sont conservés).
                 */
                text: "Cancel Running"
                onTriggered: buildQueue.cancelRunning()
                icon.name: "media-playback-stop"
                contentItem: Text {
                    text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.red : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.redSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            // EN: Visual separator before Clear
            // FR: Séparateur visuel avant Clear
            /*
             * EN: Separates the running-state actions from the destructive
             *     "Clear" entry.
             * FR: Sépare les actions sur l'état d'exécution de l'entrée
             *     destructive « Clear ».
             */
            MenuSeparator {
                contentItem: Rectangle {
                    implicitHeight: 1
                    color: main.line
                }
            }

            MenuItem {
                /*
                 * EN: Removes every job from the queue without confirmation
                 *     (Data → Reset offers the confirming variant).
                 * FR: Retire tous les jobs de la file sans confirmation
                 *     (Data → Reset propose la variante avec confirmation).
                 */
                text: "Clear"
                onTriggered: buildQueue.clearAll()
                icon.name: "edit-clear"
                contentItem: Text {
                    text: parent.text;
                    font.pixelSize: 13;
                    color: parent.highlighted ? main.txt : main.txtSoft;
                    leftPadding: parent.indicator ? parent.indicator.width : 0;
                    verticalAlignment: Text.AlignVCenter;
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
                background: Rectangle {

                    implicitHeight: 40; radius: 6;
                    color: parent.highlighted ? main.panelHi : "transparent";
                    Behavior on color { ColorAnimation { duration: 80 } }
                }
            }
        }

        // ── EN: DATA ──────────────────────────────────────────────
        // ── FR: DONNÉES ───────────────────────────────────────────
        /*
         * EN: Data menu — JSON export/import of the queue and a guarded reset.
         * FR: Menu Data — export/import JSON de la file et reset protégé.
         */
        Menu {
            title: "Data"

            background: Rectangle {
                implicitWidth: 200
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Export"
                // EN: Open the system save dialog; the actual serialization is
                //     done by buildQueue.exportJobs() once a path is accepted.
                // FR: Ouvre le dialogue d'enregistrement système ; la
                //     sérialisation est faite par buildQueue.exportJobs() une
                //     fois le chemin accepté.
                onTriggered: exportDialog.open()
                icon.name: "document-save"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Import"
                // EN: Pick a JSON file first; the import is only applied after
                //     the user confirms the queue replacement dialog.
                // FR: Choisir d'abord un fichier JSON ; l'import n'est appliqué
                //     qu'après confirmation du remplacement de file.
                onTriggered: importDialog.open()
                icon.name: "document-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: "Reset"
                icon.name: "view-refresh"
                // EN: Destructive red entry opening the confirmation dialog
                //     before emptying the queue.
                // FR: Entrée destructive rouge ouvrant le dialogue de
                //     confirmation avant de vider la file.
                onTriggered: resetDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.red : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.redSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── EN: TOOLS ─────────────────────────────────────────────
        // ── FR: OUTILS ────────────────────────────────────────────
        /*
         * EN: Tools menu — open the logs folder, manage Unreal Engine
         *     installations and application-wide settings.
         * FR: Menu Tools — ouvrir le dossier des logs, gérer les installations
         *     Unreal Engine et les réglages globaux de l'application.
         */
        Menu {
            title: "Tools"

            background: Rectangle {
                implicitWidth: 210
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Open Logs Folder"
                // EN: Ask the backend to reveal the per-build log directory in
                //     the OS file explorer.
                // FR: Demande au backend d'ouvrir le dossier des logs de build
                //     dans l'explorateur de fichiers du système.
                onTriggered: buildQueue.openLogsFolder()
                icon.name: "folder-open"
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Unreal Engine"
                icon.name: "applications-games"
                // EN: Opens the dialog listing every configured UE version and
                //     its UBT path (add via Auto complete / Browse, remove).
                // FR: Ouvre le dialogue listant chaque version UE configurée et
                //     son chemin UBT (ajout via Auto complete / Browse,
                //     suppression).
                onTriggered: unrealEngineDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Settings"
                icon.name: "document-properties"
                // EN: Opens the Settings dialog (output folder, logs, reset).
                // FR: Ouvre le dialogue Settings (dossier de sortie, logs,
                //     réinitialisation).
                onTriggered: settingsDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }

        // ── EN: HELP / INFOS ──────────────────────────────────────
        // ── FR: AIDE / INFOS ──────────────────────────────────────
        /*
         * EN: Help menu. Documentation, Report Issue and Check Update are
         *     placeholders (enabled: false); only "About Us" is wired.
         * FR: Menu Help. Documentation, Report Issue et Check Update sont des
         *     placeholders (enabled: false) ; seul « About Us » est câblé.
         */
        Menu {
            title: "Help / Infos"

            background: Rectangle {
                implicitWidth: 220
                radius:        10
                color:         main.panel
                border.color:  main.line
                border.width:  1
            }

            MenuItem {
                text: "Documentation"
                icon.name: "address-book-new"
                enabled: false
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "Report Issue"
                icon.name: "dialog-warning"
                enabled: false
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuSeparator {
                contentItem: Rectangle { implicitHeight: 1; color: main.line }
            }

            MenuItem {
                text: "Check Update"
                icon.name: "system-software-update"
                enabled: false
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.accent : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.accentSoft : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }

            MenuItem {
                text: "About Us"
                icon.name: "help-about"
                // EN: Opens the small About dialog (version + one-line pitch).
                // FR: Ouvre le dialogue À propos (version + description courte).
                onTriggered: aboutDialog.open()
                contentItem: Text { text: parent.text; font.pixelSize: 13; color: parent.highlighted ? main.txt : main.txtSoft; leftPadding: parent.indicator ? parent.indicator.width : 0; verticalAlignment: Text.AlignVCenter; Behavior on color { ColorAnimation { duration: 80 } } }
                background: Rectangle { implicitHeight: 40; radius: 6; color: parent.highlighted ? main.panelHi : "transparent"; Behavior on color { ColorAnimation { duration: 80 } } }
            }
        }
    }

    // ── EN: Window background ─────────────────────────────────────
    // ── FR: Fond de la fenêtre ────────────────────────────────────
    /*
     * EN: Full-window background rectangle painted behind every child; the
     *     MainScreen itself is transparent and draws its own cards.
     * FR: Rectangle de fond couvrant toute la fenêtre, peint derrière chaque
     *     enfant ; MainScreen est transparent et dessine ses propres cartes.
     */
    Rectangle {
        anchors.fill: parent
        color: main.bg
    }

    MainScreen {
        id: mainScreen
        anchors.fill: parent
    }

    /*
     * EN: Shared look for every modal dialog below: dark rounded panel, subtle
     *     border, semi-transparent black overlay (#aa000000, ~67%) dimming the main
 *     window.
     * FR: Apparence commune à tous les dialogues modaux ci-dessous : panneau
     *     sombre arrondi, bordure discrète, voile noir semi-transparent (#aa000000, ~67 %) assombrissant la
     *     fenêtre principale.
     */

    // ── EN: Unreal Engine dialog ───────────────────────────────
    // ── FR: Dialogue Unreal Engine ─────────────────────────────
    /*
     * EN: Manages the list of configured Unreal Engine installations. Each row
     *     shows the version and its UBT (UnrealBuildTool) path; Auto complete
     *     probes the machine and registers every detected engine.
     * FR: Gère la liste des installations Unreal Engine configurées. Chaque
     *     ligne affiche la version et son chemin UBT (UnrealBuildTool) ; Auto
     *     complete sonde la machine et enregistre chaque moteur détecté.
     */
    Dialog {
        id: unrealEngineDialog
        width: 640
        /*
         * EN: Height grows with the number of configured engines (64 px per
         *     row) and is clamped between 280 and 620 px.
         * FR: La hauteur suit le nombre de moteurs configurés (64 px par
         *     ligne), bornée entre 280 et 620 px.
         */
        height: Math.min(620, Math.max(280, 180 + settingsManager.configuredVersions.length * 64))
        // EN: Centered manually over the parent window.
        // FR: Centrage manuel au-dessus de la fenêtre parente.
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)
        modal: true
        padding: 20
        // EN: True while the simulated detection (2 s timer) is running;
        //     disables the Auto complete button and shows a BusyIndicator.
        // FR: Vrai pendant la détection simulée (timer de 2 s) ; désactive le
        //     bouton Auto complete et affiche un BusyIndicator.
        property bool autoCompleting: false

        // EN: Reset the status line each time the dialog is opened.
        // FR: Réinitialise la ligne de statut à chaque ouverture.
        onOpened: {
            unrealStatus.text = ""
            unrealStatus.color = main.txtDim
        }

        /*
         * EN: Semi-transparent overlay behind the modal dialog.
         * FR: Voile semi-transparent derrière le dialogue modal.
         */
        Overlay.modal: Rectangle {
            color: "#aa000000"
        }

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        /*
         * EN: Custom header: title + subtitle stacked on the left, with a
         *     one-pixel bottom separator.
         * FR: En-tête personnalisé : titre + sous-titre empilés à gauche, avec
         *     un séparateur d'un pixel en bas.
         */
        header: Rectangle {
            height: 64
            color: "transparent"

            Column {
                anchors.left: parent.left
                anchors.leftMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Label {
                    text: "Unreal Engine"
                    font.pixelSize: 16
                    font.bold: true
                    color: main.txt
                }
                Label {
                    text: "Configured Unreal Engine installations"
                    font.pixelSize: 11
                    color: main.txtDim
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: main.line
            }
        }

        contentItem: ColumnLayout {
            spacing: 10

            /*
             * EN: Section label (uppercase, letter-spaced) above the engine
             *     list.
             * FR: Libellé de section (majuscules, espacement de lettres)
             *     au-dessus de la liste des moteurs.
             */
            Label {
                text: "CONFIGURED VERSIONS"
                font.pixelSize: 11
                font.bold: true
                color: main.txtDim
                font.letterSpacing: 0.9
            }

            Label {
                // EN: Empty-state hint shown only when no engine is configured.
                // FR: Aide d'état vide affichée uniquement si aucun moteur
                //     n'est configuré.
                visible: settingsManager.configuredVersions.length === 0
                text: "No Unreal Engine configured. Click Auto complete to detect installed versions."
                font.pixelSize: 12
                color: main.txtDim
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            /*
             * EN: Scrollable list of configured engines. Its height follows the
             *     row count (capped at 320 px) and it is hidden entirely when
             *     the list is empty.
             * FR: Liste défilante des moteurs configurés. Sa hauteur suit le
             *     nombre de lignes (plafonnée à 320 px) et elle est masquée
             *     quand la liste est vide.
             */
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(320, settingsManager.configuredVersions.length * 64)
                visible: settingsManager.configuredVersions.length > 0
                clip: true

                ColumnLayout {
                    width: parent.width
                    spacing: 0

                    /*
                     * EN: One row per configured engine version, rendered with
                     *     the reusable SettingsUbtRow component.
                     * FR: Une ligne par version de moteur configurée, rendue
                     *     avec le composant réutilisable SettingsUbtRow.
                     */
                    Repeater {
                        model: settingsManager.configuredVersions

                        delegate: SettingsUbtRow {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54
                            label: "UE " + modelData
                            showSeparator: false
                            showDelete: true

                            /*
                             * EN: Dummy `rev` property bound to the manager
                             *     revision counter: it forces pathText to be
                             *     re-evaluated whenever the configuration
                             *     changes, even if modelData is unchanged.
                             * FR: Propriété `rev` factice liée au compteur de
                             *     révision du manager : elle force la
                             *     réévaluation de pathText à chaque changement
                             *     de configuration, même si modelData ne change
                             *     pas.
                             */
                            property int rev: settingsManager.revision
                            pathText: rev >= 0
                                      ? settingsManager.ubtPathForVersion(modelData)
                                      : ""

                            // EN: Browse opens a file picker in the manager;
                            //     Delete removes this engine from settings.
                            // FR: Browse ouvre un sélecteur de fichier dans le
                            //     manager ; Delete retire ce moteur des réglages.
                            onBrowseClicked: settingsManager.browseUbtPath(modelData)
                            onDeleteClicked: settingsManager.removeUbtPath(modelData)
                        }
                    }
                }
            }

            Label {
                id: unrealStatus
                // EN: Status/feedback line under the list: detection result,
                //     "all paths already configured", or save confirmation.
                // FR: Ligne de statut sous la liste : résultat de détection,
                //     « chemins déjà configurés » ou confirmation de sauvegarde.
                text: "Click Auto complete to detect installed Unreal Engine versions."
                font.pixelSize: 11
                color: main.txtDim
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        /*
         * EN: Footer row: Auto complete (with its busy indicator) on the left,
         *     Save and Close on the right.
         * FR: Rangée de pied de dialogue : Auto complete (avec son indicateur
         *     d'activité) à gauche, Save et Close à droite.
         */
        footer: Item {
            implicitHeight: 64

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                Button {
                    id: autoCompleteButton
                    // EN: Label flips to "Detecting…" during the simulated scan
                    //     and the button is disabled to prevent re-entry.
                    // FR: Le libellé passe à « Detecting… » pendant le scan
                    //     simulé et le bouton est désactivé pour éviter les
                    //     clics répétés.
                    text: unrealEngineDialog.autoCompleting ? "Detecting…"
                                                            : "Auto complete"
                    enabled: !unrealEngineDialog.autoCompleting
                    onClicked: {
                        /*
                         * EN: Synchronous detection is wrapped in a 2 s timer so
                         *     the UI has time to show the busy state. Results
                         *     (engine count and newly added paths) are stored on
                         *     the timer, which then reports them on timeout.
                         * FR: La détection synchrone est enveloppée dans un
                         *     timer de 2 s pour laisser à l'UI le temps
                         *     d'afficher l'état occupé. Les résultats (nombre de
                         *     moteurs et chemins ajoutés) sont stockés sur le
                         *     timer, qui les restitue à l'expiration.
                         */
                        unrealEngineDialog.autoCompleting = true
                        unrealStatus.text = "Detecting Unreal Engine installations…"
                        unrealStatus.color = main.txtDim

                        autoCompleteTimer.detected = settingsManager.detectedEngines().length
                        autoCompleteTimer.added = settingsManager.autoCompleteUbtPaths()
                        autoCompleteTimer.restart()
                    }
                }

                // EN: Spinner shown while autoCompleting is true.
                // FR: Indicateur animé visible tant que autoCompleting est vrai.
                BusyIndicator {
                    visible: unrealEngineDialog.autoCompleting
                    running: unrealEngineDialog.autoCompleting
                    Layout.preferredWidth: 26
                    Layout.preferredHeight: 26
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "Save"
                    // EN: Persist settings to disk and confirm in green.
                    // FR: Persiste les réglages sur disque et confirme en vert.
                    onClicked: {
                        settingsManager.save()
                        unrealStatus.text = "Configuration saved."
                        unrealStatus.color = main.green
                    }
                }

                Button {
                    text: "Close"
                    onClicked: unrealEngineDialog.close()
                }
            }

            /*
             * EN: One-shot 2 s timer that ends the fake "detection" phase and
             *     composes the result message:
             *       - 0 detected  -> red "nothing found";
             *       - 0 added     -> green, everything already configured;
             *       - otherwise   -> green, X detected / Y configured.
             * FR: Timer one-shot de 2 s qui termine la phase de « détection »
             *     simulée et compose le message de résultat :
             *       - 0 détecté   -> rouge « rien trouvé » ;
             *       - 0 ajouté    -> vert, tout est déjà configuré ;
             *       - sinon       -> vert, X détectés / Y configurés.
             */
            Timer {
                id: autoCompleteTimer
                interval: 2000
                repeat: false
                // EN: Results captured when the button is clicked.
                // FR: Résultats capturés au clic sur le bouton.
                property int detected: 0
                property int added: 0

                onTriggered: {
                    unrealEngineDialog.autoCompleting = false

                    if (autoCompleteTimer.detected === 0) {
                        unrealStatus.text = "No Unreal Engine installation detected."
                        unrealStatus.color = main.red
                    } else if (autoCompleteTimer.added === 0) {
                        unrealStatus.text = autoCompleteTimer.detected
                                          + " engine(s) detected; all paths are already configured."
                        unrealStatus.color = main.green
                    } else {
                        unrealStatus.text = autoCompleteTimer.detected
                                          + " engine(s) detected, "
                                          + autoCompleteTimer.added
                                          + " path(s) configured."
                        unrealStatus.color = main.green
                    }
                }
            }
        }
    }

    // ── EN: Settings dialog ────────────────────────────────────
    // ── FR: Dialogue Settings ──────────────────────────────────
    /*
     * EN: Global settings dialog: read-only summary of the Unreal Engine paths
     *     location, the default output (distribution) folder, a shortcut to the
     *     logs folder, and a full settings reset button.
     * FR: Dialogue de réglages globaux : rappel de l'emplacement des chemins
     *     Unreal Engine, dossier de sortie (distribution) par défaut,
     *     raccourci vers les logs et bouton de réinitialisation complète.
     */
    Dialog {
            id: settingsDialog
            width: 560
            height: 380
            x: Math.round((parent.width  - width)  / 2)
            y: Math.round((parent.height - height) / 2)
            modal: true
            padding: 20

            Overlay.modal: Rectangle {
                color: "#aa000000"
            }

            background: Rectangle {
                radius: 16
                color: main.panel
                border.color: main.line
                border.width: 1
            }

            header: Rectangle {
                height: 56
                color: "transparent"
                // EN: Dialog title plus a bottom rule.
                // FR: Titre du dialogue plus un filet en bas.
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 24
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Settings"
                    font.pixelSize: 16
                    font.bold: true
                    color: main.txt
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: main.line
                }
            }

            contentItem: ColumnLayout {
                spacing: 12

                // EN: Section heading in the same uppercase style as the rest
                //     of the app.
                // FR: Titre de section dans le même style majuscules que le
                //     reste de l'application.
                Label {
                    text: "GENERAL"
                    font.pixelSize: 11
                    font.bold: true
                    color: main.txtDim
                    font.letterSpacing: 0.9
                }

                Label {
                    // EN: Informational note: engine paths are edited elsewhere
                    //     (Tools → Unreal Engine), not in this dialog.
                    // FR: Note informative : les chemins des moteurs se règlent
                    //     ailleurs (Tools → Unreal Engine), pas dans ce dialogue.
                    text: "Unreal Engine paths are configured from Tools → Unreal Engine."
                    font.pixelSize: 12
                    color: main.txtDim
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                SettingsUbtRow {
                    /*
                     * EN: Reused row component to display and browse the default
                     *     distribution folder ("Output"). Browse is delegated to
                     *     settingsManager; the path is read from the manager.
                     * FR: Composant de ligne réutilisé pour afficher et choisir
                     *     le dossier de distribution par défaut (« Output »).
                     *     Le parcours est délégué à settingsManager ; le chemin
                     *     est lu depuis le manager.
                     */
                    Layout.fillWidth: true
                    Layout.preferredHeight: 54
                    label: "Output"
                    pathText: settingsManager.defaultDistPath
                    onBrowseClicked: settingsManager.browseDefaultDistPath()
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Button {
                        text: "Open logs folder"
                        // EN: Same backend action as Tools → Open Logs Folder.
                        // FR: Même action backend que Tools → Open Logs Folder.
                        onClicked: buildQueue.openLogsFolder()
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        text: "Reset settings"
                        // EN: Wipes persisted settings immediately (no confirm
                        //     dialog) and shows an inline success message.
                        // FR: Efface immédiatement les réglages persistés (sans
                        //     confirmation) et affiche un message de succès.
                        onClicked: {
                            settingsManager.reset()
                            settingsStatus.text = "Settings reset."
                        }
                    }
                }

                Label {
                    id: settingsStatus
                    // EN: Inline feedback for the reset action (green by
                    //     default, empty until used).
                    // FR: Retour inline de l'action de réinitialisation (vert
                    //     par défaut, vide tant qu'inutilisé).
                    text: ""
                    font.pixelSize: 11
                    color: main.green
                }

                Item { Layout.fillHeight: true }

                Label {
                    // EN: Footer-ish version string built from the Qt
                    //     application version.
                    // FR: Chaîne de version en bas du contenu, construite depuis
                    //     la version de l'application Qt.
                    text: "Plugin Builder Next Gen — version " + Qt.application.version
                    font.pixelSize: 11
                    color: main.txtDim
                }
            }

            footer: Rectangle {
                height: 64
                color: "transparent"
                // EN: Top rule separating the content from the action row.
                // FR: Filet supérieur séparant le contenu de la rangée
                //     d'actions.
                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: main.line
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        /*
                         * EN: "Cancel" discards live edits by reloading the
                         *     persisted settings, then closes the dialog.
                         * FR: « Cancel » annule les modifications en cours en
                         *     rechargeant les réglages persistés, puis ferme le
                         *     dialogue.
                         */
                        Layout.preferredWidth: 90
                        Layout.preferredHeight: 36
                        radius: 10
                        color: main.panelHi
                        border.color: main.lineSoft
                        border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: "Cancel"
                            font.pixelSize: 13
                            color: main.txtSoft
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                settingsManager.load()
                                settingsDialog.close()
                            }
                        }
                    }
                    Rectangle {
                        /*
                         * EN: "Save" persists the settings through the manager
                         *     and closes the dialog. The button is custom-drawn
                         *     (Rectangle + MouseArea) instead of a QQC Button.
                         * FR: « Save » persiste les réglages via le manager et
                         *     ferme le dialogue. Le bouton est dessiné à la main
                         *     (Rectangle + MouseArea) au lieu d'un Button QQC.
                         */
                        Layout.preferredWidth: 90
                        Layout.preferredHeight: 36
                        radius: 10
                        color: main.accent
                        Label {
                            anchors.centerIn: parent
                            text: "Save"
                            font.pixelSize: 13
                            font.bold: true
                            color: "white"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                settingsManager.save()
                                settingsDialog.close()
                            }
                        }
                    }
                }
            }
        }


    // ── EN: Export / Import dialogs ────────────────────────────────
    // ── FR: Dialogues Export / Import ──────────────────────────────
    /*
     * EN: Export file picker. SaveFile mode + default "json" suffix; on accept
     *     the selected URL is converted to a local path and handed to the
     *     backend serializer.
     * FR: Sélecteur d'export. Mode SaveFile + suffixe « json » par défaut ; à
     *     l'acceptation, l'URL choisie est convertie en chemin local et passée
     *     au sérialiseur backend.
     */
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: ["JSON files (*.json)"]
        onAccepted: buildQueue.exportJobs(buildQueue.urlToLocalFile(selectedFile))
    }

    /*
     * EN: Import file picker. Only stores the chosen URL and opens the
     *     confirmation dialog; nothing is imported until the user confirms.
     * FR: Sélecteur d'import. Stocke seulement l'URL choisie et ouvre le
     *     dialogue de confirmation ; rien n'est importé avant validation.
     */
    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON files (*.json)"]
        onAccepted: {
            main.pendingImportUrl = selectedFile
            importConfirmDialog.open()
        }
    }

    // ── EN: Import confirmation (replaces the current queue) ──────
    // ── FR: Confirmation d'import (remplace la file courante) ─────
    /*
     * EN: Safety confirmation shown after picking an import file, because
     *     importing replaces the whole current queue.
     * FR: Confirmation de sécurité affichée après le choix d'un fichier, car
     *     l'import remplace toute la file courante.
     */
    Dialog {
        id: importConfirmDialog
        width: 440
        height: 200
        modal: true
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)

        Overlay.modal: Rectangle {
            color: "#aa000000"
        }

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        contentItem: Label {
            // EN: Warning copy explaining the destructive effect of importing.
            // FR: Texte d'avertissement expliquant l'effet destructif de
            //     l'import.
            text: "Importing this file will replace the current queue. Continue?"
            font.pixelSize: 13
            color: main.txtSoft
            wrapMode: Text.WordWrap
            leftPadding: 24
            rightPadding: 24
            topPadding: 20
        }

        footer: Item {
            implicitHeight: 64
            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12
                Item { Layout.fillWidth: true }
                Button {
                    text: "Cancel"
                    onClicked: importConfirmDialog.close()
                }
                Button {
                    text: "Import"
                    // EN: Converts the pending URL to a local path and asks the
                    //     backend to replace the queue, then closes the dialog.
                    // FR: Convertit l'URL en attente en chemin local, demande au
                    //     backend de remplacer la file, puis ferme le dialogue.
                    onClicked: {
                        buildQueue.importJobs(buildQueue.urlToLocalFile(main.pendingImportUrl))
                        importConfirmDialog.close()
                    }
                }
            }
        }
    }

    // ── EN: Queue reset confirmation ──────────────────────────────
    // ── FR: Confirmation de réinitialisation de la file ───────────
    /*
     * EN: Destructive confirmation opened by Data → Reset; on accept it calls
     *     buildQueue.clearAll() (same backend method as Queue → Clear).
     * FR: Confirmation destructive ouverte par Data → Reset ; à l'acceptation
     *     elle appelle buildQueue.clearAll() (même méthode que Queue → Clear).
     */
    Dialog {
        id: resetDialog
        width: 420
        height: 190
        modal: true
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)
        // EN: Native dialog title (not a custom header for this one).
        // FR: Titre natif du dialogue (pas d'en-tête personnalisé ici).
        title: "Reset queue"

        Overlay.modal: Rectangle {
            color: "#aa000000"
        }

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        contentItem: Label {
            // EN: Irreversible-action warning.
            // FR: Avertissement d'action irréversible.
            text: "Remove all jobs from the queue? This cannot be undone."
            font.pixelSize: 13
            color: main.txtSoft
            wrapMode: Text.WordWrap
            leftPadding: 24
            rightPadding: 24
            topPadding: 20
        }

        footer: Item {
            implicitHeight: 64
            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12
                Item { Layout.fillWidth: true }
                Button {
                    text: "Cancel"
                    onClicked: resetDialog.close()
                }
                Button {
                    text: "Reset"
                    // EN: Confirmed destructive action: clear the queue and
                    //     dismiss the dialog.
                    // FR: Action destructive confirmée : vide la file et ferme
                    //     le dialogue.
                    onClicked: {
                        buildQueue.clearAll()
                        resetDialog.close()
                    }
                }
            }
        }
    }

    // ── EN: About ─────────────────────────────────────────────────
    // ── FR: À propos ──────────────────────────────────────────────
    /*
     * EN: Minimal About box: product name, application version and a one-line
     *     description of what the tool automates.
     * FR: Boîte À propos minimale : nom du produit, version de l'application et
     *     description en une ligne de ce que l'outil automatise.
     */
    Dialog {
        id: aboutDialog
        width: 420
        height: 220
        modal: true
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)

        Overlay.modal: Rectangle {
            color: "#aa000000"
        }

        background: Rectangle {
            radius: 16
            color: main.panel
            border.color: main.line
            border.width: 1
        }

        contentItem: ColumnLayout {
            spacing: 8
            anchors.margins: 24
            Label {
                text: "Plugin Builder Next Gen"
                font.pixelSize: 18
                font.bold: true
                color: main.txt
            }
            Label {
                text: "Version " + Qt.application.version
                font.pixelSize: 12
                color: main.txtDim
            }
            Label {
                text: "Automates Unreal Engine plugin builds, queue management and artifact export."
                font.pixelSize: 12
                color: main.txtSoft
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        footer: Item {
            implicitHeight: 64
            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                Item { Layout.fillWidth: true }
                Button {
                    text: "Close"
                    onClicked: aboutDialog.close()
                }
            }
        }
    }
}

