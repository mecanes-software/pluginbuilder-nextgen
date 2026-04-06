#include "buildqueue.h"
#include "buildjob.h"
#include "jobstorage.h"
#include "buildrunner.h"
#include "settingsmanager.h"

#include <QDesktopServices>
#include <QStandardPaths>
#include <QUrl>

// ── Constructeur : crée et connecte tous les sous-objets ──────────────────────
// BuildQueue::BuildQueue(SettingsManager *settings, QObject *parent)
//     : QObject{parent}
//     , m_settings{settings}
// {
//     // Crée le modèle de liste (remplace pluginsInfo dans le QML)
//     m_model   = new BuildJobModel(this);

//     // Crée le stockage JSON
//     m_storage = new JobStorage(this);

//     // Crée le runner UBT
//     m_runner  = new BuildRunner(settings, this);

//     // Connecter les signaux du runner vers les slots privés
//     connect(m_runner, &BuildRunner::progressChanged, this, &BuildQueue::onRunnerProgress);
//     connect(m_runner, &BuildRunner::logLine,         this, &BuildQueue::onRunnerLogLine);
//     connect(m_runner, &BuildRunner::taskFinished,    this, &BuildQueue::onRunnerFinished);

//     // Charge les jobs sauvegardés au démarrage
//     m_storage->load(m_model);
// }

BuildQueue::BuildQueue(SettingsManager *settings, LogModel *logModel, QObject *parent)
    : QObject{parent}
    , m_settings{settings}
    , m_logModel{logModel}
{
    // Crée le modèle de liste
    m_model   = new BuildJobModel(this);

    // Crée le stockage JSON
    m_storage = new JobStorage(this);

    // Crée le runner UBT
    m_runner  = new BuildRunner(settings, this);

    // Connecte les signaux du runner vers les slots privés
    connect(m_runner, &BuildRunner::progressChanged, this, &BuildQueue::onRunnerProgress);
    connect(m_runner, &BuildRunner::logLine,         this, &BuildQueue::onRunnerLogLine);
    connect(m_runner, &BuildRunner::taskFinished,    this, &BuildQueue::onRunnerFinished);

    // Charge les jobs sauvegardés au démarrage
    m_storage->load(m_model);
}

// ── addJob : crée un nouveau BuildJob et l'ajoute ────────────────────────────
void BuildQueue::addJob(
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

    m_model->addJob(job);
    emit jobAdded(job->id());
    emit statsChanged();
    persistAsync();
}

// ── updateJob : met à jour un job existant (bouton "Save changes") ────────────
void BuildQueue::updateJob(
    const QString &id,
    const QString &name, const QString &version,
    const QString &pluginPath, const QString &distPath,
    const QStringList &ueVersions, const QStringList &platforms,
    const QString &buildProfile, const QString &priority,
    bool optFAB, bool optZIP, bool optCleanInter, bool optCleanBin, bool optValidation)
{
    BuildJob *job = m_model->jobById(id);
    if (!job) return;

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
    persistAsync();
}

// ── removeJob : supprime un job par UUID (clic droit → Supprimer) ────────────
void BuildQueue::removeJob(const QString &id)
{
    // Annule le build si ce job est en cours
    m_runner->cancel(id);
    m_model->removeJob(id);
    emit jobRemoved(id);
    emit statsChanged();
    persistAsync();
}

// ── clearAll : vide toute la queue (menu Queue → Clear) ───────────────────────
void BuildQueue::clearAll()
{
    m_runner->cancelAll();
    m_model->clear();
    emit statsChanged();
    persistAsync();
}

// ── startQueue : lance tous les jobs "queued" ─────────────────────────────────
// TODO : implémenter l'ordre par priorité et la limite maxParallelJobs
void BuildQueue::startQueue()
{
    for (int i = 0; i < m_model->rowCount(); ++i) {
        BuildJob *job = m_model->jobAt(i);
        if (!job || job->status() != "queued") continue;

        // Crée une tâche par combinaison version × platform
        for (const auto &ver : job->ueVersions()) {
            for (const auto &plat : job->platforms()) {
                BuildRunner::BuildTask task;
                task.jobId        = job->id();
                task.pluginPath   = job->pluginPath();
                task.distPath     = job->distPath();
                task.ueVersion    = ver;
                task.platform     = plat;
                task.buildProfile = job->buildProfile();
                task.optFAB       = job->optFAB();
                task.optZIP       = job->optZIP();
                task.optCleanInter= job->optCleanInter();
                task.optCleanBin  = job->optCleanBin();
                task.optValidation= job->optValidation();
                m_runner->enqueue(task);
            }
        }
        job->setStatus("building");
        emit statsChanged();
    }

    m_running = true;
    emit runningChanged();
}

// ── buildNow : lance UN job immédiatement ────────────────────────────────────
void BuildQueue::buildNow(const QString &id)
{
    BuildJob *job = m_model->jobById(id);
    if (!job) return;

    for (const auto &ver : job->ueVersions()) {
        for (const auto &plat : job->platforms()) {
            BuildRunner::BuildTask task;
            task.jobId        = job->id();
            task.pluginPath   = job->pluginPath();
            task.distPath     = job->distPath();
            task.ueVersion    = ver;
            task.platform     = plat;
            task.buildProfile = job->buildProfile();
            task.optFAB       = job->optFAB();
            task.optZIP       = job->optZIP();
            task.optCleanInter= job->optCleanInter();
            task.optCleanBin  = job->optCleanBin();
            task.optValidation= job->optValidation();
            m_runner->enqueue(task);
        }
    }

    m_running = true;
    emit runningChanged();

    job->setStatus("building");
    emit statsChanged();
    emit buildStarted(id);
}

void BuildQueue::pauseQueue()   { /* TODO */ }
void BuildQueue::cancelJob(const QString &id) { m_runner->cancel(id); }

bool BuildQueue::exportJobs(const QString &filePath)
{ return m_storage->exportToFile(m_model, filePath); }

bool BuildQueue::importJobs(const QString &filePath)
{ return m_storage->importFromFile(m_model, filePath); }

QString BuildQueue::logsFolder() const
{ return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs"; }

void BuildQueue::openLogsFolder()
{ QDesktopServices::openUrl(QUrl::fromLocalFile(logsFolder())); }

// ── Slots privés : reçoivent les signaux de BuildRunner ───────────────────────

void BuildQueue::onRunnerProgress(const QString &jobId, int progress)
{
    BuildJob *job = m_model->jobById(jobId);
    if (job) job->setProgress(progress);
}

void BuildQueue::onRunnerLogLine(const QString &jobId, const QString &level, const QString &msg)
{
    // Le LogModel sera connecté ici plus tard via un signal relayé
    // emit errorOccurred(QString("[%1][%2] %3").arg(jobId, level, msg)); // Placeholder
    if (m_logModel)
        m_logModel->appendLine(jobId, level, msg);
}

void BuildQueue::onRunnerFinished(const QString &jobId, bool success)
{
    BuildJob *job = m_model->jobById(jobId);
    if (job) {
        job->setStatus  (success ? "done" : "failed");
        job->setProgress(success ? 100 : job->progress());
        job->setMessage (success ? "Artifacts exported successfully" : "Build failed");
        emit statsChanged();
    }

    // Vérifie si tous les builds sont terminés
    bool anyBuilding = false;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->jobAt(i)->status() == "building") { anyBuilding = true; break; }
    }
    if (!anyBuilding) {
        m_running = false;
        m_activeCount = 0;
        emit runningChanged();
        emit activeCountChanged();
    }

    emit buildFinished(jobId, success);
    persistAsync();
}

void BuildQueue::persistAsync()
{
    // TODO : lancer dans un thread séparé pour ne pas bloquer l'UI
    m_storage->save(m_model);
}
