import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Qt.labs.platform
import "UI"

MainScreenForm {

    // ── Browse dialogs (inchangés) ─────────────────────────────────
    Connections {
        target: browseBtnPluginPath
        function onClicked() { pluginFileDialog.open() }
    }
    Connections {
        target: browseBtnPluginDistPath
        function onClicked() { pluginDistFolderDialog.open() }
    }

    FileDialog {
        id: pluginFileDialog
        nameFilters: ["Plugin file (*.uplugin)"]
        onAccepted: pluginFilePath.text = urlToPath(pluginFileDialog.file)
    }
    FolderDialog {
        id: pluginDistFolderDialog
        onAccepted: pluginDistPath.text = urlToPath(pluginDistFolderDialog.folder)
    }

    // Dans MainScreen.qml — réactions au démarrage d'un build
    Connections {
        target: buildQueue

        function onBuildStarted(id) {
            // 1. Basculer le log sur ce job
            logModel.setFilter(id)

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
            logModel.setFilter("__empty__")   // désélection → tout le log
            return
        }

        // Lit directement depuis le C++ via le modèle
        var job = buildQueue.model.jobAt(currentJobIndex)
        if (!job) return

        logModel.setFilter(job.id)   // sélection → log filtré sur ce job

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
    }

    // ── New Job ───────────────────────────────────────────────────
    onNewJobRequested: {
        currentJobIndex     = -1
        pluginFilePath.text = ""
        pluginDistPath.text = ""
        pluginName    = ""
        pluginVersion = ""
        for (var i = 0; i < ueVersions.count; i++) {
            var v = ueVersions.get(i).ver
            ueVersions.setProperty(i, "versionChecked", v === "5.3" || v === "5.4")
        }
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

    // ── Utilitaire ────────────────────────────────────────────────
    function urlToPath(url) {
        return decodeURIComponent(url.toString().replace("file:///", ""))
    }
}
