#include "buildqueue.h"

#include "buildjob.h"
#include "jobstorage.h"
#include "settingsmanager.h"

#include "core/config/PlatformSupport.h"
#include "core/config/UnrealInstallRegistry.h"
#include "core/post/PostBuildPipeline.h"
#include "core/model/BuildTypes.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

using namespace pb;

// ── EN: Construction / FR: Construction ───────────────────────────────────

/**
 * @brief EN: Builds the facade and wires it to PbCore's scheduler, storage and log writer.
 *        FR: Construit la façade et la câble à l'ordonnanceur PbCore, au stockage et à l'écrivain de journaux.
 *
 * EN: The QML surface is unchanged; underneath, every job becomes a set of BuildTasks run by
 *     a TaskScheduler, and each job's tasks are aggregated into a JobExecution. This is what
 *     makes parallel builds, per-job completion and real cancellation possible.
 * FR: La surface QML est inchangée ; en dessous, chaque job devient un ensemble de BuildTasks
 *     exécutées par un TaskScheduler, et les tâches d'un job sont agrégées dans une
 *     JobExecution. C'est ce qui rend possibles les builds parallèles, l'achèvement par job
 *     et une annulation réelle.
 *
 * @param settings EN: Settings used for paths, logs and parallelism. / FR: Réglages utilisés pour les chemins, les logs et le parallélisme.
 * @param logModel EN: Log model fed by all tasks. / FR: Modèle de journal alimenté par toutes les tâches.
 * @param diagnostics EN: Optional compiler diagnostic collector. / FR: Collecteur optionnel de diagnostics compilateur.
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
BuildQueue::BuildQueue(SettingsManager *settings, LogModel *logModel,
                       DiagnosticModel *diagnostics, QObject *parent)
    : QObject{parent}
    , m_settings{settings}
    , m_logModel{logModel}
    , m_diagnostics{diagnostics}
{
    m_model   = new BuildJobModel(this);
    m_storage = new JobStorage(this);

    m_logWriter = new JobLogWriter(this);

    // EN: The location is configurable: it is followed at startup and on every
    //     change. Logs already written stay where they are -- moving them under
    //     the user's feet would be a surprise, and a chance to lose them.
    // FR: L emplacement est reglable : on le suit au demarrage et a chaque
    // changement. Les journaux deja ecrits restent ou ils sont -- les
    // deplacer sous les pieds de l utilisateur serait une surprise, et une
    // occasion d en perdre.
    applyLogsDirectory();
    if (settings) {
        connect(settings, &SettingsManager::logsPathChanged,
                this, &BuildQueue::applyLogsDirectory);
    }

    // EN: Logs of old builds interest nobody anymore and the folder would grow forever.
    // FR: Les journaux de builds anciens n interessent plus personne et le dossier
    // grossirait indefiniment.
    m_logWriter->pruneOlderThan(30);

    m_scheduler = new TaskScheduler(&m_runnerFactory, this);
    m_scheduler->setMaxParallel(settings ? settings->maxParallelJobs() : 1);

    // EN: Replaying a build that lost the race for UnrealBuildTool's shared
    //     rules files takes a full run, so it is worth waiting long enough for
    //     the other build to be well past that window. Twenty seconds is a
    //     little more than the time UAT needs to reach its first compile.
    // FR: Rejouer un build qui a perdu la course aux fichiers de regles partages
    //     d UnrealBuildTool demande une execution complete : il vaut donc la peine
    //     d attendre que l autre build ait depasse cette fenetre. Vingt secondes
    //     est un peu plus que le temps dont UAT a besoin pour atteindre sa
    //     premiere compilation.
    m_scheduler->setRetryDelayMs(20000);

    connect(m_scheduler, &TaskScheduler::taskStarted,  this, &BuildQueue::onTaskStarted);
    connect(m_scheduler, &TaskScheduler::taskProgress, this, &BuildQueue::onTaskProgress);
    connect(m_scheduler, &TaskScheduler::taskLog,      this, &BuildQueue::onTaskLog);
    connect(m_scheduler, &TaskScheduler::taskFinished, this, &BuildQueue::onTaskFinished);
    connect(m_scheduler, &TaskScheduler::idle,         this, &BuildQueue::onSchedulerIdle);

    connect(m_scheduler, &TaskScheduler::activeCountChanged,
            this, &BuildQueue::refreshActivity);

    if (settings) {
        // EN: Changing the limit takes effect on the running queue immediately.
        // FR: Changer la limite prend effet immédiatement sur la file en cours.
        connect(settings, &SettingsManager::maxParallelJobsChanged, this, [this]() {
            m_scheduler->setMaxParallel(m_settings->maxParallelJobs());
            emit maxParallelJobsChanged();
        });
    }

    m_storage->load(m_model);
}

/**
 * @brief EN: Detaches the scheduler before teardown and cancels every remaining task.
 *        FR: Détache l'ordonnanceur avant la destruction et annule toute tâche restante.
 */
BuildQueue::~BuildQueue()
{
    // EN: Detach before teardown: a runner finishing during destruction must not
    //     call back into a half-destroyed queue.
    // FR: On detache avant la destruction : un runner qui se termine pendant la
    //     destruction ne doit pas rappeler une queue a moitie detruite.
    if (m_scheduler) {
        m_scheduler->disconnect(this);
        m_scheduler->cancelAll();
    }
}

/// @brief EN: Returns the scheduler's paused flag, false when there is no scheduler. / FR: Retourne l'indicateur de pause de l'ordonnanceur, false s'il n'y en a pas.
bool BuildQueue::paused() const
{
    return m_scheduler && m_scheduler->isPaused();
}

/// @brief EN: Returns the effective parallelism, 1 when there is no scheduler. / FR: Retourne le parallélisme effectif, 1 s'il n'y a pas d'ordonnanceur.
int BuildQueue::maxParallelJobs() const
{
    return m_scheduler ? m_scheduler->maxParallel() : 1;
}

/**
 * @brief EN: Counts the jobs matching a status, folding "partial" into "failed".
 *        FR: Compte les jobs correspondant à un statut, en assimilant "partial" à "failed".
 *
 * EN: A partial job reads as a failure in the summary counters: something did not ship,
 *     and that is what the user needs to notice.
 * FR: Un job partiel compte comme un échec dans les compteurs de synthèse : quelque chose
 *     n'a pas été livré, et c'est ce que l'utilisateur doit remarquer.
 *
 * @param status EN: Status key to match ("building", "queued", "done", "failed"). / FR: Clé de statut à comparer ("building", "queued", "done", "failed").
 * @return EN: The number of matching jobs. / FR: Le nombre de jobs correspondants.
 */
int BuildQueue::countByStatus(const QString &status) const
{
    int n = 0;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        const BuildJob *job = m_model->jobAt(i);
        if (!job)
            continue;
        // EN: "partial" reads as a failure in the summary counters: something did
        //     not ship, and that is what the user needs to notice.
        // FR: "partial" compte comme un échec dans les compteurs de synthèse : quelque
        //     chose n'a pas été livré, et c'est ce que l'utilisateur doit remarquer.
        const QString s = job->status();
        if (s == status || (status == QLatin1String("failed") && s == QLatin1String("partial")))
            ++n;
    }
    return n;
}

// ── EN: CRUD / FR: CRUD ───────────────────────────────────────────────────

/**
 * @brief EN: Creates a job, appends it to the model and schedules a save.
 *        FR: Crée un job, l'ajoute au modèle et programme une sauvegarde.
 *
 * EN: An empty distPath falls back to the configured default, so the QML form can leave the
 *     field blank. The new UUID is returned to let "Build now" chain immediately.
 * FR: Un distPath vide retombe sur le défaut configuré, ce qui permet au formulaire QML de
 *     laisser le champ vide. Le nouvel UUID est retourné pour que "Build now" enchaine
 *     immédiatement.
 *
 * @return EN: UUID of the created job. / FR: UUID du job créé.
 */
QString BuildQueue::addJob(
    const QString &name, const QString &version,
    const QString &pluginPath, const QString &distPath,
    const QStringList &ueVersions, const QStringList &platforms,
    const QString &buildProfile, const QString &priority,
    bool optFAB, bool optZIP, bool optCleanInter, bool optCleanBin, bool optValidation)
{
    auto *job = new BuildJob(m_model);
    job->setName         (name);
    job->setVersion      (version);
    job->setPluginPath   (pluginPath);
    job->setDistPath     (distPath.isEmpty() && m_settings
                              ? m_settings->defaultDistPath() : distPath);
    job->setUeVersions   (ueVersions);
    job->setPlatforms    (platforms);
    job->setBuildProfile (buildProfile);
    job->setPriority     (priority);
    job->setOptFAB       (optFAB);
    job->setOptZIP       (optZIP);
    job->setOptCleanInter(optCleanInter);
    job->setOptCleanBin  (optCleanBin);
    job->setOptValidation(optValidation);

    m_model->addJob(job);
    emit jobAdded(job->id());
    emit statsChanged();
    persistAsync();
    return job->id();
}

/**
 * @brief EN: Applies edited values to a job that is not currently building.
 *        FR: Applique des valeurs modifiées à un job qui n'est pas en cours de build.
 *
 * EN: Editing a job whose tasks are already queued would silently disagree with what is
 *     actually being built, so the attempt is refused with an error signal instead.
 * FR: Modifier un job dont les tâches sont déjà en file serait en désaccord silencieux avec
 *     ce qui est réellement construit ; la tentative est donc refusée avec un signal d'erreur.
 */
void BuildQueue::updateJob(
    const QString &id,
    const QString &name, const QString &version,
    const QString &pluginPath, const QString &distPath,
    const QStringList &ueVersions, const QStringList &platforms,
    const QString &buildProfile, const QString &priority,
    bool optFAB, bool optZIP, bool optCleanInter, bool optCleanBin, bool optValidation)
{
    BuildJob *job = m_model->jobById(id);
    if (!job)
        return;

    // EN: Editing a job whose tasks are already queued would silently disagree
    //     with what is actually being built.
    // FR: Modifier un job dont les taches sont deja en file serait en desaccord
    //     silencieux avec ce qui est reellement construit.
    if (!isJobEditable(id)) {
        emit errorOccurred(tr("This job is building and cannot be edited. "
                              "Cancel it first."));
        return;
    }

    job->setName         (name);
    job->setVersion      (version);
    job->setPluginPath   (pluginPath);
    job->setDistPath     (distPath);
    job->setUeVersions   (ueVersions);
    job->setPlatforms    (platforms);
    job->setBuildProfile (buildProfile);
    job->setPriority     (priority);
    job->setOptFAB       (optFAB);
    job->setOptZIP       (optZIP);
    job->setOptCleanInter(optCleanInter);
    job->setOptCleanBin  (optCleanBin);
    job->setOptValidation(optValidation);

    emit jobUpdated(id);
    emit statsChanged();
    persistAsync();
}

/**
 * @brief EN: Cancels the job's tasks, drops its logs and removes it from the model.
 *        FR: Annule les tâches du job, supprime ses journaux et le retire du modèle.
 *
 * EN: The task routing table is cleaned entry by entry because QHash iterators are not
 *     random-access, then persistence is rescheduled.
 * FR: La table de routage des tâches est nettoyée entrée par entrée car les itérateurs QHash
 *     ne permettent pas l'accès aléatoire, puis la persistance est reprogrammée.
 */
void BuildQueue::removeJob(const QString &id)
{
    m_scheduler->cancelJob(id);
    m_executions.remove(id);

    // EN: QHash iterators are not random-access, so advance explicitly.
    // FR: Les iterateurs QHash ne permettent pas l'acces aleatoire : on avance explicitement.
    for (auto it = m_taskToJob.begin(); it != m_taskToJob.end(); ) {
        if (it.value() == id)
            it = m_taskToJob.erase(it);
        else
            ++it;
    }

    if (m_logModel)
        m_logModel->clearForJob(id);
    if (m_diagnostics)
        m_diagnostics->clearForJob(id);

    m_model->removeJob(id);
    emit jobRemoved(id);
    emit statsChanged();
    refreshActivity();
    persistAsync();
}

/**
 * @brief EN: Cancels everything and empties jobs, executions, logs and diagnostics.
 *        FR: Annule tout et vide les jobs, les exécutions, les journaux et les diagnostics.
 */
void BuildQueue::clearAll()
{
    m_scheduler->cancelAll();
    m_executions.clear();
    m_taskToJob.clear();
    m_model->clear();
    if (m_logModel)
        m_logModel->clear();
    if (m_diagnostics)
        m_diagnostics->clear();
    emit statsChanged();
    refreshActivity();
    persistAsync();
}

/**
 * @brief EN: A job may be edited unless it is currently building.
 *        FR: Un job peut être modifié sauf s'il est en cours de build.
 *
 * @param id EN: UUID of the job. / FR: UUID du job.
 * @return EN: true when the job exists and is not building. / FR: true si le job existe et n'est pas en build.
 */
bool BuildQueue::isJobEditable(const QString &id) const
{
    const BuildJob *job = m_model->jobById(id);
    if (!job)
        return false;
    return job->status() != QLatin1String("building");
}

/**
 * @brief EN: Collects everything that would prevent a build from starting.
 *        FR: Rassemble tout ce qui empêcherait un build de démarrer.
 *
 * EN: Reports every problem at once: descriptor, output folder, empty or unconfigured UE
 *     versions, and empty or unavailable platforms. Validating before the job exists lets
 *     the form explain everything in one pass.
 * FR: Signale tous les problèmes d'un coup : descripteur, dossier de sortie, versions UE
 *     vides ou non configurées, et plateformes vides ou indisponibles. Valider avant la
 *     création du job permet au formulaire de tout expliquer en une passe.
 *
 * @param pluginPath EN: .uplugin path to validate. / FR: Chemin du .uplugin à valider.
 * @param distPath EN: Output folder; empty falls back to the default. / FR: Dossier de sortie ; vide utilise le défaut.
 * @param ueVersions EN: Selected UE versions. / FR: Versions UE sélectionnées.
 * @param platforms EN: Selected target platforms. / FR: Plateformes cibles sélectionnées.
 * @return EN: One sentence per problem, empty when the job can be built. / FR: Une phrase par problème, vide si le job peut être construit.
 */
QStringList BuildQueue::validationProblems(const QString &pluginPath,
                                           const QString &distPath,
                                           const QStringList &ueVersions,
                                           const QStringList &platforms) const
{
    QStringList problems;

    // EN: The .uplugin: presence, format, readability.
    // FR: Le .uplugin : presence, format, lisibilite.
    QString reason;
    if (!pb::PostBuildPipeline::validatePluginDescriptor(pluginPath, &reason))
        problems << reason;

    const QString output = distPath.isEmpty() && m_settings
                               ? m_settings->defaultDistPath()
                               : distPath;
    if (output.isEmpty())
        problems << tr("Choose an output folder for the packaged builds.");

    if (ueVersions.isEmpty()) {
        problems << tr("Select at least one Unreal Engine version.");
    } else {
        // EN: A version ticked but with no configured engine would produce nothing.
        // FR: Une version cochee mais sans engine configure ne produirait rien.
        QStringList missing;
        for (const QString &version : ueVersions) {
            if (!m_settings || m_settings->enginePathForVersion(version).isEmpty())
                missing << version;
        }
        if (!missing.isEmpty()) {
            problems << tr("No engine configured for UE %1. Add it in Settings.")
                            .arg(missing.join(QStringLiteral(", ")));
        }
    }

    if (platforms.isEmpty()) {
        problems << tr("Select at least one target platform.");
    } else if (const QString blocked = pb::PlatformSupport::describeUnavailable(platforms);
               !blocked.isEmpty()) {
        problems << blocked;
    }

    return problems;
}

// ── EN: Planning / FR: Planification ──────────────────────────────────────

/**
 * @brief EN: Turns a job into one BuildTask per configured UE version.
 *        FR: Transforme un job en une BuildTask par version UE configurée.
 *
 * EN: All platforms of a version ride in the same task: UAT compiles the shared modules once
 *     and packages them together, which is faster and matches the FAB layout. Versions with
 *     no configured engine are skipped and reported through @p error, so a partially
 *     plannable job still runs what it can.
 * FR: Toutes les plateformes d'une version voyagent dans la même tâche : UAT compile les
 *     modules partagés une fois et les empaquette ensemble, ce qui est plus rapide et
 *     conforme à la disposition FAB. Les versions sans engine configuré sont ignorées et
 *     signalées via @p error, afin qu'un job partiellement planifiable exécute ce qu'il peut.
 *
 * @param job EN: Job to plan; null yields an empty list. / FR: Job à planifier ; nul donne une liste vide.
 * @param error EN: Filled with the reason when planning fails. / FR: Rempli avec la raison lorsque la planification échoue.
 * @return EN: The tasks to enqueue. / FR: Les tâches à mettre en file.
 */
QList<BuildTask> BuildQueue::planTasks(BuildJob *job, QString *error) const
{
    QList<BuildTask> tasks;
    if (!job)
        return tasks;

    auto fail = [error](const QString &why) { if (error) *error = why; };

    if (job->ueVersions().isEmpty()) {
        fail(tr("%1: no Unreal Engine version selected.").arg(job->name()));
        return tasks;
    }

    const QString distPath = job->distPath().isEmpty() && m_settings
                                 ? m_settings->defaultDistPath()
                                 : job->distPath();
    if (distPath.isEmpty()) {
        fail(tr("%1: no output folder set. Choose one on the job, or set a "
                "default in Settings.").arg(job->name()));
        return tasks;
    }

    PackagingOptions options;
    options.fabPreset         = job->optFAB();
    options.zip               = job->optZIP();
    options.cleanIntermediate = job->optCleanInter();
    options.cleanBinaries     = job->optCleanBin();
    options.validate          = job->optValidation();

    QStringList unconfigured;

    // EN: One task per engine version; every platform rides along in that task.
    // FR: Une tache par version d engine ; toutes les plateformes voyagent dans cette tache.
    for (const QString &ueVersion : job->ueVersions()) {
        const QString enginePath =
            m_settings ? m_settings->enginePathForVersion(ueVersion) : QString();

        if (enginePath.isEmpty()) {
            unconfigured << ueVersion;
            continue;
        }

        BuildTask task;
        task.taskId     = QUuid::createUuid().toString(QUuid::WithoutBraces);
        task.jobId      = job->id();
        task.jobName    = job->name();
        task.jobVersion = job->version();
        task.pluginPath = job->pluginPath();
        task.outputRoot = distPath;
        task.ueVersion  = ueVersion;
        task.enginePath = enginePath;
        task.platforms  = job->platforms();
        task.profile    = buildProfileFromKey(job->buildProfile());
        task.priority   = priorityFromKey(job->priority());
        task.options    = options;

        tasks.append(task);
    }

    if (!unconfigured.isEmpty()) {
        fail(tr("%1: no engine configured for UE %2. Add it in Settings.")
                 .arg(job->name(), unconfigured.join(QStringLiteral(", "))));
    }

    return tasks;
}

/**
 * @brief EN: Plans a job and enqueues its tasks, or reports why it cannot run.
 *        FR: Planifie un job et met ses tâches en file, ou explique pourquoi il ne peut pas tourner.
 *
 * EN: The aggregate execution starts from a clean slate so a re-run never inherits the
 *     previous diagnostics or outcome. A null job or an already building job is refused.
 * FR: L'exécution agrégée repart d'une ardoise propre afin qu'une relance n'hérite jamais des
 *     diagnostics ni du résultat précédents. Un job nul ou déjà en build est refusé.
 *
 * @param job EN: Job to submit; may be null. / FR: Job à soumettre ; peut être nul.
 * @return EN: true when tasks were enqueued. / FR: true si des tâches ont été mises en file.
 */
bool BuildQueue::submit(BuildJob *job)
{
    if (!job)
        return false;

    if (job->status() == QLatin1String("building")) {
        emit errorOccurred(tr("%1 is already building.").arg(job->name()));
        return false;
    }

    QString error;
    const QList<BuildTask> tasks = planTasks(job, &error);

    if (tasks.isEmpty()) {
        if (error.isEmpty())
            error = tr("%1 cannot be built.").arg(job->name());
        if (m_logModel)
            m_logModel->appendLine(job->id(), toKey(LogLevel::Error), error);
        job->setStatus(toKey(JobStatus::Failed));
        job->setMessage(error);
        emit errorOccurred(error);
        emit statsChanged();
        return false;
    }

    // EN: A partially plannable job still runs the versions that are configured;
    //     the missing ones were reported above.
    // FR: Un job partiellement planifiable execute quand meme les versions configurees ;
    //     les versions manquantes ont ete signalees plus haut.
    if (!error.isEmpty()) {
        if (m_logModel)
            m_logModel->appendLine(job->id(), toKey(LogLevel::Warning), error);
        emit errorOccurred(error);
    }

    // EN: Fresh aggregate: re-running a job must not inherit its previous outcome.
    // FR: Relancer un job repart d une ardoise propre : les erreurs de la tentative
    // precedente ne doivent pas se melanger a celles de la nouvelle.
    if (m_diagnostics)
        m_diagnostics->clearForJob(job->id());

    JobExecution execution(job->id());
    for (const BuildTask &task : tasks) {
        execution.addTask(task.taskId);
        m_taskToJob.insert(task.taskId, job->id());
    }
    m_executions.insert(job->id(), execution);

    job->setStatus(toKey(JobStatus::Queued));
    job->setProgress(0);
    job->setMessage(tr("Waiting for a free slot"));

    m_scheduler->enqueue(tasks);
    emit statsChanged();
    return true;
}

/**
 * @brief EN: Resumes a paused queue and submits every job whose status is "queued".
 *        FR: Relance une file en pause et soumet chaque job dont le statut est "queued".
 */
void BuildQueue::startQueue()
{
    // EN: Resuming is part of "start": a paused queue that is asked to start
    //     should start.
    // FR: Relancer fait partie de "start" : une file en pause a qui on demande
    //     de demarrer doit demarrer.
    m_scheduler->setPaused(false);
    emit pausedChanged();

    for (int i = 0; i < m_model->rowCount(); ++i) {
        BuildJob *job = m_model->jobAt(i);
        if (job && job->status() == QLatin1String("queued"))
            submit(job);
    }
    refreshActivity();
}

/**
 * @brief EN: Resumes the queue and submits one job immediately.
 *        FR: Relance la file et soumet immédiatement un job.
 *
 * @param id EN: UUID of the job to start. / FR: UUID du job à démarrer.
 */
void BuildQueue::buildNow(const QString &id)
{
    if (BuildJob *job = m_model->jobById(id)) {
        m_scheduler->setPaused(false);
        emit pausedChanged();
        if (submit(job))
            emit buildStarted(id);
    }
    refreshActivity();
}

/**
 * @brief EN: Stops the scheduler from starting new tasks; running ones finish.
 *        FR: Empêche l'ordonnanceur de démarrer de nouvelles tâches ; celles en cours finissent.
 */
void BuildQueue::pauseQueue()
{
    m_scheduler->setPaused(true);
    emit pausedChanged();
}

/**
 * @brief EN: Allows task starts again and refreshes the activity flags.
 *        FR: Autorise de nouveau les démarrages de tâches et rafraîchit les indicateurs d'activité.
 */
void BuildQueue::resumeQueue()
{
    m_scheduler->setPaused(false);
    emit pausedChanged();
    refreshActivity();
}

/**
 * @brief EN: Cancels one job's tasks and leaves every other build running.
 *        FR: Annule les tâches d'un job et laisse tous les autres builds continuer.
 *
 * @param id EN: UUID of the job to cancel. / FR: UUID du job à annuler.
 */
void BuildQueue::cancelJob(const QString &id)
{
    // EN: Only this job's tasks are touched; every other build keeps going.
    // FR: Seules les taches de ce job sont touchees ; tous les autres builds continuent.
    m_scheduler->cancelJob(id);
    refreshActivity();
}

/**
 * @brief EN: Cancels every pending and running task.
 *        FR: Annule toute tâche en attente ou en cours.
 */
void BuildQueue::cancelAll()
{
    m_scheduler->cancelAll();
    refreshActivity();
}

// ── EN: Scheduler callbacks / FR: Rappels de l'ordonnanceur ───────────────

/**
 * @brief EN: Maps a task id back to the job that owns it.
 *        FR: Associe un id de tâche au job qui la possède.
 *
 * @param taskId EN: Identifier of the task. / FR: Identifiant de la tâche.
 * @return EN: The owning job id, or an empty string when unknown. / FR: L'id du job propriétaire, ou une chaîne vide si inconnu.
 */
QString BuildQueue::jobIdForTask(const QString &taskId) const
{
    return m_taskToJob.value(taskId);
}

/**
 * @brief EN: Marks the job as building, opens its log on the first task and logs the start.
 *        FR: Marque le job comme en build, ouvre son journal à la première tâche et journalise le démarrage.
 *
 * @param task EN: Task that just started. / FR: Tâche qui vient de démarrer.
 */
void BuildQueue::onTaskStarted(const BuildTask &task)
{
    // EN: One file per job, opened on the first task: the in-memory model is capped and
    //     would drop the first lines of a chatty build.
    // FR: Un fichier par job, ouvert a la premiere tache : le modele en memoire
    // est plafonne et jettera les premieres lignes d un build bavard.
    if (m_logWriter && m_executions.value(task.jobId).finishedTasks() == 0)
        m_logWriter->beginJob(task.jobId, task.jobName);

    if (BuildJob *job = m_model->jobById(task.jobId)) {
        job->setStatus(toKey(JobStatus::Running));
        job->setMessage(tr("Building UE %1").arg(task.ueVersion));
    }

    if (m_logModel) {
        m_logModel->appendLine(task.jobId, toKey(LogLevel::Info),
                               tr("Started %1").arg(task.packageName()));
    }

    emit buildStarted(task.jobId);
    emit statsChanged();
    refreshActivity();
}

/**
 * @brief EN: Feeds one task's progress into the job aggregate and publishes the average.
 *        FR: Intègre la progression d'une tâche dans l'agrégat du job et publie la moyenne.
 *
 * @param taskId EN: Identifier of the task. / FR: Identifiant de la tâche.
 * @param percent EN: Completion percentage of that task. / FR: Pourcentage d'avancement de cette tâche.
 */
void BuildQueue::onTaskProgress(const QString &taskId, int percent)
{
    const QString jobId = jobIdForTask(taskId);
    if (jobId.isEmpty())
        return;

    auto it = m_executions.find(jobId);
    if (it == m_executions.end())
        return;

    it->setTaskProgress(taskId, percent);

    // EN: The job's bar is the average across its versions, so a two-version job
    //     at 100% and 0% reads 50%, not 100%.
    // FR: La barre du job est la moyenne de ses versions : un job a deux versions,
    //     l une a 100% et l autre a 0%, affiche 50%, pas 100%.
    if (BuildJob *job = m_model->jobById(jobId))
        job->setProgress(it->progress());
}

/**
 * @brief EN: Mirrors a task log line into the model, the file and the diagnostics.
 *        FR: Recopie une ligne de journal de tâche dans le modèle, le fichier et les diagnostics.
 *
 * @param taskId EN: Identifier of the task. / FR: Identifiant de la tâche.
 * @param level EN: Severity of the line. / FR: Sévérité de la ligne.
 * @param message EN: Text of the line. / FR: Texte de la ligne.
 */
void BuildQueue::onTaskLog(const QString &taskId, LogLevel level, const QString &message)
{
    const QString jobId = jobIdForTask(taskId);
    if (m_logModel)
        m_logModel->appendLine(jobId, toKey(level), message);
    // EN: The file keeps the complete history, with no cap.
    // FR: Le fichier garde l historique complet, sans plafond.
    if (m_logWriter)
        m_logWriter->appendLine(jobId, level, message);

    // EN: Lines carrying a compiler diagnostic are also collected separately: after a
    //     failure, the only question that matters is which file and which line.
    // FR: Les lignes qui portent un diagnostic compilateur sont aussi collectees a
    // part : c est la seule question qui compte apres un echec, quel fichier
    // et quelle ligne.
    if (m_diagnostics && (level == LogLevel::Error || level == LogLevel::Warning))
        m_diagnostics->ingest(jobId, message);
}

/**
 * @brief EN: Records a task outcome, syncs the job state and closes the log when complete.
 *        FR: Enregistre le résultat d'une tâche, synchronise l'état du job et ferme le journal à la fin.
 *
 * EN: The job only reads "done" once every one of its tasks is finished, which is what stops
 *     a multi-version job from flipping after its first version.
 * FR: Le job ne passe à "done" qu'une fois toutes ses tâches terminées, ce qui empêche un job
 *     multi-versions de basculer dès la fin de la première.
 *
 * @param result EN: Result reported by the task runner. / FR: Résultat rapporté par le runner de tâche.
 */
void BuildQueue::onTaskFinished(const ITaskRunner::Result &result)
{
    const QString jobId = result.jobId.isEmpty() ? jobIdForTask(result.taskId)
                                                 : result.jobId;
    m_taskToJob.remove(result.taskId);

    auto it = m_executions.find(jobId);
    if (it == m_executions.end()) {
        refreshActivity();
        return;
    }

    it->setTaskFinished(result.taskId, result.status);

    if (m_logModel && !result.errorMessage.isEmpty()) {
        const LogLevel level = (result.status == TaskStatus::Cancelled)
                                   ? LogLevel::Warning : LogLevel::Error;
        m_logModel->appendLine(jobId, toKey(level), result.errorMessage);
    }

    if (result.succeeded() && !result.producedPath.isEmpty()) {
        if (BuildJob *job = m_model->jobById(jobId))
            job->setLastOutputPath(result.producedPath);
    }

    syncJobFromExecution(jobId);

    // EN: The job is only finished once every one of its tasks is -- this is what
    //     stops a multi-version job reading "done" after its first version.
    // FR: Le job n est termine que lorsque toutes ses taches le sont : c est ce qui
    //     empeche un job multi-versions d afficher "done" des la premiere version.
    if (it->isComplete()) {
        if (m_logWriter)
            m_logWriter->endJob(jobId);
        const JobStatus status = it->status();
        emit buildFinished(jobId, status == JobStatus::Succeeded);
        persistAsync();
    }

    emit statsChanged();
    refreshActivity();
}

/**
 * @brief EN: Copies the aggregate status, progress and message onto the visible BuildJob.
 *        FR: Copie le statut, la progression et le message agrégés sur le BuildJob visible.
 *
 * @param jobId EN: UUID of the job to refresh. / FR: UUID du job à rafraîchir.
 */
void BuildQueue::syncJobFromExecution(const QString &jobId)
{
    auto it = m_executions.constFind(jobId);
    if (it == m_executions.constEnd())
        return;

    BuildJob *job = m_model->jobById(jobId);
    if (!job)
        return;

    const JobExecution &execution = it.value();
    job->setStatus(toKey(execution.status()));
    job->setProgress(execution.progress());

    if (!execution.isComplete()) {
        job->setMessage(tr("%1 of %2 targets done")
                            .arg(execution.finishedTasks())
                            .arg(execution.totalTasks()));
        return;
    }

    switch (execution.status()) {
    case JobStatus::Succeeded:
        job->setMessage(tr("Artifacts exported successfully"));
        break;
    case JobStatus::Cancelled:
        job->setMessage(tr("Cancelled"));
        break;
    case JobStatus::PartiallyFailed:
        job->setMessage(tr("%1 of %2 targets built")
                            .arg(execution.succeededTasks())
                            .arg(execution.totalTasks()));
        break;
    case JobStatus::Failed:
        job->setMessage(tr("Build failed"));
        break;
    default:
        break;
    }
}

/// @brief EN: Called when the scheduler has nothing left; refreshes running/activeCount. / FR: Appelé quand l'ordonnanceur n'a plus rien ; rafraîchit running/activeCount.
void BuildQueue::onSchedulerIdle()
{
    refreshActivity();
}

/**
 * @brief EN: Recomputes the running and activeCount properties and emits them when they move.
 *        FR: Recalcule les propriétés running et activeCount et les émet lorsqu'elles changent.
 */
void BuildQueue::refreshActivity()
{
    const int active  = m_scheduler ? m_scheduler->activeCount() : 0;
    const bool running = m_scheduler && (!m_scheduler->isIdle());

    if (active != m_activeCount) {
        m_activeCount = active;
        emit activeCountChanged();
    }
    if (running != m_running) {
        m_running = running;
        emit runningChanged();
    }
}

// ── EN: Output / storage / FR: Sortie / stockage ──────────────────────────

/**
 * @brief EN: Reveals the job's last output, falling back to its dist folder.
 *        FR: Révèle la dernière sortie du job, avec repli sur son dossier dist.
 *
 * EN: For a file the containing folder is opened, for a folder the folder itself.
 * FR: Pour un fichier, le dossier conteneur est ouvert ; pour un dossier, le dossier lui-même.
 *
 * @param id EN: UUID of the job. / FR: UUID du job.
 */
void BuildQueue::openJobOutput(const QString &id) const
{
    const BuildJob *job = m_model->jobById(id);
    if (!job)
        return;

    QString path = job->lastOutputPath();
    if (path.isEmpty() || !QFileInfo::exists(path))
        path = job->distPath();

    if (path.isEmpty() || !QFileInfo::exists(path))
        return;

    // EN: Reveal the containing folder for a file, or the folder itself.
    // FR: Revele le dossier conteneur pour un fichier, ou le dossier lui-meme.
    const QFileInfo info(path);
    const QString target = info.isDir() ? info.absoluteFilePath()
                                        : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(target));
}

/**
 * @brief EN: Writes the whole queue to a user-chosen file through JobStorage.
 *        FR: Écrit toute la file dans un fichier choisi par l'utilisateur via JobStorage.
 *
 * @param filePath EN: Destination file. / FR: Fichier de destination.
 * @return EN: true on success. / FR: true en cas de succès.
 */
bool BuildQueue::exportJobs(const QString &filePath)
{
    return m_storage->exportToFile(m_model, filePath);
}

/**
 * @brief EN: Replaces the queue with the content of a user-chosen file.
 *        FR: Remplace la file par le contenu d'un fichier choisi par l'utilisateur.
 *
 * @param filePath EN: Source file. / FR: Fichier source.
 * @return EN: true when the file was loaded and the model replaced. / FR: true si le fichier a été chargé et le modèle remplacé.
 */
bool BuildQueue::importJobs(const QString &filePath)
{
    const bool ok = m_storage->importFromFile(m_model, filePath);
    emit statsChanged();
    return ok;
}

/**
 * @brief EN: Returns the folder holding the full logs, default resolved by the writer.
 *        FR: Retourne le dossier des journaux complets, le défaut étant résolu par l'écrivain.
 * @return EN: The effective logs folder. / FR: Le dossier de journaux effectif.
 */
QString BuildQueue::logsFolder() const
{
    return m_logWriter ? m_logWriter->logsDirectory()
                       : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                             + QStringLiteral("/logs");
}

/**
 * @brief EN: Opens the job's log file, or the logs folder when no file is found.
 *        FR: Ouvre le fichier journal du job, ou le dossier des journaux si aucun fichier n'est trouvé.
 *
 * @param id EN: UUID of the job. / FR: UUID du job.
 */
void BuildQueue::openJobLogFile(const QString &id) const
{
    if (!m_logWriter)
        return;

    QString path = m_logWriter->filePathFor(id);

    // EN: The running job's file is known directly; for a finished job the most
    //     recent one has to be found, since its stream is already closed.
    // FR: Le fichier du job en cours est connu directement ; pour un job termine
    // il faut retrouver le plus recent, son flux etant deja ferme.
    if (path.isEmpty()) {
        QDir dir(m_logWriter->logsDirectory());
        const QFileInfoList entries = dir.entryInfoList(
            {QStringLiteral("*%1*.log").arg(id.left(8))},
            QDir::Files, QDir::Time);
        if (!entries.isEmpty())
            path = entries.first().absoluteFilePath();
    }

    if (!path.isEmpty() && QFileInfo::exists(path))
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    else
        QDesktopServices::openUrl(QUrl::fromLocalFile(logsFolder()));
}

/**
 * @brief EN: Applies the configured logs folder to the writer and notifies QML.
 *        FR: Applique le dossier de journaux configuré à l'écrivain et notifie le QML.
 */
void BuildQueue::applyLogsDirectory()
{
    if (!m_logWriter || !m_settings)
        return;
    m_logWriter->setLogsDirectory(m_settings->effectiveLogsPath());
    emit logsFolderChanged();
}

/**
 * @brief EN: Deletes the on-disk logs and returns how many files were removed.
 *        FR: Supprime les journaux sur disque et retourne le nombre de fichiers retirés.
 * @return EN: Number of deleted log files. / FR: Nombre de fichiers de journal supprimés.
 */
int BuildQueue::clearLogs()
{
    return m_logWriter ? m_logWriter->removeAllLogs() : 0;
}

/// @brief EN: Creates the logs folder if needed and opens it in the file manager. / FR: Crée le dossier des journaux si besoin et l'ouvre dans le gestionnaire de fichiers.
void BuildQueue::openLogsFolder()
{
    QDir{}.mkpath(logsFolder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(logsFolder()));
}

/**
 * @brief EN: Hands the model to JobStorage, which debounces and writes it atomically.
 *        FR: Confie le modèle à JobStorage, qui regroupe et écrit de façon atomique.
 */
void BuildQueue::persistAsync()
{
    m_storage->save(m_model);
}
