import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Qt.labs.platform
import "UI"

MainScreenForm {

    // ── Browse dialogs ─────────────────────────────────────────────
    Connections {
        target: browseBtnPluginPath
        function onClicked() { pluginFileDialog.open() }
    }

    Connections {
        target: browseBtnPluginDistPath
        function onClicked() { pluginDistFolderDialog.open() }
    }

    Connections {
        target: buildLog

        function onClearLogRequested() {
            console.log("Clear log requested")
            // sera relié à buildRunner.clearLog() côté C++
        }
    }

    onPendingDeleteIndexChanged: {
        if (pendingDeleteIndex < 0) return

        // Désélectionner systématiquement pour éviter
        // un currentIndex qui pointe dans le vide après remove()
        currentJobIndex = -1

        pluginsInfo.remove(pendingDeleteIndex)

        // Reset du sentinel
        pendingDeleteIndex = -1

        refreshCounts()
    }


    Connections {
        target: actionButtons

        function onPrimaryActionRequested() {
            // ── Validation UE ────────────────────────────────────────
            var anyUE = false
            for (var i = 0; i < ueVersions.count; i++) {
                if (ueVersions.get(i).versionChecked) { anyUE = true; break }
            }
            if (!anyUE) {
                console.warn("Validation: no UE version selected")
                return
            }

            // ── Collecter versions + plateformes cochées ─────────────
            var vers = [], plats = []
            for (var a = 0; a < ueVersions.count; a++) {
                if (ueVersions.get(a).versionChecked) vers.push(ueVersions.get(a).ver)
            }
            for (var b = 0; b < platforms.count; b++) {
                if (platforms.get(b).platChecked) plats.push(platforms.get(b).plat)
            }

            if (viewingEditable) {
                // ── Sauvegarder le job queued sélectionné ────────────
                var idx = currentJobIndex
                pluginsInfo.setProperty(idx, "jName",         pluginName)
                pluginsInfo.setProperty(idx, "jVersion",      pluginVersion)
                pluginsInfo.setProperty(idx, "jPluginPath",   pluginFilePath.text)
                pluginsInfo.setProperty(idx, "jDistPath",     pluginDistPath.text)
                pluginsInfo.setProperty(idx, "jUEVersions",   vers.join(","))
                pluginsInfo.setProperty(idx, "jPlatforms",    plats.join(","))
                pluginsInfo.setProperty(idx, "jMeta",
                    "UE " + vers.join(", ") + " · " + plats.join(", "))
                pluginsInfo.setProperty(idx, "jBuildProfile",
                    buildProfileIndex === 0 ? "Production" : "Debug")
                pluginsInfo.setProperty(idx, "jPriority",
                    priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent")
                // ── Packaging ────────────────────────────────────────
                pluginsInfo.setProperty(idx, "jOptFAB",        optFAB)
                pluginsInfo.setProperty(idx, "jOptZIP",        optZIP)
                pluginsInfo.setProperty(idx, "jOptCleanInter", optCleanInter)
                pluginsInfo.setProperty(idx, "jOptCleanBin",   optCleanBin)
                pluginsInfo.setProperty(idx, "jOptValidation", optValidation)

                currentJobIndex = -1

                updateDisplayJob(idx)
                refreshCounts()

            } else {
                // ── Ajouter un nouveau job ────────────────────────────
                pluginsInfo.append({
                    jName:         pluginName    !== "" ? pluginName    : "Untitled",
                    jMeta:         "UE " + vers.join(", ") + " · " + plats.join(", "),
                    jStatus:       "queued",
                    jProg:         0,
                    jMsg:          "Waiting for worker",
                    jVersion:      pluginVersion !== "" ? pluginVersion : "1.0",
                    jBuildProfile: buildProfileIndex === 0 ? "Production" : "Debug",
                    jPriority:     priorityIndex === 0 ? "Normal"
                                   : priorityIndex === 1 ? "High" : "Urgent",
                    jPluginPath:   pluginFilePath.text,
                    jDistPath:     pluginDistPath.text,
                    jUEVersions:   vers.join(","),
                    jPlatforms:    plats.join(","),
                    // ── Packaging ────────────────────────────────────
                    jOptFAB:        optFAB,
                    jOptZIP:        optZIP,
                    jOptCleanInter: optCleanInter,
                    jOptCleanBin:   optCleanBin,
                    jOptValidation: optValidation
                })
                pluginFilePath.text = ""
                pluginDistPath.text = ""
                pluginName    = ""
                pluginVersion = ""
            }

            refreshCounts()
        }

        function onBuildNowRequested() {
            console.log("Build now:", pluginName, pluginVersion)
        }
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

    // ── Clic sur un job → population du formulaire ─────────────────
    onCurrentJobIndexChanged: {
        updateDisplayJob(currentJobIndex)

        if (currentJobIndex < 0) return
        var job = pluginsInfo.get(currentJobIndex)
        pluginName          = job.jName
        pluginVersion       = job.jVersion
        pluginFilePath.text = job.jPluginPath || ""
        pluginDistPath.text = job.jDistPath   || ""
        buildProfileIndex   = (job.jBuildProfile === "Debug") ? 1 : 0
        priorityIndex       = (job.jPriority === "High") ? 1
                            : (job.jPriority === "Urgent") ? 2 : 0
        var vers = job.jUEVersions ? job.jUEVersions.split(",") : []
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked",
                vers.indexOf(ueVersions.get(i).ver) >= 0)
        var plats = job.jPlatforms ? job.jPlatforms.split(",") : []
        for (var j = 0; j < platforms.count; j++)
            platforms.setProperty(j, "platChecked",
                plats.indexOf(platforms.get(j).plat) >= 0)
        optFAB        = job.jOptFAB        !== undefined ? job.jOptFAB        : true
        optZIP        = job.jOptZIP        !== undefined ? job.jOptZIP        : true
        optCleanInter = job.jOptCleanInter !== undefined ? job.jOptCleanInter : true
        optCleanBin   = job.jOptCleanBin   !== undefined ? job.jOptCleanBin   : false
        optValidation = job.jOptValidation !== undefined ? job.jOptValidation : true
    }

    // ── Action principale : Add to Queue OU Save changes ───────────
    onPrimaryActionRequested: {
        // Validation : au moins une version UE cochée
        var anyUE = false
        for (var i = 0; i < ueVersions.count; i++) {
            if (ueVersions.get(i).versionChecked) { anyUE = true; break }
        }
        if (!anyUE) {
            console.warn("Validation: no UE version selected")
            return
        }

        if (viewingEditable) {
            // ── Sauvegarder les modifications du job queued ──────
            var idx = currentJobIndex
            var vers2 = [], plats2 = []
            for (var a = 0; a < ueVersions.count; a++) {
                if (ueVersions.get(a).versionChecked) vers2.push(ueVersions.get(a).ver)
            }
            for (var b = 0; b < platforms.count; b++) {
                if (platforms.get(b).platChecked) plats2.push(platforms.get(b).plat)
            }

            pluginsInfo.setProperty(idx, "jName",       pluginName)
            pluginsInfo.setProperty(idx, "jVersion",    pluginVersion)
            pluginsInfo.setProperty(idx, "jPluginPath", pluginFilePath.text)
            pluginsInfo.setProperty(idx, "jDistPath",   pluginDistPath.text)
            pluginsInfo.setProperty(idx, "jUEVersions", vers2.join(","))
            pluginsInfo.setProperty(idx, "jPlatforms",  plats2.join(","))
            pluginsInfo.setProperty(idx, "jMeta",
                "UE " + vers2.join(", ") + " · " + plats2.join(", "))
            pluginsInfo.setProperty(idx, "jBuildProfile",
                buildProfileIndex === 0 ? "Production" : "Debug")
            pluginsInfo.setProperty(idx, "jPriority",
                priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent")

            currentJobIndex = -1   // désélectionner après sauvegarde

        } else {
            // ── Ajouter un nouveau job à la queue ────────────────
            var newVers = [], newPlats = []
            for (var c = 0; c < ueVersions.count; c++) {
                if (ueVersions.get(c).versionChecked) newVers.push(ueVersions.get(c).ver)
            }
            for (var d = 0; d < platforms.count; d++) {
                if (platforms.get(d).platChecked) newPlats.push(platforms.get(d).plat)
            }

            pluginsInfo.append({
                jName:         pluginName    !== "" ? pluginName    : "Untitled",
                jMeta:         "UE " + newVers.join(", ") + " · " + newPlats.join(", "),
                jStatus:       "queued",
                jProg:         0,
                jMsg:          "Waiting for worker",
                jVersion:      pluginVersion !== "" ? pluginVersion : "1.0",
                jBuildProfile: buildProfileIndex === 0 ? "Production" : "Debug",
                jPriority:     priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                jPluginPath:   pluginFilePath.text,
                jDistPath:     pluginDistPath.text,
                jUEVersions:   newVers.join(","),
                jPlatforms:    newPlats.join(",")
            })

            // Reset du formulaire
            pluginFilePath.text = ""
            pluginDistPath.text = ""
            pluginName    = ""
            pluginVersion = ""
        }
    }

    // ── Build Now ─────────────────────────────────────────────────
    onBuildNowRequested: {
        console.log("Build now:", pluginName, pluginVersion)
        // sera relié à buildQueue.buildNow(...) côté C++
    }

    // ── Clear log ─────────────────────────────────────────────────
    onClearLogRequested: {
        console.log("Clear log requested")
        // sera relié à buildRunner.clearLog() côté C++
    }

    // ── New Job ───────────────────────────────────────────────────
    onNewJobRequested: {
        currentJobIndex   = -1
        pluginFilePath.text = ""
        pluginDistPath.text = ""
        pluginName    = ""
        pluginVersion = ""

        // Réinitialiser UE versions aux defaults (5.3 + 5.4)
        for (var i = 0; i < ueVersions.count; i++) {
            var v = ueVersions.get(i).ver
            ueVersions.setProperty(i, "versionChecked", v === "5.3" || v === "5.4")
        }

        // Réinitialiser plateformes aux defaults (Win64 + Linux)
        for (var j = 0; j < platforms.count; j++) {
            var p = platforms.get(j).plat
            platforms.setProperty(j, "platChecked", p === "Win64" || p === "Linux")
        }

        buildProfileIndex = 0
        priorityIndex     = 0
    }

    // ── Init au démarrage ─────────────────────────────────────────
    Component.onCompleted: refreshCounts()


    // ── Utilitaire ────────────────────────────────────────────────
    function urlToPath(url) {
        return decodeURIComponent(url.toString().replace("file:///", ""))
    }

    // ── Recalcule les 4 compteurs depuis le modèle ─────────────────
    function refreshCounts() {
        var b = 0, q = 0, f = 0, d = 0
        for (var i = 0; i < pluginsInfo.count; i++) {
            var s = pluginsInfo.get(i).jStatus
            if      (s === "building") b++
            else if (s === "queued")   q++
            else if (s === "failed")   f++
            else if (s === "done")     d++
        }
        countBuilding = b
        countQueued   = q
        countFailed   = f
        countDone     = d
    }

    // ── Met à jour toutes les display* depuis un index ─────────────
    function updateDisplayJob(idx) {
        if (idx < 0 || idx >= pluginsInfo.count) {
            displayJobName         = ""
            displayJobStatus       = ""
            displayJobProgress     = 0
            displayJobMessage      = ""
            displayJobVersion      = ""
            displayJobBuildProfile = ""
            displayJobPriority     = ""
            displayJobUEVersions   = ""
            displayJobPlatforms    = ""
            return
        }
        var j = pluginsInfo.get(idx)
        displayJobName         = j.jName
        displayJobStatus       = j.jStatus
        displayJobProgress     = j.jProg
        displayJobMessage      = j.jMsg
        displayJobVersion      = j.jVersion
        displayJobBuildProfile = j.jBuildProfile
        displayJobPriority     = j.jPriority
        displayJobUEVersions   = j.jUEVersions
        displayJobPlatforms    = j.jPlatforms
    }
}
