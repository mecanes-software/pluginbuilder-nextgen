import QtQuick
import QtQuick.Dialogs
import "UI"

/*
 * EN: MainScreen.qml — logic layer for the UI declared in MainScreenForm.ui.qml.
 *     A .ui.qml file cannot contain JavaScript function declarations or complex
 *     handlers, so every behavior (file dialogs, job selection, queue sync,
 *     log filtering, validation) is implemented here in the derived component.
 * FR: MainScreen.qml — couche logique de l'UI déclarée dans
 *     MainScreenForm.ui.qml. Un fichier .ui.qml ne peut pas contenir de
 *     déclarations de fonctions JavaScript ni de handlers complexes ; tous les
 *     comportements (dialogues fichier, sélection de job, synchro de file,
 *     filtrage du log, validation) sont donc implémentés ici, dans le composant
 *     dérivé.
 */
MainScreenForm {

    // ── EN: Browse dialogs ─────────────────────────────────────────
    // ── FR: Dialogues de parcours ──────────────────────────────────
    /*
     * EN: The "Browse" buttons are plain MouseAreas exposed through aliases by
     *     the form; their clicks are caught here via Connections to open the
     *     native dialogs (handlers cannot live inside the .ui.qml).
     * FR: Les boutons « Browse » sont de simples MouseArea exposées par des
     *     alias du formulaire ; leurs clics sont captés ici via Connections
     *     pour ouvrir les dialogues natifs (les handlers ne peuvent pas vivre
     *     dans le .ui.qml).
     */
    Connections {
        target: browseBtnPluginPath
        function onClicked() { pluginFileDialog.open() }
    }
    Connections {
        target: browseBtnPluginDistPath
        function onClicked() { pluginDistFolderDialog.open() }
    }

    /*
     * EN: Source plugin picker: only *.uplugin files, and the selected URL is
     *     converted to a local path stored in the read-only TextInput.
     * FR: Sélecteur du plugin source : uniquement les fichiers *.uplugin, et
     *     l'URL choisie est convertie en chemin local stocké dans le TextInput
     *     en lecture seule.
     */
    FileDialog {
        id: pluginFileDialog
        nameFilters: ["Plugin file (*.uplugin)"]
        onAccepted: pluginFilePath.text = buildQueue.urlToLocalFile(selectedFile)
    }
    /*
     * EN: Distribution folder picker; same URL-to-path conversion for the
     *     output directory.
     * FR: Sélecteur du dossier de distribution ; même conversion URL → chemin
     *     pour le répertoire de sortie.
     */
    FolderDialog {
        id: pluginDistFolderDialog
        onAccepted: pluginDistPath.text = buildQueue.urlToLocalFile(selectedFolder)
    }

    // ── EN: Reactions when a build starts ─────────────────────────
    // ── FR: Réactions au démarrage d'un build ─────────────────────
    /*
     * EN: Build lifecycle notifications coming from the C++ BuildQueue.
     *     - buildStarted: switch the log to the new job, select its card and
     *       append an initial line;
     *     - buildFinished: refresh the stat cards of the selected job;
     *     - errorOccurred: trace to the console and to the log (empty job id
     *       means the message is not attached to a specific job).
     * FR: Notifications du cycle de vie des builds émises par le BuildQueue
     *     C++.
     *     - buildStarted : bascule le log sur le nouveau job, sélectionne sa
     *       carte et ajoute une ligne initiale ;
     *     - buildFinished : rafraîchit les stat cards du job sélectionné ;
     *     - errorOccurred : trace en console et dans le log (un id vide signifie
     *       que le message n'est rattaché à aucun job précis).
     */
    Connections {
        target: buildQueue

        function onBuildStarted(id) {
            /*
             * EN: Filter the log on the started job before appending, otherwise
             *     the new "Build started" line would be filtered out.
             * FR: Filtre le log sur le job démarré avant d'ajouter la ligne,
             *     sinon la nouvelle ligne « Build started » serait filtrée.
             */
            logModel.setFilter(id)
            var idx = buildQueue.model.rowOf(id)
            if (idx >= 0)
                currentJobIndex = idx
            logModel.appendLine(id, "INFO", "Build started")
        }

        function onBuildFinished(id, success) {
            // EN: `success` is not used directly: the model already carries the
            //     final status; only the displayed cards need a refresh.
            // FR: `success` n'est pas utilisé directement : le modèle porte
            //     déjà le statut final ; seules les cartes affichées doivent
            //     être rafraîchies.
            if (currentJobIndex >= 0)
                updateDisplayJob(currentJobIndex)
        }

        function onErrorOccurred(message) {
            console.warn("BuildQueue:", message)
            logModel.appendLine("", "ERROR", message)
        }
    }

    // EN: The status/progress of the cards must also refresh the stat cards.
    // FR: Le statut/progress des cartes doit aussi rafraîchir les stat cards.
    /*
     * EN: Model-level change hook (status/progress/message updates). QML
     *     bindings already refresh the list delegate, but the stat cards read
     *     values through JS helper calls, so they must be refreshed manually.
     * FR: Hook de changement au niveau du modèle (statut/progression/message).
     *     Les bindings QML rafraîchissent déjà le délégué de liste, mais les
     *     stat cards lisent leurs valeurs via des appels JS : elles doivent
     *     donc être rafraîchies manuellement.
     */
    Connections {
        target: buildQueue ? buildQueue.model : null
        function onDataChanged(topLeft, bottomRight, roles) {
            if (currentJobIndex >= 0)
                updateDisplayJob(currentJobIndex)
        }
    }

    // EN: Dynamically adds detected/added UE versions (e.g. 5.9).
    // FR: Ajoute dynamiquement les versions UE détectées/ajoutées (ex: 5.9).
    /*
     * EN: `revision` is a counter bumped by SettingsManager whenever the list
     *     of configured engine versions changes (Auto complete, Browse, delete,
     *     reset). Each bump rebuilds the UE chips model.
     * FR: `revision` est un compteur incrémenté par SettingsManager à chaque
     *     changement de la liste des versions de moteur configurées (Auto
     *     complete, Browse, suppression, reset). Chaque incrément reconstruit
     *     le modèle des chips UE.
     */
    Connections {
        target: settingsManager
        function onRevisionChanged() {
            syncEngineVersions()
        }
    }

    // ── EN: Select a job → fill the form ──────────────────────────
    // ── FR: Sélection d'un job → remplir le formulaire ────────────
    /*
     * EN: Selection handler: -1 clears the log filter and the form stays as-is;
     *     otherwise the job is loaded into every field and the checked state of
     *     each UE/platform chip is restored from the job's CSV lists.
     * FR: Handler de sélection : -1 efface le filtre du log et laisse le
     *     formulaire tel quel ; sinon le job est chargé dans chaque champ et
     *     l'état coché de chaque chip UE/platforme est restauré depuis les
     *     listes CSV du job.
     */
    onCurrentJobIndexChanged: {
        updateDisplayJob(currentJobIndex)
        if (currentJobIndex < 0) {
            logModel.clearFilter()
            return
        }

        var job = buildQueue.model.jobAt(currentJobIndex)
        if (!job)
            return

        logModel.setFilter(job.id)

        pluginName          = job.name
        pluginVersion       = job.version
        pluginFilePath.text = job.pluginPath
        pluginDistPath.text = job.distPath
        /*
         * EN: Combo indexes are derived from the string values stored in the
         *     model:
         *       buildProfile: 0 = Production, 1 = Debug;
         *       priority:     0 = Normal, 1 = High, 2 = Urgent.
         * FR: Les index des combos sont dérivés des valeurs texte du modèle :
         *       buildProfile : 0 = Production, 1 = Debug ;
         *       priority :     0 = Normal, 1 = High, 2 = Urgent.
         */
        buildProfileIndex   = (job.buildProfile === "Debug") ? 1 : 0
        priorityIndex       = (job.priority === "High") ? 1
                            : (job.priority === "Urgent") ? 2 : 0
        optFAB        = job.optFAB
        optZIP        = job.optZIP
        optCleanInter = job.optCleanInter
        optCleanBin   = job.optCleanBin
        optValidation = job.optValidation

        /*
         * EN: Restore chip states: the job stores versions/platforms as CSV
         *     strings, so membership is tested with indexOf against the model
         *     row value.
         * FR: Restaure l'état des chips : le job stocke versions/platformes en
         *     chaînes CSV, l'appartenance est donc testée avec indexOf sur la
         *     valeur de la ligne du modèle.
         */
        var vers  = job.ueVersions
        var plats = job.platforms
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked",
                vers.indexOf(ueVersions.get(i).ver) >= 0)
        for (var j = 0; j < platforms.count; j++)
            platforms.setProperty(j, "platChecked",
                plats.indexOf(platforms.get(j).plat) >= 0)
    }

    // ── EN: Deletion ──────────────────────────────────────────────
    // ── FR: Suppression ───────────────────────────────────────────
    /*
     * EN: Deletion is requested by the card's context menu, which only sets
     *     `pendingDeleteIndex` (a .ui.qml handler cannot call JS with blocks).
     *     This handler performs the real removal, clears the selection and
     *     resets the pending index.
     * FR: La suppression est demandée par le menu contextuel de la carte, qui
     *     ne fait que positionner `pendingDeleteIndex` (un handler .ui.qml ne
     *     peut pas exécuter de JS complexe). Ce handler effectue la vraie
     *     suppression, efface la sélection et remet l'index à -1.
     */
    onPendingDeleteIndexChanged: {
        if (pendingDeleteIndex < 0) return
        var job = buildQueue.model.jobAt(pendingDeleteIndex)
        if (job) buildQueue.removeJob(job.id)
        currentJobIndex    = -1
        pendingDeleteIndex = -1
    }

    // ── EN: Add / Save / Build buttons ────────────────────────────
    // ── FR: Boutons Add / Save / Build ────────────────────────────
    /*
     * EN: Primary and "Build now" actions emitted by ActionCenterButtons.
     *     - primaryActionRequested: update the selected editable job, or append
     *       a new job (then clear the identity fields but keep paths);
     *     - buildNowRequested: build the selected job, or create it on the fly
     *       when the form is not bound to an existing job.
     * FR: Actions primaires et « Build now » émises par ActionCenterButtons.
     *     - primaryActionRequested : met à jour le job éditable sélectionné, ou
     *       ajoute un nouveau job (puis vide les champs d'identité en gardant
     *       les chemins) ;
     *     - buildNowRequested : lance le job sélectionné, ou le crée à la volée
     *       quand le formulaire n'est lié à aucun job existant.
     */
    Connections {
        target: actionButtons

        function onPrimaryActionRequested() {
            var targets = collectTargets()
            if (!targets.valid)
                return

            if (viewingEditable) {
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (!job) return

                /*
                 * EN: updateJob returns true on success; the cards are then
                 *     refreshed and the selection cleared so the form returns to
                 *     "new job" mode.
                 * FR: updateJob renvoie true en cas de succès ; les cartes sont
                 *     alors rafraîchies et la sélection effacée pour revenir au
                 *     mode « nouveau job ».
                 */
                if (buildQueue.updateJob(
                        job.id,
                        pluginName, pluginVersion,
                        pluginFilePath.text, pluginDistPath.text,
                        targets.versions, targets.platforms,
                        buildProfileIndex === 0 ? "Production" : "Debug",
                        priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                        optFAB, optZIP, optCleanInter, optCleanBin, optValidation)) {
                    updateDisplayJob(currentJobIndex)
                    currentJobIndex = -1
                }
            } else {
                /*
                 * EN: Defaults are applied for display name/version; the paths
                 *     are intentionally kept after adding, so several UE
                 *     versions/platforms can be queued for the same plugin
                 *     without re-browsing.
                 * FR: Des valeurs par défaut sont appliquées au nom/à la
                 *     version ; les chemins sont volontairement conservés après
                 *     l'ajout afin de pouvoir mettre en file plusieurs
                 *     versions UE/platformes du même plugin sans re-parcourir.
                 */
                var newId = buildQueue.addJob(
                    pluginName !== "" ? pluginName : "Untitled",
                    pluginVersion !== "" ? pluginVersion : "1.0",
                    pluginFilePath.text, pluginDistPath.text,
                    targets.versions, targets.platforms,
                    buildProfileIndex === 0 ? "Production" : "Debug",
                    priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                    optFAB, optZIP, optCleanInter, optCleanBin, optValidation)

                if (newId !== "") {
                    pluginFilePath.text = ""
                    pluginDistPath.text = ""
                    pluginName    = ""
                    pluginVersion = ""
                }
            }
        }

        function onBuildNowRequested() {
            var targets = collectTargets()
            if (!targets.valid)
                return

            if (viewingJob) {
                /*
                 * EN: A specific job is selected: build exactly that one, even
                 *     if the form contains unsaved changes (read-only mode).
                 * FR: Un job précis est sélectionné : construire celui-là, même
                 *     si le formulaire contient des modifications non
                 *     enregistrées (mode lecture seule).
                 */
                var job = buildQueue.model.jobAt(currentJobIndex)
                if (job) buildQueue.buildNow(job.id)
                return
            }

            // EN: No job selected: create it then start immediately.
            // FR: Aucun job sélectionné : crée puis lance immédiatement.
            // EN: No job selected: append a new one and build it right away.
            // FR: Aucun job sélectionné : ajoute un nouveau job puis le lance
            //     immédiatement.
            var newId = buildQueue.addJob(
                pluginName !== "" ? pluginName : "Untitled",
                pluginVersion !== "" ? pluginVersion : "1.0",
                pluginFilePath.text, pluginDistPath.text,
                targets.versions, targets.platforms,
                buildProfileIndex === 0 ? "Production" : "Debug",
                priorityIndex === 0 ? "Normal" : priorityIndex === 1 ? "High" : "Urgent",
                optFAB, optZIP, optCleanInter, optCleanBin, optValidation)

            if (newId !== "")
                buildQueue.buildNow(newId)
        }
    }

    // ── EN: Clear log ─────────────────────────────────────────────
    // ── FR: Effacer le log ────────────────────────────────────────
    /*
     * EN: The log panel only emits the intent; the model (which owns the
     *     entries and the active job filter) is cleared here.
     * FR: Le panneau de log émet seulement l'intention ; le modèle (qui
     *     possède les entrées et le filtre de job actif) est vidé ici.
     */
    Connections {
        target: buildLog
        function onClearLogRequested() {
            logModel.clear()
        }
    }

    // ── EN: New job ───────────────────────────────────────────────
    // ── FR: Nouveau job ───────────────────────────────────────────
    /*
     * EN: Reset requested from File → New Job or Queue → Add. Clears identity
     *     and plugin path, restores the default output folder, checks the first
     *     UE version only and Win64+Linux, then resets both combos.
     * FR: Réinitialisation demandée par File → New Job ou Queue → Add. Efface
     *     l'identité et le chemin du plugin, restaure le dossier de sortie par
     *     défaut, ne coche que la première version UE ainsi que Win64+Linux,
     *     puis remet les deux combos à zéro.
     */
    onNewJobRequested: {
        currentJobIndex     = -1
        pluginFilePath.text = ""
        pluginDistPath.text = settingsManager ? settingsManager.defaultDistPath : ""
        pluginName    = ""
        pluginVersion = ""
        for (var i = 0; i < ueVersions.count; i++)
            ueVersions.setProperty(i, "versionChecked", i === 0)
        for (var j = 0; j < platforms.count; j++) {
            var p = platforms.get(j).plat
            platforms.setProperty(j, "platChecked", p === "Win64" || p === "Linux")
        }
        buildProfileIndex = 0
        priorityIndex     = 0
    }

    /*
     * EN: On startup, pre-fill the output folder from settings (only if empty)
     *     and build the UE version chips from the configured engines.
     * FR: Au démarrage, pré-remplit le dossier de sortie depuis les réglages
     *     (seulement s'il est vide) et construit les chips de versions UE
     *     depuis les moteurs configurés.
     */
    Component.onCompleted: {
        if (pluginDistPath.text === "" && settingsManager)
            pluginDistPath.text = settingsManager.defaultDistPath
        syncEngineVersions()
    }

    /*
     * EN: Rebuilds the `ueVersions` ListModel from SettingsManager while
     *     preserving the checked state of versions that already existed. This
     *     is what makes a newly detected engine (e.g. 5.9) appear as a new chip
     *     immediately, and what keeps user selections when the list is
     *     refreshed.
     * FR: Reconstruit le ListModel `ueVersions` depuis SettingsManager en
     *     préservant l'état coché des versions déjà présentes. C'est ce qui fait
     *     apparaître immédiatement un moteur nouvellement détecté (ex. 5.9)
     *     comme une nouvelle chip, et ce qui conserve les sélections lors d'un
     *     rafraîchissement.
     */
    function syncEngineVersions() {
        if (!settingsManager)
            return

        var configured = settingsManager.configuredVersions
        // EN: Snapshot of the current checked states, keyed by version string.
        // FR: Instantané des états cochés courants, indexé par chaîne de version.
        var checked = {}
        for (var i = 0; i < ueVersions.count; ++i)
            checked[ueVersions.get(i).ver] = ueVersions.get(i).versionChecked

        ueVersions.clear()
        for (var j = 0; j < configured.length; ++j) {
            var version = configured[j]
            /*
             * EN: A version that did not exist before defaults to unchecked
             *     (undefined !== true).
             * FR: Une version absente auparavant est décochée par défaut
             *     (undefined !== true).
             */
            ueVersions.append({
                ver: version,
                versionChecked: checked[version] === true
            })
        }
    }

    // ── EN: Helpers ───────────────────────────────────────────────
    // ── FR: Fonctions utilitaires ─────────────────────────────────
    /*
     * EN: Collects the checked UE versions and platforms and validates the
     *     minimum required inputs. Returns { valid, versions, platforms };
     *     on failure the arrays are empty and a warning is printed (the UI
     *     simply does nothing).
     * FR: Collecte les versions UE et plateformes cochées et valide les entrées
     *     minimales requises. Renvoie { valid, versions, platforms } ; en cas
     *     d'échec les tableaux sont vides et un avertissement est imprimé (l'UI
     *     ne fait simplement rien).
     */
    function collectTargets() {
        var vers = [], plats = []
        for (var a = 0; a < ueVersions.count; a++)
            if (ueVersions.get(a).versionChecked)
                vers.push(ueVersions.get(a).ver)
        for (var b = 0; b < platforms.count; b++)
            if (platforms.get(b).platChecked)
                plats.push(platforms.get(b).plat)

        if (vers.length === 0) {
            console.warn("No UE version selected")
            return { valid: false, versions: [], platforms: [] }
        }
        if (plats.length === 0) {
            console.warn("No platform selected")
            return { valid: false, versions: [], platforms: [] }
        }
        if (pluginFilePath.text === "") {
            console.warn("No plugin file selected")
            return { valid: false, versions: [], platforms: [] }
        }
        return { valid: true, versions: vers, platforms: plats }
    }

    // ── EN: displayJob* : feeds the stat cards ────────────────────
    // ── FR: displayJob* : alimente les stat cards ─────────────────
    /*
     * EN: Copies the job at `idx` into the displayJob* properties consumed by
     *     the stat cards. An invalid index clears every card field.
     * FR: Copie le job à l'index `idx` dans les propriétés displayJob*
     *     consommées par les stat cards. Un index invalide vide tous les champs
     *     des cartes.
     */
    function updateDisplayJob(idx) {
        if (idx < 0) {
            displayJobName = ""; displayJobStatus = ""
            displayJobProgress = 0; displayJobMessage = ""
            displayJobVersion = ""; displayJobBuildProfile = ""
            displayJobPriority = ""; displayJobPlatforms = ""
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
        // EN: The model exposes platforms as an array; the card expects text.
        // FR: Le modèle expose les plateformes sous forme de tableau ; la carte
        //     attend du texte.
        displayJobPlatforms    = j.platforms.join(",")
    }
}
