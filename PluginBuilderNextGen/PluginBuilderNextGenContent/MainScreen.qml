import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
// Qt.labs.platform is namespaced on purpose: it and QtQuick.Dialogs both
// define FileDialog, and importing both unqualified made the type in use
// depend on import order. The platform dialogs are the native Windows ones,
// which is what we want here -- and their API is `file` / `folder`, where
// QtQuick.Dialogs uses `selectedFile` / `currentFolder`. Mixing the two up
// fails silently: the assignment does nothing and the result is undefined.
import Qt.labs.platform as Platform
import "UI"

MainScreenForm {

    // ── Browse dialogs (inchangés) ─────────────────────────────────
    Connections {
        target: browseBtnPluginPath
        function onClicked() {
            // Chaque dialogue repart de son propre chemin. Sans cette ligne
            // les deux heritent du dernier dossier retenu par Windows, si
            // bien qu ouvrir la source du plugin atterrissait la ou on avait
            // choisi le dossier de sortie.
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

    Platform.FileDialog {
        id: pluginFileDialog
        nameFilters: ["Plugin file (*.uplugin)"]
        onAccepted: pluginFilePath.text = urlToPath(pluginFileDialog.file)
    }
    Platform.FolderDialog {
        id: pluginDistFolderDialog
        onAccepted: pluginDistPath.text = urlToPath(pluginDistFolderDialog.folder)
    }

    // Dans MainScreen.qml — réactions au démarrage d'un build
    Connections {
        target: buildQueue

        function onBuildStarted(id) {
            // 1. Basculer le log sur ce job
            logModel.setFilter(id)
            diagnostics.setFilter(id)

            // 2. Sélectionner automatiquement ce job dans la sidebar
            var idx = buildQueue.model.rowOf(id)  // si tu ajoutes cette méthode
            currentJobIndex = idx

            // 3. Logger le démarrage
            logModel.appendLine(id, "INFO", "Build started")
        }

        function onBuildFinished(id, success) {
            // Réinitialiser le filtre log quand terminé
            // logModel.clearFilter()
        }
    }

    // ── Sélection d'un job → remplir le formulaire ─────────────────
    onCurrentJobIndexChanged: {
        updateDisplayJob(currentJobIndex)
        if (currentJobIndex < 0) {
            // Deselection : on montre tout le log. setFilter("__empty__")
            // filtrait sur un identifiant inexistant et masquait donc tout.
            logModel.clearFilter()
            diagnostics.clearFilter()
            return
        }

        // Lit directement depuis le C++ via le modèle
        var job = buildQueue.model.jobAt(currentJobIndex)
        if (!job) return

        logModel.setFilter(job.id)   // sélection → log filtré sur ce job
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

        // Coche les chips UE et plateformes depuis le job
        var vers  = job.ueVersions   // C'est déjà un JS Array (QStringList)
        var plats = job.platforms
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked",
                vers.indexOf(ueVersions.get(i).ver) >= 0)
        for (var j = 0; j < platforms.count; j++)
            platforms.setProperty(j, "platChecked",
                plats.indexOf(platforms.get(j).plat) >= 0)
    }

    // ── Suppression (pendingDeleteIndex → buildQueue.removeJob) ────
    onPendingDeleteIndexChanged: {
        if (pendingDeleteIndex < 0) return
        var job = buildQueue.model.jobAt(pendingDeleteIndex)
        if (job) buildQueue.removeJob(job.id)
        currentJobIndex    = -1
        pendingDeleteIndex = -1
    }

    // ── Boutons Add / Save / Build ─────────────────────────────────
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
                // Le formulaire repart a vide : ajouter un job enchaine
                // naturellement sur la saisie du suivant.
                resetForm()
            }
        }

        function onBuildNowRequested() {
            // Un job selectionne se relance tel quel.
            if (viewingJob) {
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (job) buildQueue.buildNow(job.id)
                return
            }

            // Sinon on cree le job depuis le formulaire puis on le lance :
            // "Build now" ne doit pas obliger a passer par "Add to queue".
            var id = createJob()
            if (id === "") return
            buildQueue.buildNow(id)
            resetForm()
        }
    }

    // ── Clear log ─────────────────────────────────────────────────
    Connections {
        target: buildLog
        function onClearLogRequested() {
            logModel.clear()   // ← appel direct sur le LogModel C++
        }
        // Le presse-papier n est pas accessible depuis QML : la copie est
        // faite cote C++, sur les lignes visibles du filtre courant.
        function onCopyAllRequested()      { logModel.copyAll() }
        function onCopyLineRequested(row)  { logModel.copyLine(row) }
    }

    // ── New Job ───────────────────────────────────────────────────
    onNewJobRequested: {
        // Meme remise a zero que apres un ajout, plus le dossier de sortie :
        // "New Job" repart vraiment de rien.
        resetForm()
        pluginDistPath.text = ""
    }

    // Cocher "Prepare for FAB" coche les trois options qu il implique, plutot
    // que de les forcer en silence cote C++. Les cases disent alors ce qui va
    // reellement se passer, et restent decochables : un plugin qui doit
    // embarquer ses binaires se traite en decochant "Delete Binaries folder".
    onOptFABChanged: {
        // Le preset est un raccourci, il doit fonctionner dans les deux sens :
        // le cocher coche ce qu il implique, le decocher les rend. Ne faire que
        // la moitie laissait les cases cochees sans qu on sache si c etait un
        // choix explicite ou le reliquat du preset.
        optZIP        = optFAB
        optCleanInter = optFAB
        optCleanBin   = optFAB
    }

    // ── Lecture du formulaire ─────────────────────────────────────

    function checkedUeVersions() {
        var out = []
        for (var i = 0; i < ueVersions.count; i++)
            if (ueVersions.get(i).versionChecked)
                out.push(ueVersions.get(i).ver)
        return out
    }

    function checkedPlatforms() {
        var out = []
        for (var i = 0; i < platforms.count; i++)
            if (platforms.get(i).platChecked)
                out.push(platforms.get(i).plat)
        return out
    }

    function currentProfile() {
        return buildProfileIndex === 0 ? "Production" : "Debug"
    }

    function currentPriority() {
        return priorityIndex === 0 ? "Normal"
             : priorityIndex === 1 ? "High" : "Urgent"
    }

    // Cree un job depuis le formulaire. Retourne son identifiant, ou une
    // chaine vide si le formulaire n est pas exploitable.
    // Ce qui manque pour lancer un build, vide quand tout est pret.
    //
    // La validation vit en C++ : elle lit le .uplugin, verifie qu un engine est
    // configure pour chaque version cochee et rejette les plateformes que la
    // machine ne sait pas construire. Le QML se contente de l afficher.
    function buildProblems() {
        return buildQueue.validationProblems(
            pluginFilePath.text, pluginDistPath.text,
            checkedUeVersions(), checkedPlatforms())
    }

    // Vrai quand le formulaire est complet ; sinon montre ce qui manque.
    //
    // Se contenter d un console.warn revenait, vu de l utilisateur, a un bouton
    // qui ne fait rien -- et il decouvrait les manques un par un. Tout est donc
    // dit d un coup, dans une liste.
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

    // Applique le formulaire a un job existant.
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

    // Vide le formulaire pour la saisie suivante. Le dossier de sortie est
    // conserve : il est le meme pour tous les plugins d une session, le
    // reperdre a chaque ajout serait une corvee.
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

    // ── displayJob* : alimente les stat cards ─────────────────────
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

    // ── Versions UE disponibles ───────────────────────────────────
    //
    // Le modele des chips est alimente par les installations reellement
    // detectees, pas par une liste ecrite en dur. Sur cette machine cela fait
    // apparaitre UE 5.6, 5.7 et 5.8, qui existaient sur le disque mais que
    // l ancienne liste figee (5.1 a 5.7) ne pouvait pas proposer.
    function syncUeVersions() {
        // On memorise ce qui etait coche pour ne pas perdre la selection de
        // l utilisateur quand la liste est reconstruite.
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

    Component.onCompleted: syncUeVersions()

    Connections {
        target: settingsManager
        function onUnrealInstallsChanged() { syncUeVersions() }
    }

    // ── Utilitaires chemin <-> URL ────────────────────────────────
    // Defensive: a dialog property that does not exist on the type in use
    // yields undefined, and calling toString() on it throws a TypeError that
    // only shows up in the console while the field silently stays empty.
    function urlToPath(url) {
        if (url === undefined || url === null)
            return ""
        return decodeURIComponent(url.toString().replace("file:///", ""))
    }

    // Les dialogues attendent une URL file://, pas un chemin Windows.
    // La separation est faite avec split/join plutot qu une expression
    // reguliere : un antislash y demande un echappement de plus, source
    // classique d erreur silencieuse.
    function toForwardSlashes(path) {
        return path.split("\\").join("/")
    }

    function pathToUrl(path) {
        return "file:///" + encodeURI(toForwardSlashes(path)).replace(/#/g, "%23")
    }

    // Dossier contenant le fichier donne : un FileDialog s ouvre sur un
    // dossier, pas sur le fichier lui-meme.
    function folderUrlOf(filePath) {
        var p = toForwardSlashes(filePath)
        var cut = p.lastIndexOf("/")
        return pathToUrl(cut > 0 ? p.substring(0, cut) : p)
    }

    // ── Ce qui manque pour construire ──────────────────────────────
    Dialog {
        id: validationDialog

        //! Une phrase par probleme, telle que rendue par le C++.
        property var problems: []

        // Le style Material pose un voile clair par defaut, qui delavait la
        // fenetre entiere derriere le dialogue.
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.62) }

        width: 480
        // La hauteur suit le contenu : le nombre de problemes varie, et une
        // hauteur fixe couperait la liste ou laisserait un grand vide.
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

        // Des layouts, pas des Column/Row : un enfant qui prend
        // `width: parent.width` dans une Column est circulaire -- la Column se
        // dimensionne sur ses enfants pendant que ses enfants se dimensionnent
        // sur elle. La largeur implicite tombait a zero, le Dialog ne savait
        // plus quelle hauteur donner a son contenu, et les puces debordaient du
        // fond avec le bouton par-dessus.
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
