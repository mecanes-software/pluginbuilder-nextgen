import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
// EN: Qt.labs.platform is namespaced on purpose: it and QtQuick.Dialogs both
//     define FileDialog, and importing both unqualified made the type in use
//     depend on import order. The platform dialogs are the native Windows
//     ones, which is what we want here -- and their API is `file` / `folder`,
//     where QtQuick.Dialogs uses `selectedFile` / `currentFolder`. Mixing the
//     two up fails silently: the assignment does nothing and the result is
//     undefined.
// FR: Qt.labs.platform est importe avec un namespace a dessein : lui et
//     QtQuick.Dialogs definissent tous deux FileDialog, et les importer sans
//     qualification faisait dependre le type utilise de l ordre des imports.
//     Les dialogues de la plateforme sont les dialogues natifs Windows, ce que
//     l on veut ici -- et leur API est `file` / `folder`, la ou QtQuick.Dialogs
//     utilise `selectedFile` / `currentFolder`. Les confondre echoue en
//     silence : l affectation ne fait rien et le resultat est undefined.
import Qt.labs.platform as Platform
import "UI"

MainScreenForm {

    // ── EN: Browse dialogs (unchanged) ──────────────────────────────
    // ── FR: Browse dialogs (inchangés) ──────────────────────────────
    Connections {
        target: browseBtnPluginPath
        function onClicked() {
            // EN: Each dialog starts from its own path. Without this line
            //     both inherit the last folder remembered by Windows, so
            //     opening the plugin source landed where the output folder
            //     had been chosen.
            // FR: Chaque dialogue repart de son propre chemin. Sans cette ligne
            //     les deux heritent du dernier dossier retenu par Windows, si
            //     bien qu ouvrir la source du plugin atterrissait la ou on avait
            //     choisi le dossier de sortie.
            if (pluginFilePath.text !== "")
                pluginFileDialog.folder = folderUrlOf(pluginFilePath.text)
            pluginFileDialog.open()
        }
    }
    Connections {
        target: browseBtnPluginDistPath
        function onClicked() {
            if (pluginDistPath.text !== "")
                pluginDistFolderDialog.folder = pathToUrl(pluginDistPath.text)
            pluginDistFolderDialog.open()
        }
    }

    // EN: Native Windows file dialog for the .uplugin source.
    // FR: Dialogue de fichier natif Windows pour la source .uplugin.
    Platform.FileDialog {
        id: pluginFileDialog
        nameFilters: ["Plugin file (*.uplugin)"]
        // EN: Store the chosen .uplugin as a plain path.
        // FR: Enregistre le .uplugin choisi comme chemin brut.
        onAccepted: pluginFilePath.text = urlToPath(pluginFileDialog.file)
    }
    // EN: Native Windows folder dialog for the output folder.
    // FR: Dialogue de dossier natif Windows pour le dossier de sortie.
    Platform.FolderDialog {
        id: pluginDistFolderDialog
        // EN: Store the chosen folder as a plain path.
        // FR: Enregistre le dossier choisi comme chemin brut.
        onAccepted: pluginDistPath.text = urlToPath(pluginDistFolderDialog.folder)
    }

    // EN: In MainScreen.qml — reactions when a build starts.
    // FR: Dans MainScreen.qml — réactions au démarrage d'un build
    Connections {
        target: buildQueue

        function onBuildStarted(id) {
            // EN: 1. Switch the log over to this job.
            // FR: 1. Basculer le log sur ce job
            logModel.setFilter(id)
            diagnostics.setFilter(id)

            // EN: 2. Automatically select this job in the sidebar.
            // FR: 2. Sélectionner automatiquement ce job dans la sidebar
            // EN: If this method is added to the model.
            // FR: si tu ajoutes cette méthode
            var idx = buildQueue.model.rowOf(id)
            currentJobIndex = idx

            // EN: 3. Log the start.
            // FR: 3. Logger le démarrage
            logModel.appendLine(id, "INFO", "Build started")
        }

        function onBuildFinished(id, success) {
            // EN: Reset the log filter when finished.
            // FR: Réinitialiser le filtre log quand terminé
            // logModel.clearFilter()
        }
    }

    // ── EN: Selecting a job → fill the form ───────────────────────
    // ── FR: Sélection d'un job → remplir le formulaire ─────────────
    onCurrentJobIndexChanged: {
        updateDisplayJob(currentJobIndex)
        if (currentJobIndex < 0) {
            // EN: Deselection: the whole log is shown. setFilter("__empty__")
            //     filtered on a non-existent id and therefore hid everything.
            // FR: Deselection : on montre tout le log. setFilter("__empty__")
            //     filtrait sur un identifiant inexistant et masquait donc tout.
            logModel.clearFilter()
            diagnostics.clearFilter()
            return
        }

        // EN: Read directly from C++ through the model.
        // FR: Lit directement depuis le C++ via le modèle
        var job = buildQueue.model.jobAt(currentJobIndex)
        if (!job) return

        // EN: selection → log filtered on this job.
        // FR: sélection → log filtré sur ce job
        logModel.setFilter(job.id)
        diagnostics.setFilter(job.id)

        pluginName          = job.name
        pluginVersion       = job.version
        pluginFilePath.text = job.pluginPath
        pluginDistPath.text = job.distPath
        buildProfileIndex   = (job.buildProfile === "Debug") ? 1 : 0
        priorityIndex       = (job.priority === "High") ? 1
                            : (job.priority === "Urgent") ? 2 : 0
        optFAB        = job.optFAB
        optZIP        = job.optZIP
        optCleanInter = job.optCleanInter
        optCleanBin   = job.optCleanBin
        optValidation = job.optValidation

        // EN: Check the UE and platform chips from the job.
        // FR: Coche les chips UE et plateformes depuis le job
        // EN: `vers` is already a JS Array (QStringList).
        // FR: C'est déjà un JS Array (QStringList)
        var vers  = job.ueVersions
        var plats = job.platforms
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked",
                vers.indexOf(ueVersions.get(i).ver) >= 0)
        for (var j = 0; j < platforms.count; j++)
            platforms.setProperty(j, "platChecked",
                plats.indexOf(platforms.get(j).plat) >= 0)
    }

    // ── EN: Deletion (pendingDeleteIndex → buildQueue.removeJob) ───
    // ── FR: Suppression (pendingDeleteIndex → buildQueue.removeJob) ─
    onPendingDeleteIndexChanged: {
        if (pendingDeleteIndex < 0) return
        var job = buildQueue.model.jobAt(pendingDeleteIndex)
        if (job) buildQueue.removeJob(job.id)
        currentJobIndex    = -1
        pendingDeleteIndex = -1
    }

    // ── EN: Add / Save / Build buttons ────────────────────────────
    // ── FR: Boutons Add / Save / Build ────────────────────────────
    // EN: The row only re-emits intents; MainScreen decides between an
    //     update and a new job.
    // FR: La rangée ne fait que réémettre des intentions ; MainScreen choisit
    //     entre une mise à jour et un nouveau job.
    Connections {
        target: actionButtons

        function onPrimaryActionRequested() {
            if (viewingEditable) {
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (!job) return
                if (!saveInto(job.id)) return
                updateDisplayJob(currentJobIndex)
                currentJobIndex = -1
            } else {
                if (createJob() === "") return
                // EN: The form starts empty again: adding a job flows
                //     naturally into entering the next one.
                // FR: Le formulaire repart a vide : ajouter un job enchaine
                //     naturellement sur la saisie du suivant.
                resetForm()
            }
        }

        function onBuildNowRequested() {
            // EN: A selected job is relaunched as is.
            // FR: Un job selectionne se relance tel quel.
            if (viewingJob) {
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (job) buildQueue.buildNow(job.id)
                return
            }

            // EN: Otherwise the job is created from the form and then
            //     launched: "Build now" must not force a detour through
            //     "Add to queue".
            // FR: Sinon on cree le job depuis le formulaire puis on le lance :
            //     "Build now" ne doit pas obliger a passer par "Add to queue".
            var id = createJob()
            if (id === "") return
            buildQueue.buildNow(id)
            resetForm()
        }
    }

    // ── EN: Clear log ─────────────────────────────────────────────
    // ── FR: Effacer le log ────────────────────────────────────────
    // EN: Log panel requests; copying is done in C++ on the filtered rows.
    // FR: Demandes du panneau de log ; la copie se fait en C++ sur les lignes
    //     filtrées.
    Connections {
        target: buildLog
        function onClearLogRequested() {
            // EN: Direct call on the C++ LogModel.
            // FR: ← appel direct sur le LogModel C++
            logModel.clear()
        }
        // EN: The clipboard is not reachable from QML: the copy is done on the
        //     C++ side, on the visible lines of the current filter.
        // FR: Le presse-papier n est pas accessible depuis QML : la copie est
        //     faite cote C++, sur les lignes visibles du filtre courant.
        function onCopyAllRequested()      { logModel.copyAll() }
        function onCopyLineRequested(row)  { logModel.copyLine(row) }
    }

    // ── New Job ───────────────────────────────────────────────────
    onNewJobRequested: {
        // EN: Same reset as after an add, plus the output folder:
        //     "New Job" really starts from nothing.
        // FR: Meme remise a zero que apres un ajout, plus le dossier de sortie :
        //     "New Job" repart vraiment de rien.
        resetForm()
        pluginDistPath.text = ""
    }

    // EN: Checking "Prepare for FAB" checks the three options it implies,
    //     rather than forcing them silently on the C++ side. The boxes then
    //     say what will really happen, and remain uncheckable: a plugin that
    //     must ship its binaries is handled by unchecking "Delete Binaries
    //     folder".
    // FR: Cocher "Prepare for FAB" coche les trois options qu il implique, plutot
    //     que de les forcer en silence cote C++. Les cases disent alors ce qui va
    //     reellement se passer, et restent decochables : un plugin qui doit
    //     embarquer ses binaires se traite en decochant "Delete Binaries folder".
    onOptFABChanged: {
        // EN: The preset is a shortcut, it must work both ways: checking it
        //     checks what it implies, unchecking it gives it back. Doing only
        //     half left the boxes checked without knowing whether it was an
        //     explicit choice or the leftover of the preset.
        // FR: Le preset est un raccourci, il doit fonctionner dans les deux sens :
        //     le cocher coche ce qu il implique, le decocher les rend. Ne faire que
        //     la moitie laissait les cases cochees sans qu on sache si c etait un
        //     choix explicite ou le reliquat du preset.
        optZIP        = optFAB
        optCleanInter = optFAB
        optCleanBin   = optFAB
    }

    // ── EN: Reading the form ───────────────────────────────────────
    // ── FR: Lecture du formulaire ──────────────────────────────────

    // EN: Versions whose chip is checked, in model order.
    // FR: Versions dont la chip est cochée, dans l ordre du modèle.
    function checkedUeVersions() {
        var out = []
        for (var i = 0; i < ueVersions.count; i++)
            if (ueVersions.get(i).versionChecked)
                out.push(ueVersions.get(i).ver)
        return out
    }

    // EN: Platforms whose chip is checked, in model order.
    // FR: Plateformes dont la chip est cochée, dans l ordre du modèle.
    function checkedPlatforms() {
        var out = []
        for (var i = 0; i < platforms.count; i++)
            if (platforms.get(i).platChecked)
                out.push(platforms.get(i).plat)
        return out
    }

    // EN: Form profile index -> build profile name.
    // FR: Index du profil du formulaire -> nom du profil de build.
    function currentProfile() {
        return buildProfileIndex === 0 ? "Production" : "Debug"
    }

    // EN: Form priority index -> priority name.
    // FR: Index de priorité du formulaire -> nom de la priorité.
    function currentPriority() {
        return priorityIndex === 0 ? "Normal"
             : priorityIndex === 1 ? "High" : "Urgent"
    }

    // EN: Create a job from the form. Returns its identifier, or an empty
    //     string if the form cannot be used.
    // FR: Cree un job depuis le formulaire. Retourne son identifiant, ou une
    //     chaine vide si le formulaire n est pas exploitable.
    // EN: What is missing to start a build, empty when everything is ready.
    //
    //     Validation lives in C++: it reads the .uplugin, checks that an
    //     engine is configured for every checked version and rejects the
    //     platforms this machine cannot build. QML only displays it.
    // FR: Ce qui manque pour lancer un build, vide quand tout est pret.
    //
    //     La validation vit en C++ : elle lit le .uplugin, verifie qu un engine est
    //     configure pour chaque version cochee et rejette les plateformes que la
    //     machine ne sait pas construire. Le QML se contente de l afficher.
    function buildProblems() {
        return buildQueue.validationProblems(
            pluginFilePath.text, pluginDistPath.text,
            checkedUeVersions(), checkedPlatforms())
    }

    // EN: True when the form is complete; otherwise shows what is missing.
    //
    //     Settling for a console.warn amounted, from the user's point of
    //     view, to a button that does nothing -- and they discovered the gaps
    //     one by one. Everything is therefore said at once, in a list.
    // FR: Vrai quand le formulaire est complet ; sinon montre ce qui manque.
    //
    //     Se contenter d un console.warn revenait, vu de l utilisateur, a un bouton
    //     qui ne fait rien -- et il decouvrait les manques un par un. Tout est donc
    //     dit d un coup, dans une liste.
    function ensureBuildable() {
        var problems = buildProblems()
        if (problems.length === 0)
            return true
        validationDialog.problems = problems
        validationDialog.open()
        return false
    }

    function createJob() {
        if (!ensureBuildable())
            return ""
        var vers = checkedUeVersions()
        return buildQueue.addJob(
            pluginName !== "" ? pluginName : "Untitled",
            pluginVersion !== "" ? pluginVersion : "1.0",
            pluginFilePath.text, pluginDistPath.text,
            vers, checkedPlatforms(),
            currentProfile(), currentPriority(),
            optFAB, optZIP, optCleanInter, optCleanBin, optValidation)
    }

    // EN: Apply the form to an existing job.
    // FR: Applique le formulaire a un job existant.
    function saveInto(jobId) {
        if (!ensureBuildable())
            return false
        var vers = checkedUeVersions()
        buildQueue.updateJob(
            jobId,
            pluginName, pluginVersion,
            pluginFilePath.text, pluginDistPath.text,
            vers, checkedPlatforms(),
            currentProfile(), currentPriority(),
            optFAB, optZIP, optCleanInter, optCleanBin, optValidation)
        return true
    }

    // EN: Clear the form for the next entry. The output folder is kept: it
    //     is the same for every plugin in a session, losing it on each add
    //     would be a chore.
    // FR: Vide le formulaire pour la saisie suivante. Le dossier de sortie est
    //     conserve : il est le meme pour tous les plugins d une session, le
    //     reperdre a chaque ajout serait une corvee.
    function resetForm() {
        currentJobIndex     = -1
        pluginFilePath.text = ""
        pluginName    = ""
        pluginVersion = ""
        buildProfileIndex = 0
        priorityIndex     = 0

        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked", i === ueVersions.count - 1)
        for (var j = 0; j < platforms.count; j++)
            platforms.setProperty(j, "platChecked",
                                  platforms.get(j).plat === "Win64")
    }

    // ── EN: displayJob*: feeds the stat cards ──────────────────────
    // ── FR: displayJob* : alimente les stat cards ──────────────────
    // EN: Clears every display property when idx < 0.
    // FR: Vide toutes les propriétés d affichage quand idx < 0.
    function updateDisplayJob(idx) {
        if (idx < 0) {
            displayJobName = ""; displayJobStatus = ""
            displayJobProgress = 0; displayJobMessage = ""
            displayJobVersion = ""; displayJobBuildProfile = ""
            displayJobPriority = ""; displayJobUEVersions = ""
            displayJobPlatforms = ""
            return
        }
        var j = buildQueue.model.jobAt(idx)
        if (!j) return
        displayJobName         = j.name
        displayJobStatus       = j.status
        displayJobProgress     = j.progress
        displayJobMessage      = j.message
        displayJobVersion      = j.version
        displayJobBuildProfile = j.buildProfile
        displayJobPriority     = j.priority
        displayJobUEVersions   = j.ueVersions.join(",")
        displayJobPlatforms    = j.platforms.join(",")
    }

    // ── EN: Available UE versions ──────────────────────────────────
    //
    //     The chip model is fed by the installations actually detected, not by
    //     a hard-coded list. On this machine that surfaces UE 5.6, 5.7 and 5.8,
    //     which existed on disk but that the former frozen list (5.1 to 5.7)
    //     could not offer.
    // ── FR: Versions UE disponibles ────────────────────────────────
    //
    //     Le modele des chips est alimente par les installations reellement
    //     detectees, pas par une liste ecrite en dur. Sur cette machine cela fait
    //     apparaitre UE 5.6, 5.7 et 5.8, qui existaient sur le disque mais que
    //     l ancienne liste figee (5.1 a 5.7) ne pouvait pas proposer.
    function syncUeVersions() {
        // EN: What was checked is remembered so the user's selection is not
        //     lost when the list is rebuilt.
        // FR: On memorise ce qui etait coche pour ne pas perdre la selection de
        //     l utilisateur quand la liste est reconstruite.
        var wasChecked = {}
        for (var i = 0; i < ueVersions.count; i++) {
            if (ueVersions.get(i).versionChecked)
                wasChecked[ueVersions.get(i).ver] = true
        }

        var available = settingsManager.availableUeVersions
        ueVersions.clear()
        for (var j = 0; j < available.length; j++) {
            ueVersions.append({
                ver: available[j],
                versionChecked: wasChecked[available[j]] === true
            })
        }
    }

    // EN: Populate the chips once at startup.
    // FR: Remplit les chips une fois au démarrage.
    Component.onCompleted: syncUeVersions()

    // EN: Engine list changed (detect/add/remove): rebuild the UE chips.
    // FR: Liste des moteurs modifiée (détection/ajout/suppression) : reconstruit les chips UE.
    Connections {
        target: settingsManager
        function onUnrealInstallsChanged() { syncUeVersions() }
    }

    // ── EN: Path <-> URL helpers ───────────────────────────────────
    // ── FR: Utilitaires chemin <-> URL ─────────────────────────────
    // EN: Defensive: a dialog property that does not exist on the type in use
    //     yields undefined, and calling toString() on it throws a TypeError
    //     that only shows up in the console while the field silently stays
    //     empty.
    // FR: Par precaution : une propriete de dialogue absente du type utilise
    //     vaut undefined, et appeler toString() dessus leve un TypeError qui
    //     n apparait que dans la console tandis que le champ reste vide en
    //     silence.
    function urlToPath(url) {
        if (url === undefined || url === null)
            return ""
        return decodeURIComponent(url.toString().replace("file:///", ""))
    }

    // EN: The dialogs expect a file:// URL, not a Windows path. The split is
    //     done with split/join rather than a regular expression: a backslash
    //     there needs one more escape, a classic source of silent errors.
    // FR: Les dialogues attendent une URL file://, pas un chemin Windows.
    //     La separation est faite avec split/join plutot qu une expression
    //     reguliere : un antislash y demande un echappement de plus, source
    //     classique d erreur silencieuse.
    function toForwardSlashes(path) {
        return path.split("\\").join("/")
    }

    // EN: Windows path -> file:// URL, escaping # which QML would take for a
    //     fragment.
    // FR: Chemin Windows -> URL file://, en échappant # que QML prendrait pour
    //     un fragment.
    function pathToUrl(path) {
        return "file:///" + encodeURI(toForwardSlashes(path)).replace(/#/g, "%23")
    }

    // EN: Folder containing the given file: a FileDialog opens on a folder,
    //     not on the file itself.
    // FR: Dossier contenant le fichier donne : un FileDialog s ouvre sur un
    //     dossier, pas sur le fichier lui-meme.
    function folderUrlOf(filePath) {
        var p = toForwardSlashes(filePath)
        var cut = p.lastIndexOf("/")
        return pathToUrl(cut > 0 ? p.substring(0, cut) : p)
    }

    // ── EN: What is missing to build ───────────────────────────────
    // ── FR: Ce qui manque pour construire ──────────────────────────
    Dialog {
        id: validationDialog

        //! EN: One sentence per problem, as rendered by C++.
        //! FR: Une phrase par probleme, telle que rendue par le C++.
        property var problems: []

        // EN: The Material style lays a light scrim by default, which washes
        //     out the whole window behind the dialog.
        // FR: Le style Material pose un voile clair par defaut, qui delavait la
        //     fenetre entiere derriere le dialogue.
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.62) }

        width: 480
        // EN: The height follows the content: the number of problems varies,
        //     and a fixed height would cut the list or leave a large gap.
        // FR: La hauteur suit le contenu : le nombre de problemes varie, et une
        //     hauteur fixe couperait la liste ou laisserait un grand vide.
        height: implicitHeight
        x: Math.round((parent.width  - width)  / 2)
        y: Math.round((parent.height - height) / 2)
        modal: true

        leftPadding: 20
        rightPadding: 20
        bottomPadding: 8

        background: Rectangle {
            radius: 16
            color: panel
            border.color: line
            border.width: 1
        }

        header: Rectangle {
            implicitHeight: 56
            color: "transparent"
            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 20
                text: qsTr("Cannot start this build")
                color: txt
                font.pixelSize: 16
                font.bold: true
            }
        }

        // EN: Layouts, not Column/Row: a child taking `width: parent.width`
        //     inside a Column is circular -- the Column sizes itself on its
        //     children while the children size themselves on it. The implicit
        //     width collapsed to zero, the Dialog no longer knew what height to
        //     give its content, and the bullets overflowed the background with
        //     the button on top.
        // FR: Des layouts, pas des Column/Row : un enfant qui prend
        //     `width: parent.width` dans une Column est circulaire -- la Column se
        //     dimensionne sur ses enfants pendant que ses enfants se dimensionnent
        //     sur elle. La largeur implicite tombait a zero, le Dialog ne savait
        //     plus quelle hauteur donner a son contenu, et les puces debordaient du
        //     fond avec le bouton par-dessus.
        contentItem: ColumnLayout {
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: qsTr("Fix the following before building:")
                color: txtSoft
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: validationDialog.problems

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 6
                        implicitWidth: 6
                        implicitHeight: 6
                        radius: 3
                        color: amber
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData
                        color: txt
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        footer: Rectangle {
            implicitHeight: 60
            color: "transparent"
            Button {
                anchors.right: parent.right
                anchors.rightMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Got it")
                onClicked: validationDialog.close()
            }
        }
    }

}
