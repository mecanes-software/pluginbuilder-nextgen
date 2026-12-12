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

    Q_PROPERTY(BuildJobModel* model       READ model       CONSTANT)
    Q_PROPERTY(bool           running     READ running     NOTIFY runningChanged)
    Q_PROPERTY(int            activeCount READ activeCount NOTIFY activeCountChanged)

    Q_PROPERTY(int countBuilding READ countBuilding NOTIFY statsChanged)
    Q_PROPERTY(int countQueued   READ countQueued   NOTIFY statsChanged)
    Q_PROPERTY(int countDone     READ countDone     NOTIFY statsChanged)
    Q_PROPERTY(int countFailed   READ countFailed   NOTIFY statsChanged)

    //! True while the scheduler is holding back new starts.
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)

    //! How many builds may run at once. Mirrors the setting.
    Q_PROPERTY(int maxParallelJobs READ maxParallelJobs NOTIFY maxParallelJobsChanged)

public:
    explicit BuildQueue(SettingsManager *settings,
                        LogModel *logModel,
                        DiagnosticModel *diagnostics = nullptr,
                        QObject *parent = nullptr);
    ~BuildQueue() override;

    BuildJobModel* model()       const { return m_model; }
    bool           running()     const { return m_running; }
    int            activeCount() const { return m_activeCount; }
    bool           paused()      const;
    int            maxParallelJobs() const;

    int countBuilding() const { return countByStatus(QStringLiteral("building")); }
    int countQueued()   const { return countByStatus(QStringLiteral("queued"));   }
    int countDone()     const { return countByStatus(QStringLiteral("done"));     }
    int countFailed()   const { return countByStatus(QStringLiteral("failed"));   }

    // ══════════════════════════════════════════════════════════════
    //  Actions exposees au QML
    // ══════════════════════════════════════════════════════════════

    /*!
     * rief Cree un job et retourne son identifiant.
     *
     * L identifiant est rendu pour que l UI puisse enchainer immediatement
     * sur buildNow() : "Build now" sans job selectionne doit creer le job
     * puis le lancer, pas se contenter de l ajouter a la file.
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

    Q_INVOKABLE void removeJob(const QString &id);
    Q_INVOKABLE void clearAll();

    //! Queue every job whose status is "queued".
    Q_INVOKABLE void startQueue();

    //! Queue one job straight away, ahead of nothing in particular.
    Q_INVOKABLE void buildNow(const QString &id);

    //! Stop starting new tasks; running ones finish.
    Q_INVOKABLE void pauseQueue();

    //! Resume after pauseQueue().
    Q_INVOKABLE void resumeQueue();

    //! Cancel one job. Every other job keeps running.
    Q_INVOKABLE void cancelJob(const QString &id);

    //! Cancel everything, pending and running.
    Q_INVOKABLE void cancelAll();

    /*!
     * \brief True when this job can be edited.
     *
     * A job that is queued or finished may be edited; one that is currently
     * building may not, since its tasks already carry the old values.
     */
    Q_INVOKABLE bool isJobEditable(const QString &id) const;

    /*!
     * rief Ce qui empeche de lancer un build, une phrase par probleme.
     *
     * Retourne une liste vide quand tout est en place. Verifier depuis le
     * formulaire plutot qu apres creation du job permet de tout dire d un
     * coup, au lieu de laisser l utilisateur decouvrir les manques un par un.
     */
    Q_INVOKABLE QStringList validationProblems(const QString     &pluginPath,
                                               const QString     &distPath,
                                               const QStringList &ueVersions,
                                               const QStringList &platforms) const;

    //! Reveal a finished job's package or archive in the file manager.
    Q_INVOKABLE void openJobOutput(const QString &id) const;

    // ── Menu Data ─────────────────────────────────────────────────
    Q_INVOKABLE bool exportJobs(const QString &filePath);
    Q_INVOKABLE bool importJobs(const QString &filePath);

    // ── Menu Tools ────────────────────────────────────────────────
    Q_INVOKABLE QString logsFolder() const;
    Q_INVOKABLE void    openLogsFolder();

    /*!
     * \brief Delete every build log, and report how many files went.
     *
     * A log still being written by a running build is kept: deleting it would
     * not stop the build, only lose its log.
     */
    Q_INVOKABLE int     clearLogs();

    //! Point the writer at the configured folder, and tell QML about it.
    void applyLogsDirectory();

    //! Ouvre le fichier journal complet du job dans l editeur par defaut.
    Q_INVOKABLE void    openJobLogFile(const QString &id) const;

signals:
    //! The logs folder moved, so anything showing it must re-read it.
    void logsFolderChanged();

    void runningChanged();
    void activeCountChanged();
    void pausedChanged();
    void maxParallelJobsChanged();

    void jobAdded     (const QString &id);
    void jobRemoved   (const QString &id);
    void jobUpdated   (const QString &id);
    void buildStarted (const QString &id);
    void buildFinished(const QString &id, bool success);
    void errorOccurred(const QString &message);

    void statsChanged();

private:
    // ── Scheduler callbacks ───────────────────────────────────────
    void onTaskStarted (const pb::BuildTask &task);
    void onTaskProgress(const QString &taskId, int percent);
    void onTaskLog     (const QString &taskId, pb::LogLevel level, const QString &message);
    void onTaskFinished(const pb::ITaskRunner::Result &result);
    void onSchedulerIdle();

    /*!
     * \brief Turn a job into one task per Unreal Engine version.
     *
     * All selected platforms go into a single task per version: UAT compiles
     * the shared modules once and packages them together, which is both
     * faster and the layout FAB expects.
     *
     * \param error Filled when the job cannot be turned into runnable tasks.
     */
    QList<pb::BuildTask> planTasks(BuildJob *job, QString *error) const;

    //! Queue \a job for execution. Returns false and reports why on failure.
    bool submit(BuildJob *job);

    //! Push the aggregate state of \a jobId onto its BuildJob.
    void syncJobFromExecution(const QString &jobId);

    //! Recompute running/activeCount from the scheduler.
    void refreshActivity();

    void persistAsync();

    int countByStatus(const QString &status) const;

    //! Owning job id for a task id, or empty.
    QString jobIdForTask(const QString &taskId) const;

    BuildJobModel   *m_model    { nullptr };
    JobStorage      *m_storage  { nullptr };
    SettingsManager *m_settings { nullptr };
    LogModel        *m_logModel { nullptr };
    // Erreurs de compilation extraites du flot de lignes : sans elles,
    // les seules lignes utiles restent noyees dans le journal brut.
    DiagnosticModel *m_diagnostics { nullptr };

    pb::ProcessTaskRunnerFactory m_runnerFactory;
    pb::TaskScheduler           *m_scheduler { nullptr };

    // Journal complet sur disque : le modele en memoire est plafonne et
    // perd les premieres lignes, justement la ou se trouve la premiere
    // erreur.
    pb::JobLogWriter            *m_logWriter { nullptr };

    //! jobId -> aggregate of that job's tasks.
    QHash<QString, pb::JobExecution> m_executions;

    //! taskId -> jobId, so a runner signal can be routed back to its job.
    QHash<QString, QString> m_taskToJob;

    bool m_running     { false };
    int  m_activeCount { 0 };
};

#endif // BUILDQUEUE_H
