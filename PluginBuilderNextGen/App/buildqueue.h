#ifndef BUILDQUEUE_H
#define BUILDQUEUE_H

#include "App/buildjobmodel.h"
#include "App/diagnosticmodel.h"
#include "App/logmodel.h"
#include "core/exec/ProcessTaskRunner.h"
#include "core/exec/TaskScheduler.h"
#include "core/io/JobLogWriter.h"
#include "core/model/JobExecution.h"

#include <QHash>
#include <QObject>

class JobStorage;
class SettingsManager;

/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildQueue — Facade exposee au QML
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: The QML-facing facade. Its public surface is unchanged from the
 *      previous version -- App.qml and MainScreen.qml call exactly the same
 *      methods -- but the machinery underneath is now PbCore: a TaskScheduler
 *      running several ProcessTaskRunners at once, and one JobExecution per
 *      job aggregating its tasks.
 *
 *      What that changes in practice:
 *        - Builds actually run in parallel. Two plugins compile side by side
 *          (EOS 5.4 and ASA 5.4), and the next queued task takes the first
 *          slot that frees up (EOS 5.5).
 *        - A job is only "done" once every one of its engine versions is,
 *          instead of flipping as soon as the first finished.
 *        - Cancelling one job leaves the others running, and reports the job
 *          as cancelled rather than failed.
 *        - Packaging (clean, zip) finally happens; the five options stored per
 *          job used to be persisted and then ignored.
 *
 *  FR: La facade cote QML. Sa surface publique est inchangee par rapport a la
 *      version precedente -- App.qml et MainScreen.qml appellent exactement
 *      les memes methodes -- mais la mecanique en dessous est desormais
 *      PbCore : un TaskScheduler qui fait tourner plusieurs ProcessTaskRunner
 *      simultanement, et un JobExecution par job qui agrege ses taches.
 *
 *      Ce que cela change concretement :
 *        - Les builds tournent reellement en parallele. Deux plugins
 *          compilent cote a cote (EOS 5.4 et ASA 5.4), et la tache suivante
 *          prend le premier emplacement libere (EOS 5.5).
 *        - Un job n est "done" qu une fois toutes ses versions d engine
 *          terminees, au lieu de basculer des la fin de la premiere.
 *        - Annuler un job laisse les autres tourner, et le rapporte comme
 *          annule plutot qu en echec.
 *        - Le packaging (nettoyage, zip) a enfin lieu ; les cinq options
 *          stockees par job etaient jusqu ici persistees puis ignorees.
 * ════════════════════════════════════════════════════════════════════
 */
class BuildQueue : public QObject
{
    Q_OBJECT

    /**
     * @brief EN: Model that owns and exposes every build job to QML.
     *        FR: Modèle qui possède et expose chaque job de build au QML.
     *
     * EN: Bound in QML as "buildQueue.model", which replaces the old pluginsInfo ListModel.
     * FR: Lié dans le QML via "buildQueue.model", qui remplace l'ancien ListModel pluginsInfo.
     */
    Q_PROPERTY(BuildJobModel* model READ model CONSTANT) ///< EN: Job list model, constant. / FR: Modèle de liste des jobs, constant.
    Q_PROPERTY(bool running READ running NOTIFY runningChanged) ///< EN: True while the scheduler has work. / FR: Vrai tant que l'ordonnanceur a du travail.
    Q_PROPERTY(int activeCount READ activeCount NOTIFY activeCountChanged) ///< EN: Number of tasks running right now. / FR: Nombre de tâches en cours d'exécution.

    Q_PROPERTY(int countBuilding READ countBuilding NOTIFY statsChanged) ///< EN: Jobs currently building. / FR: Jobs en cours de build.
    Q_PROPERTY(int countQueued READ countQueued NOTIFY statsChanged) ///< EN: Jobs waiting in the queue. / FR: Jobs en attente dans la file.
    Q_PROPERTY(int countDone READ countDone NOTIFY statsChanged) ///< EN: Jobs that finished successfully. / FR: Jobs terminés avec succès.
    Q_PROPERTY(int countFailed READ countFailed NOTIFY statsChanged) ///< EN: Failed and partially failed jobs. / FR: Jobs en échec ou partiellement en échec.

    //! EN: True while the scheduler is holding back new starts. / FR: Vrai tant que l'ordonnanceur retient les nouveaux démarrages.
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)

    //! EN: How many builds may run at once. Mirrors the setting. / FR: Combien de builds peuvent tourner à la fois. Reflète le réglage.
    Q_PROPERTY(int maxParallelJobs READ maxParallelJobs NOTIFY maxParallelJobsChanged)

public:
    /**
     * @brief EN: Wires the whole build machinery around the given services.
     *        FR: Câble toute la mécanique de build autour des services fournis.
     *
     * EN: Creates the job model, the storage and the log writer, applies the configured
     *     logs folder, installs the scheduler with the configured parallelism and retry
     *     delay, then reloads the persisted jobs.
     * FR: Crée le modèle de jobs, le stockage et l'écrivain de journaux, applique le dossier
     *     de logs configuré, installe l'ordonnanceur avec le parallélisme et le délai de
     *     reprise configurés, puis recharge les jobs persistés.
     *
     * @param settings EN: Application settings; may be null, defaults are then used. / FR: Réglages de l'application ; peut être nul, des valeurs par défaut sont alors utilisées.
     * @param logModel EN: In-memory log model fed by every task. / FR: Modèle de journal en mémoire alimenté par chaque tâche.
     * @param diagnostics EN: Optional compiler diagnostic collector. / FR: Collecteur optionnel de diagnostics compilateur.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit BuildQueue(SettingsManager *settings,
                        LogModel *logModel,
                        DiagnosticModel *diagnostics = nullptr,
                        QObject *parent = nullptr);
    /**
     * @brief EN: Detaches the scheduler and cancels everything before teardown.
     *        FR: Détache l'ordonnanceur et annule tout avant la destruction.
     */
    ~BuildQueue() override;

    /// @brief EN: Returns the QML-facing job list model. / FR: Retourne le modèle de jobs exposé au QML.
    BuildJobModel* model()       const { return m_model; }
    /// @brief EN: True while at least one task is queued or running. / FR: Vrai tant qu'au moins une tâche est en file ou en cours.
    bool           running()     const { return m_running; }
    /// @brief EN: Number of tasks currently executing. / FR: Nombre de tâches en cours d'exécution.
    int            activeCount() const { return m_activeCount; }
    /// @brief EN: True while the scheduler refuses to start new tasks. / FR: Vrai tant que l'ordonnanceur refuse de démarrer de nouvelles tâches.
    bool           paused()      const;
    /// @brief EN: Configured parallelism, as applied to the scheduler. / FR: Parallélisme configuré, tel qu'appliqué à l'ordonnanceur.
    int            maxParallelJobs() const;

    /// @brief EN: Number of jobs whose status is "building". / FR: Nombre de jobs dont le statut est "building".
    int countBuilding() const { return countByStatus(QStringLiteral("building")); }
    /// @brief EN: Number of jobs whose status is "queued". / FR: Nombre de jobs dont le statut est "queued".
    int countQueued()   const { return countByStatus(QStringLiteral("queued"));   }
    /// @brief EN: Number of jobs whose status is "done". / FR: Nombre de jobs dont le statut est "done".
    int countDone()     const { return countByStatus(QStringLiteral("done"));     }
    /// @brief EN: Number of jobs whose status is "failed" or "partial". / FR: Nombre de jobs dont le statut est "failed" ou "partial".
    int countFailed()   const { return countByStatus(QStringLiteral("failed"));   }

    // ══════════════════════════════════════════════════════════════
    //  EN: Actions exposed to QML
    //  FR: Actions exposées au QML
    // ══════════════════════════════════════════════════════════════

    /**
     * @brief EN: Creates a job and returns its identifier.
     *        FR: Crée un job et retourne son identifiant.
     *
     * EN: The identifier is returned so the UI can chain straight into buildNow():
     *     "Build now" with no job selected must create the job and start it, not merely
     *     append it to the queue.
     * FR: L'identifiant est rendu pour que l'UI puisse enchainer immediatement
     *     sur buildNow() : "Build now" sans job selectionne doit creer le job
     *     puis le lancer, pas se contenter de l ajouter a la file.
     *
     * @param name EN: Display name of the job. / FR: Nom affiché du job.
     * @param version EN: Plugin version string. / FR: Chaîne de version du plugin.
     * @param pluginPath EN: Path of the .uplugin file. / FR: Chemin du fichier .uplugin.
     * @param distPath EN: Output folder; empty falls back to the configured default. / FR: Dossier de sortie ; vide utilise le défaut configuré.
     * @param ueVersions EN: UE versions to compile. / FR: Versions UE à compiler.
     * @param platforms EN: Target platforms. / FR: Plateformes cibles.
     * @param buildProfile EN: UBT profile key ("Production"/"Debug"). / FR: Clé de profil UBT ("Production"/"Debug").
     * @param priority EN: Queue priority key. / FR: Clé de priorité dans la file.
     * @param optFAB EN: Enable the FAB preset. / FR: Active le preset FAB.
     * @param optZIP EN: Enable ZIP packaging. / FR: Active le packaging ZIP.
     * @param optCleanInter EN: Clean Intermediate before building. / FR: Nettoie Intermediate avant le build.
     * @param optCleanBin EN: Clean Binaries before building. / FR: Nettoie Binaries avant le build.
     * @param optValidation EN: Validate the produced package. / FR: Valide le paquet produit.
     * @return EN: UUID of the newly created job. / FR: UUID du job nouvellement créé.
     */
    Q_INVOKABLE QString addJob(
        const QString     &name,
        const QString     &version,
        const QString     &pluginPath,
        const QString     &distPath,
        const QStringList &ueVersions,
        const QStringList &platforms,
        const QString     &buildProfile,
        const QString     &priority,
        bool optFAB, bool optZIP,
        bool optCleanInter, bool optCleanBin, bool optValidation);

    /**
     * @brief EN: Applies edited values to an existing job.
     *        FR: Applique des valeurs modifiées à un job existant.
     *
     * EN: Refused while the job is building, because its tasks already carry the old
     *     values; an errorOccurred() signal explains why.
     * FR: Refusé pendant le build du job, car ses tâches portent déjà les anciennes
     *     valeurs ; un signal errorOccurred() en explique la raison.
     *
     * @param id EN: UUID of the job to edit. / FR: UUID du job à modifier.
     * @param name EN: New display name. / FR: Nouveau nom affiché.
     * @param version EN: New plugin version. / FR: Nouvelle version du plugin.
     * @param pluginPath EN: New .uplugin path. / FR: Nouveau chemin du .uplugin.
     * @param distPath EN: New output folder. / FR: Nouveau dossier de sortie.
     * @param ueVersions EN: New UE version list. / FR: Nouvelle liste de versions UE.
     * @param platforms EN: New platform list. / FR: Nouvelle liste de plateformes.
     * @param buildProfile EN: New build profile. / FR: Nouveau profil de build.
     * @param priority EN: New priority. / FR: Nouvelle priorité.
     * @param optFAB EN: New FAB flag. / FR: Nouveau drapeau FAB.
     * @param optZIP EN: New ZIP flag. / FR: Nouveau drapeau ZIP.
     * @param optCleanInter EN: New Intermediate cleanup flag. / FR: Nouveau drapeau de nettoyage d'Intermediate.
     * @param optCleanBin EN: New Binaries cleanup flag. / FR: Nouveau drapeau de nettoyage de Binaries.
     * @param optValidation EN: New validation flag. / FR: Nouveau drapeau de validation.
     */
    Q_INVOKABLE void updateJob(
        const QString     &id,
        const QString     &name,
        const QString     &version,
        const QString     &pluginPath,
        const QString     &distPath,
        const QStringList &ueVersions,
        const QStringList &platforms,
        const QString     &buildProfile,
        const QString     &priority,
        bool optFAB, bool optZIP,
        bool optCleanInter, bool optCleanBin, bool optValidation);
    /// @brief EN: Cancels the job's tasks and removes it from the queue. / FR: Annule les tâches du job et le retire de la file.
    Q_INVOKABLE void removeJob(const QString &id);
    /// @brief EN: Cancels everything and empties the job list and the logs. / FR: Annule tout et vide la liste des jobs ainsi que les journaux.
    Q_INVOKABLE void clearAll();

    /// @brief EN: Queues every job whose status is "queued" and resumes a paused queue. / FR: Met en file chaque job dont le statut est "queued" et relance une file en pause.
    Q_INVOKABLE void startQueue();

    /// @brief EN: Submits one job straight away, regardless of its position. / FR: Soumet immédiatement un job, quelle que soit sa position.
    Q_INVOKABLE void buildNow(const QString &id);

    /// @brief EN: Stops starting new tasks; running ones finish normally. / FR: Arrête de démarrer de nouvelles tâches ; celles en cours se terminent normalement.
    Q_INVOKABLE void pauseQueue();

    /// @brief EN: Resumes task starts after pauseQueue(). / FR: Reprend les démarrages de tâches après pauseQueue().
    Q_INVOKABLE void resumeQueue();

    /// @brief EN: Cancels one job. Every other job keeps running. / FR: Annule un job. Tous les autres jobs continuent de tourner.
    Q_INVOKABLE void cancelJob(const QString &id);

    /// @brief EN: Cancels everything, pending and running. / FR: Annule tout, en attente comme en cours.
    Q_INVOKABLE void cancelAll();

    /**
     * @brief EN: True when this job can be edited.
     *        FR: Vrai lorsque ce job peut être modifié.
     *
     * EN: A job that is queued or finished may be edited; one that is currently
     *     building may not, since its tasks already carry the old values.
     * FR: Un job en file ou terminé peut être modifié ; un job en cours de build ne le
     *     peut pas, car ses tâches portent déjà les anciennes valeurs.
     *
     * @param id EN: UUID of the job to test. / FR: UUID du job à tester.
     * @return EN: true when the job exists and is not building. / FR: true si le job existe et n'est pas en cours de build.
     */
    Q_INVOKABLE bool isJobEditable(const QString &id) const;

    /**
     * @brief EN: What prevents a build from starting, one sentence per problem.
     *        FR: Ce qui empêche de lancer un build, une phrase par problème.
     *
     * EN: An empty list means everything is in place. Checking from the form rather than
     *     after the job is created reports every problem at once, instead of letting the
     *     user discover the gaps one by one.
     * FR: Retourne une liste vide quand tout est en place. Verifier depuis le
     *     formulaire plutot qu apres creation du job permet de tout dire d un
     *     coup, au lieu de laisser l utilisateur decouvrir les manques un par un.
     *
     * @param pluginPath EN: .uplugin path to validate. / FR: Chemin du .uplugin à valider.
     * @param distPath EN: Output folder; empty falls back to the default. / FR: Dossier de sortie ; vide utilise le défaut.
     * @param ueVersions EN: Selected UE versions. / FR: Versions UE sélectionnées.
     * @param platforms EN: Selected target platforms. / FR: Plateformes cibles sélectionnées.
     * @return EN: One human-readable sentence per problem, empty when valid. / FR: Une phrase lisible par problème, vide si tout est valide.
     */
    Q_INVOKABLE QStringList validationProblems(const QString     &pluginPath,
                                               const QString     &distPath,
                                               const QStringList &ueVersions,
                                               const QStringList &platforms) const;
    /// @brief EN: Reveals a finished job's package or archive in the file manager. / FR: Révèle le paquet ou l'archive d'un job terminé dans le gestionnaire de fichiers.
    Q_INVOKABLE void openJobOutput(const QString &id) const;

    // ── EN: Menu Data / FR: Menu Data ─────────────────────────────
    /// @brief EN: Writes the whole queue to a user-chosen JSON file. / FR: Écrit toute la file dans un fichier JSON choisi par l'utilisateur.
    Q_INVOKABLE bool exportJobs(const QString &filePath);
    /// @brief EN: Replaces the queue with the content of a JSON file. / FR: Remplace la file par le contenu d'un fichier JSON.
    Q_INVOKABLE bool importJobs(const QString &filePath);

    // ── EN: Menu Tools / FR: Menu Tools ───────────────────────────
    /// @brief EN: Folder where the full per-job logs are written. / FR: Dossier où sont écrits les journaux complets par job.
    Q_INVOKABLE QString logsFolder() const;
    /// @brief EN: Opens the logs folder in the file manager, creating it if needed. / FR: Ouvre le dossier des journaux dans le gestionnaire de fichiers, en le créant si besoin.
    Q_INVOKABLE void    openLogsFolder();

    /**
     * @brief EN: Deletes every build log and reports how many files were removed.
     *        FR: Supprime tous les journaux de build et indique combien de fichiers ont été retirés.
     *
     * EN: A log still being written by a running build is kept: deleting it would not stop
     *     the build, only lose its log.
     * FR: Un journal encore en cours d'écriture par un build actif est conservé : le
     *     supprimer n'arrêterait pas le build, cela ne ferait que perdre son journal.
     *
     * @return EN: Number of log files actually deleted. / FR: Nombre de fichiers de journal réellement supprimés.
     */
    Q_INVOKABLE int     clearLogs();
    /// @brief EN: Points the writer at the configured folder and notifies QML. / FR: Pointe l'écrivain vers le dossier configuré et notifie le QML.
    void applyLogsDirectory();

    //! EN: Opens the job's full log file in the default editor. / FR: Ouvre le fichier journal complet du job dans l editeur par defaut.
    Q_INVOKABLE void    openJobLogFile(const QString &id) const;

signals:
    //! EN: The logs folder moved, so anything displaying it must re-read it. / FR: Le dossier des journaux a changé, tout affichage doit le relire.
    void logsFolderChanged();

    /// @brief EN: Emitted when the running flag flips. / FR: Émis lorsque l'indicateur running bascule.
    void runningChanged();
    /// @brief EN: Emitted when the number of active tasks changes. / FR: Émis lorsque le nombre de tâches actives change.
    void activeCountChanged();
    /// @brief EN: Emitted when the queue is paused or resumed. / FR: Émis lorsque la file est mise en pause ou relancée.
    void pausedChanged();
    /// @brief EN: Emitted when the parallelism setting changes. / FR: Émis lorsque le réglage de parallélisme change.
    void maxParallelJobsChanged();

    /// @brief EN: Emitted after a job is appended; carries its UUID. / FR: Émis après l'ajout d'un job ; porte son UUID.
    void jobAdded     (const QString &id);
    /// @brief EN: Emitted after a job is removed; carries its UUID. / FR: Émis après le retrait d'un job ; porte son UUID.
    void jobRemoved   (const QString &id);
    /// @brief EN: Emitted after a job's editable fields change. / FR: Émis après modification des champs éditables d'un job.
    void jobUpdated   (const QString &id);
    /// @brief EN: Emitted when one of a job's tasks starts. / FR: Émis lorsqu'une des tâches d'un job démarre.
    void buildStarted (const QString &id);
    /// @brief EN: Emitted once every task of a job is finished. / FR: Émis une fois toutes les tâches d'un job terminées.
    void buildFinished(const QString &id, bool success);
    /// @brief EN: Emitted for a validation or submission failure. / FR: Émis pour un échec de validation ou de soumission.
    void errorOccurred(const QString &message);

    /// @brief EN: Emitted whenever one of the count* properties may have changed. / FR: Émis dès qu'une des propriétés count* a pu changer.
    void statsChanged();

private:
    // ── EN: Scheduler callbacks / FR: Rappels de l'ordonnanceur ────
    /// @brief EN: Marks the job as building and opens its log file on the first task. / FR: Marque le job comme en build et ouvre son journal à la première tâche.
    void onTaskStarted (const pb::BuildTask &task);
    /// @brief EN: Forwards one task's progress to the aggregate of its job. / FR: Transmet la progression d'une tâche à l'agrégat de son job.
    void onTaskProgress(const QString &taskId, int percent);
    /// @brief EN: Mirrors a task log line into the in-memory model, the file and the diagnostics. / FR: Recopie une ligne de journal de tâche dans le modèle, le fichier et les diagnostics.
    void onTaskLog     (const QString &taskId, pb::LogLevel level, const QString &message);
    /// @brief EN: Records a task outcome and updates the aggregate job state. / FR: Enregistre le résultat d'une tâche et met à jour l'état agrégé du job.
    void onTaskFinished(const pb::ITaskRunner::Result &result);
    /// @brief EN: Refreshes the activity flags when the scheduler becomes idle. / FR: Rafraîchit les indicateurs d'activité lorsque l'ordonnanceur devient inactif.
    void onSchedulerIdle();

    /**
     * @brief EN: Turns a job into one task per Unreal Engine version.
     *        FR: Transforme un job en une tâche par version d'Unreal Engine.
     *
     * EN: All selected platforms go into a single task per version: UAT compiles
     *     the shared modules once and packages them together, which is both
     *     faster and the layout FAB expects.
     * FR: Toutes les plateformes sélectionnées vont dans une seule tâche par version :
     *     UAT compile les modules partagés une fois et les empaquette ensemble, ce qui
     *     est à la fois plus rapide et conforme à la disposition attendue par FAB.
     *
     * @param job EN: Job to plan; a null pointer yields an empty list. / FR: Job à planifier ; un pointeur nul donne une liste vide.
     * @param error EN: Filled when the job cannot be turned into runnable tasks. / FR: Rempli lorsque le job ne peut pas être transformé en tâches exécutables.
     * @return EN: The tasks to enqueue, possibly empty on error. / FR: Les tâches à mettre en file, éventuellement vides en cas d'erreur.
     */
    QList<pb::BuildTask> planTasks(BuildJob *job, QString *error) const;

    //! EN: Queues a job for execution. Returns false and reports why on failure. / FR: Met un job en file d'exécution. Retourne false et explique pourquoi en cas d'échec.
    bool submit(BuildJob *job);

    //! EN: Pushes the aggregate state of a job onto its BuildJob. / FR: Recopie l'état agrégé d'un job sur son BuildJob.
    void syncJobFromExecution(const QString &jobId);

    //! EN: Recomputes running and activeCount from the scheduler. / FR: Recalcule running et activeCount depuis l'ordonnanceur.
    void refreshActivity();

    /// @brief EN: Schedules a debounced save of the queue through JobStorage. / FR: Programme une sauvegarde différée de la file via JobStorage.
    void persistAsync();

    /// @brief EN: Counts jobs matching a status; "partial" counts as "failed". / FR: Compte les jobs d'un statut ; "partial" compte comme "failed".
    int countByStatus(const QString &status) const;

    //! EN: Owning job id for a task id, or an empty string. / FR: Id du job propriétaire d'une tâche, ou chaîne vide.
    QString jobIdForTask(const QString &taskId) const;

    BuildJobModel   *m_model    { nullptr };  ///< EN: Job list exposed to QML. / FR: Liste des jobs exposée au QML.
    JobStorage      *m_storage  { nullptr };  ///< EN: JSON persistence for the queue. / FR: Persistance JSON de la file.
    SettingsManager *m_settings { nullptr };  ///< EN: Source of engine paths and defaults. / FR: Source des chemins d'engine et des défauts.
    LogModel        *m_logModel { nullptr };  ///< EN: In-memory log lines shown in QML. / FR: Lignes de journal en mémoire affichées dans le QML.
    // EN: Compiler errors extracted from the line stream: without them, the only
    //     useful lines stay buried in the raw log.
    // FR: Erreurs de compilation extraites du flot de lignes : sans elles,
    //     les seules lignes utiles restent noyees dans le journal brut.
    DiagnosticModel *m_diagnostics { nullptr }; ///< EN: Parsed compiler diagnostics, may be null. / FR: Diagnostics compilateur analysés, peut être nul.

    pb::ProcessTaskRunnerFactory m_runnerFactory; ///< EN: Factory producing one runner per task. / FR: Fabrique produisant un runner par tâche.
    pb::TaskScheduler           *m_scheduler { nullptr }; ///< EN: PbCore scheduler running the tasks. / FR: Ordonnanceur PbCore qui exécute les tâches.

    // EN: Full log on disk: the in-memory model is capped and drops the first
    //     lines, precisely where the first error sits.
    // FR: Journal complet sur disque : le modele en memoire est plafonne et
    //     perd les premieres lignes, justement la ou se trouve la premiere
    //     erreur.
    pb::JobLogWriter            *m_logWriter { nullptr }; ///< EN: Unbounded per-job log writer. / FR: Écrivain de journaux par job, sans plafond.

    //! EN: jobId -> aggregate of that job's tasks. / FR: jobId -> agrégat des tâches de ce job.
    QHash<QString, pb::JobExecution> m_executions;

    //! EN: taskId -> jobId, so a runner signal can be routed back to its job. / FR: taskId -> jobId, pour router un signal de runner vers son job.
    QHash<QString, QString> m_taskToJob;

    bool m_running     { false }; ///< EN: Mirrors "the scheduler has work". / FR: Reflète « l'ordonnanceur a du travail ».
    int  m_activeCount { 0 };     ///< EN: Last known number of active tasks. / FR: Dernier nombre connu de tâches actives.
};

#endif // BUILDQUEUE_H
