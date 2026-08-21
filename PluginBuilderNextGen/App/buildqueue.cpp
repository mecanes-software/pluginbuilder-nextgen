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

// ── Construction ──────────────────────────────────────────────────────────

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

    // L emplacement est reglable : on le suit au demarrage et a chaque
    // changement. Les journaux deja ecrits restent ou ils sont -- les
    // deplacer sous les pieds de l utilisateur serait une surprise, et une
    // occasion d en perdre.
    applyLogsDirectory();
    if (settings) {
        connect(settings, &SettingsManager::logsPathChanged,
                this, &BuildQueue::applyLogsDirectory);
    }

    // Les journaux de builds anciens n interessent plus personne et le dossier
    // grossirait indefiniment.
    m_logWriter->pruneOlderThan(30);

    m_scheduler = new TaskScheduler(&m_runnerFactory, this);
    m_scheduler->setMaxParallel(settings ? settings->maxParallelJobs() : 1);

    // Replaying a build that lost the race for UnrealBuildTool's shared
    // rules files takes a full run, so it is worth waiting long enough for
    // the other build to be well past that window. Twenty seconds is a
    // little more than the time UAT needs to reach its first compile.
    m_scheduler->setRetryDelayMs(20000);

    connect(m_scheduler, &TaskScheduler::taskStarted,  this, &BuildQueue::onTaskStarted);
    connect(m_scheduler, &TaskScheduler::taskProgress, this, &BuildQueue::onTaskProgress);
    connect(m_scheduler, &TaskScheduler::taskLog,      this, &BuildQueue::onTaskLog);
    connect(m_scheduler, &TaskScheduler::taskFinished, this, &BuildQueue::onTaskFinished);
    connect(m_scheduler, &TaskScheduler::idle,         this, &BuildQueue::onSchedulerIdle);

    connect(m_scheduler, &TaskScheduler::activeCountChanged,
            this, &BuildQueue::refreshActivity);

    if (settings) {
        // Changing the limit takes effect on the running queue immediately.
        connect(settings, &SettingsManager::maxParallelJobsChanged, this, [this]() {
            m_scheduler->setMaxParallel(m_settings->maxParallelJobs());
            emit maxParallelJobsChanged();
        });
    }

    m_storage->load(m_model);
}

BuildQueue::~BuildQueue()
{
    // Detach before teardown: a runner finishing during destruction must not
    // call back into a half-destroyed queue.
    if (m_scheduler) {
        m_scheduler->disconnect(this);
        m_scheduler->cancelAll();
    }
}

bool BuildQueue::paused() const
{
    return m_scheduler && m_scheduler->isPaused();
}

int BuildQueue::maxParallelJobs() const
{
    return m_scheduler ? m_scheduler->maxParallel() : 1;
}

int BuildQueue::countByStatus(const QString &status) const
{
    int n = 0;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        const BuildJob *job = m_model->jobAt(i);
        if (!job)
            continue;
        // "partial" reads as a failure in the summary counters: something did
        // not ship, and that is what the user needs to notice.
        const QString s = job->status();
        if (s == status || (status == QLatin1String("failed") && s == QLatin1String("partial")))
            ++n;
    }
    return n;
}

// ── CRUD ──────────────────────────────────────────────────────────────────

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

    // Editing a job whose tasks are already queued would silently disagree
    // with what is actually being built.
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

void BuildQueue::removeJob(const QString &id)
{
    m_scheduler->cancelJob(id);
    m_executions.remove(id);

    // QHash iterators are not random-access, so advance explicitly.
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

bool BuildQueue::isJobEditable(const QString &id) const
{
    const BuildJob *job = m_model->jobById(id);
    if (!job)
        return false;
    return job->status() != QLatin1String("building");
}

QStringList BuildQueue::validationProblems(const QString &pluginPath,
                                           const QString &distPath,
                                           const QStringList &ueVersions,
                                           const QStringList &platforms) const
{
    QStringList problems;

    // Le .uplugin : presence, format, lisibilite.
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
        // Une version cochee mais sans engine configure ne produirait rien.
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

// ── Planning ──────────────────────────────────────────────────────────────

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

    // One task per engine version; every platform rides along in that task.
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

    // A partially plannable job still runs the versions that are configured;
    // the missing ones were reported above.
    if (!error.isEmpty()) {
        if (m_logModel)
            m_logModel->appendLine(job->id(), toKey(LogLevel::Warning), error);
        emit errorOccurred(error);
    }

    // Fresh aggregate: re-running a job must not inherit its previous outcome.
    // Relancer un job repart d une ardoise propre : les erreurs de la tentative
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

void BuildQueue::startQueue()
{
    // Resuming is part of "start": a paused queue that is asked to start
    // should start.
    m_scheduler->setPaused(false);
    emit pausedChanged();

    for (int i = 0; i < m_model->rowCount(); ++i) {
        BuildJob *job = m_model->jobAt(i);
        if (job && job->status() == QLatin1String("queued"))
            submit(job);
    }
    refreshActivity();
}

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

void BuildQueue::pauseQueue()
{
    m_scheduler->setPaused(true);
    emit pausedChanged();
}

void BuildQueue::resumeQueue()
{
    m_scheduler->setPaused(false);
    emit pausedChanged();
    refreshActivity();
}

void BuildQueue::cancelJob(const QString &id)
{
    // Only this job's tasks are touched; every other build keeps going.
    m_scheduler->cancelJob(id);
    refreshActivity();
}

void BuildQueue::cancelAll()
{
    m_scheduler->cancelAll();
    refreshActivity();
}

// ── Scheduler callbacks ───────────────────────────────────────────────────

QString BuildQueue::jobIdForTask(const QString &taskId) const
{
    return m_taskToJob.value(taskId);
}

void BuildQueue::onTaskStarted(const BuildTask &task)
{
    // Un fichier par job, ouvert a la premiere tache : le modele en memoire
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

void BuildQueue::onTaskProgress(const QString &taskId, int percent)
{
    const QString jobId = jobIdForTask(taskId);
    if (jobId.isEmpty())
        return;

    auto it = m_executions.find(jobId);
    if (it == m_executions.end())
        return;

    it->setTaskProgress(taskId, percent);

    // The job's bar is the average across its versions, so a two-version job
    // at 100% and 0% reads 50%, not 100%.
    if (BuildJob *job = m_model->jobById(jobId))
        job->setProgress(it->progress());
}

void BuildQueue::onTaskLog(const QString &taskId, LogLevel level, const QString &message)
{
    const QString jobId = jobIdForTask(taskId);
    if (m_logModel)
        m_logModel->appendLine(jobId, toKey(level), message);
    // Le fichier garde l historique complet, sans plafond.
    if (m_logWriter)
        m_logWriter->appendLine(jobId, level, message);

    // Les lignes qui portent un diagnostic compilateur sont aussi collectees a
    // part : c est la seule question qui compte apres un echec, quel fichier
    // et quelle ligne.
    if (m_diagnostics && (level == LogLevel::Error || level == LogLevel::Warning))
        m_diagnostics->ingest(jobId, message);
}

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

    // The job is only finished once every one of its tasks is -- this is what
    // stops a multi-version job reading "done" after its first version.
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

void BuildQueue::onSchedulerIdle()
{
    refreshActivity();
}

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

// ── Output / storage ──────────────────────────────────────────────────────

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

    // Reveal the containing folder for a file, or the folder itself.
    const QFileInfo info(path);
    const QString target = info.isDir() ? info.absoluteFilePath()
                                        : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(target));
}

bool BuildQueue::exportJobs(const QString &filePath)
{
    return m_storage->exportToFile(m_model, filePath);
}

bool BuildQueue::importJobs(const QString &filePath)
{
    const bool ok = m_storage->importFromFile(m_model, filePath);
    emit statsChanged();
    return ok;
}

QString BuildQueue::logsFolder() const
{
    return m_logWriter ? m_logWriter->logsDirectory()
                       : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                             + QStringLiteral("/logs");
}

void BuildQueue::openJobLogFile(const QString &id) const
{
    if (!m_logWriter)
        return;

    QString path = m_logWriter->filePathFor(id);

    // Le fichier du job en cours est connu directement ; pour un job termine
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

void BuildQueue::applyLogsDirectory()
{
    if (!m_logWriter || !m_settings)
        return;
    m_logWriter->setLogsDirectory(m_settings->effectiveLogsPath());
    emit logsFolderChanged();
}

int BuildQueue::clearLogs()
{
    return m_logWriter ? m_logWriter->removeAllLogs() : 0;
}

void BuildQueue::openLogsFolder()
{
    QDir{}.mkpath(logsFolder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(logsFolder()));
}

void BuildQueue::persistAsync()
{
    m_storage->save(m_model);
}
