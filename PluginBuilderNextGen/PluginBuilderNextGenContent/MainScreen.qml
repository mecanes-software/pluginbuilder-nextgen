import QtQuick
import QtQuick.Controls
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
            // Validation UE
            var vers = [], plats = []
            for (var a = 0; a < ueVersions.count; a++)
                if (ueVersions.get(a).versionChecked)
                    vers.push(ueVersions.get(a).ver)
            for (var b = 0; b < platforms.count; b++)
                if (platforms.get(b).platChecked)
                    plats.push(platforms.get(b).plat)

            if (vers.length === 0) {
                console.warn("No UE version selected"); return
            }

            if (viewingEditable) {
                // ── Save changes → buildQueue.updateJob() ────────────
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (!job) return

                buildQueue.updateJob(
                    job.id,
                    pluginName, pluginVersion,
                    pluginFilePath.text, pluginDistPath.text,
                    vers, plats,
                    buildProfileIndex === 0 ? "Production" : "Debug",
                    priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                    optFAB, optZIP, optCleanInter, optCleanBin, optValidation
                )
                updateDisplayJob(currentJobIndex)
                currentJobIndex = -1

            } else {
                // ── Add to queue → buildQueue.addJob() ───────────────
                buildQueue.addJob(
                    pluginName !== "" ? pluginName : "Untitled",
                    pluginVersion !== "" ? pluginVersion : "1.0",
                    pluginFilePath.text, pluginDistPath.text,
                    vers, plats,
                    buildProfileIndex === 0 ? "Production" : "Debug",
                    priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                    optFAB, optZIP, optCleanInter, optCleanBin, optValidation
                )
                // Reset du formulaire
                pluginFilePath.text = ""
                pluginDistPath.text = ""
                pluginName    = ""
                pluginVersion = ""
            }
        }

        function onBuildNowRequested() {
            // Validation UE
            var vers2 = []
            for (var i = 0; i < ueVersions.count; i++)
                if (ueVersions.get(i).versionChecked)
                    vers2.push(ueVersions.get(i).ver)
            if (vers2.length === 0) return

            // Si un job est sélectionné → build de ce job
            if (viewingJob) {
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (job) buildQueue.buildNow(job.id)
            } else {
                // Sinon : ajoute et lance immédiatement
                // (même logique que addJob + buildNow sur le dernier)
                console.log("Build now (no job selected) — not implemented yet")
            }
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
        currentJobIndex     = -1
        pluginFilePath.text = ""
        pluginDistPath.text = ""
        pluginName    = ""
        pluginVersion = ""
        // Coche la version la plus recente disponible plutot que 5.3/5.4 en
        // dur : ces deux-la peuvent tres bien ne pas etre installees.
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked", i === ueVersions.count - 1)
        for (var j = 0; j < platforms.count; j++) {
            var p = platforms.get(j).plat
            platforms.setProperty(j, "platChecked", p === "Win64" || p === "Linux")
        }
        buildProfileIndex = 0
        priorityIndex     = 0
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
}
