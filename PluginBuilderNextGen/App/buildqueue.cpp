#include "buildqueue.h"
#include "buildjob.h"
#include "buildrunner.h"
#include "jobstorage.h"
#include "logmodel.h"
#include "settingsmanager.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>

/**
 * @file buildqueue.cpp
 * @brief EN: Implements job CRUD, validation, priority ordering, persistence, per-job task aggregation, cancellation and logging for BuildQueue.
 *        FR: Implémente le CRUD des jobs, la validation, l'ordre de priorité, la persistance, l'agrégation des tâches par job, l'annulation et les logs de BuildQueue.
 */

// ── Constructeur : crée et connecte tous les sous-objets ──────────────────────
// EN: Composition root: model, storage and runner are children of the queue, so Qt destroys them with it.
// FR: Racine de composition : modèle, stockage et exécuteur sont enfants de la file, Qt les détruit donc avec elle.
BuildQueue::BuildQueue(SettingsManager *settings, LogModel *logModel, QObject *parent)
    : QObject{parent}
    , m_settings{settings}
    , m_logModel{logModel}
{
    // EN: Model and storage are created empty; load() below repopulates the model from jobs.json.
    // FR: Le modèle et le stockage sont créés vides ; load() ci-dessous repeuple le modèle depuis jobs.json.
    m_model   = new BuildJobModel(this);
    m_storage = new JobStorage(this);
    m_runner  = new BuildRunner(settings, this);

    // EN: One-second tick used only to refresh the elapsed-time string; it does not drive any build logic.
    // FR: Tick d'une seconde utilisé uniquement pour rafraîchir la chaîne de temps écoulé ; il ne pilote aucune logique de build.
    m_elapsedTimer = new QTimer(this);
    m_elapsedTimer->setInterval(1000);
    connect(m_elapsedTimer, &QTimer::timeout, this, &BuildQueue::updateElapsedText);

    // EN: Runner -> queue forwarding. The queue never polls the runner; all state changes arrive as signals.
    // FR: Transfert exécuteur -> file. La file n'interroge jamais l'exécuteur ; tout changement d'état arrive par signal.
    connect(m_runner, &BuildRunner::progressChanged, this, &BuildQueue::onRunnerProgress);
    connect(m_runner, &BuildRunner::logLine,         this, &BuildQueue::onRunnerLogLine);
    connect(m_runner, &BuildRunner::taskStarted,     this, &BuildQueue::onRunnerTaskStarted);
    connect(m_runner, &BuildRunner::taskFinished,    this, &BuildQueue::onRunnerFinished);
    // EN: allFinished() carries no payload: it only forces a running-state recomputation.
    // FR: allFinished() ne porte aucune donnée : il force seulement un recalcul de l'état d'exécution.
    connect(m_runner, &BuildRunner::allFinished,     this, [this] { recomputeRunning(); });

    // EN: Persistence errors are surfaced to QML through the same errorOccurred() channel as validation errors.
    // FR: Les erreurs de persistance sont remontées à QML par le même canal errorOccurred() que les erreurs de validation.
    connect(m_storage, &JobStorage::saveError, this, &BuildQueue::errorOccurred);
    connect(m_storage, &JobStorage::loadError, this, &BuildQueue::errorOccurred);

    // EN: Best-effort restore: on failure the previously loaded (possibly empty) model is kept and the error is reported.
    // FR: Restauration au mieux : en cas d'échec, le modèle précédemment chargé (éventuellement vide) est conservé et l'erreur est signalée.
    if (!m_storage->load(m_model))
        emit errorOccurred("Could not load jobs.json; the previous queue was kept.");
}

// ── addJob : crée un nouveau BuildJob et l'ajoute à la queue ─────────────────
// EN: Validation happens before allocation, so an invalid request never creates a model row.
// FR: La validation précède l'allocation, une requête invalide ne crée donc jamais de ligne dans le modèle.
QString BuildQueue::addJob(
    const QString &name, const QString &version,
    const QString &pluginPath, const QString &distPath,
    const QStringList &ueVersions, const QStringList &platforms,
    const QString &buildProfile, const QString &priority,
    bool optFAB, bool optZIP, bool optCleanInter, bool optCleanBin, bool optValidation)
{
    QString normalizedDist;
    QString error;
    // EN: normalizedDist receives the cleaned, absolute and created output folder; validation also fills error.
    // FR: normalizedDist reçoit le dossier de sortie nettoyé, absolu et créé ; la validation remplit aussi error.
    if (!validateJobInput(pluginPath, distPath, ueVersions, platforms,
                          &error, &normalizedDist)) {
        emit errorOccurred(error);
        return {};
    }

    // EN: The model takes ownership of the job (parent = m_model), simplifying deletion on removeJob()/clearAll().
    // FR: Le modèle prend possession du job (parent = m_model), ce qui simplifie la suppression dans removeJob()/clearAll().
    auto *job = new BuildJob(m_model);
    // EN: User-friendly defaults keep the UI and persistence free of empty mandatory strings.
    // FR: Des valeurs par défaut conviviales évitent des chaînes obligatoires vides dans l'interface et la persistance.
    job->setName         (name.isEmpty() ? QStringLiteral("Untitled") : name);
    job->setVersion      (version.isEmpty() ? QStringLiteral("1.0") : version);
    // EN: Always store an absolute plugin path so later working-directory changes cannot break the task.
    // FR: Stocke toujours un chemin de plugin absolu afin qu'un changement ultérieur de dossier de travail ne casse pas la tâche.
    job->setPluginPath   (QFileInfo(pluginPath).absoluteFilePath());
    job->setDistPath     (normalizedDist);
    job->setUeVersions   (ueVersions);
    job->setPlatforms    (platforms);
    job->setBuildProfile (buildProfile);
    job->setPriority     (priority);
    job->setOptZIP       (optZIP);
    job->setOptCleanInter(optCleanInter);
    job->setOptCleanBin  (optCleanBin);
    // FAB est appliqué en dernier : il force les trois options ci-dessus.
    // EN: setOptFAB() intentionally overrides ZIP/cleanup flags, so it must be the last option setter.
    // FR: setOptFAB() écrase volontairement les options ZIP/nettoyage, il doit donc être le dernier setter d'option.
    job->setOptFAB       (optFAB);
    job->setOptValidation(optValidation);
    // EN: A new job is never started implicitly; startQueue()/buildNow() perform the transition to Building.
    // FR: Un nouveau job n'est jamais démarré implicitement ; startQueue()/buildNow() effectuent la transition vers Building.
    job->setStatus       (JobStatus::Queued);
    job->setMessage      ("Waiting for worker");

    m_model->addJob(job);
    emit jobAdded(job->id());
    emit statsChanged();
    persist();
    return job->id();
}

// ── updateJob : met à jour un job encore éditable ─────────────────────────────
// EN: Only Queued and Partial jobs can be edited; running/finished jobs are immutable to keep aggregates coherent.
// FR: Seuls les jobs Queued et Partial sont éditables ; les jobs en cours/terminés sont immuables pour garder des agrégats cohérents.
bool BuildQueue::updateJob(
    const QString &id,
    const QString &name, const QString &version,
    const QString &pluginPath, const QString &distPath,
    const QStringList &ueVersions, const QStringList &platforms,
    const QString &buildProfile, const QString &priority,
    bool optFAB, bool optZIP, bool optCleanInter, bool optCleanBin, bool optValidation)
{
    BuildJob *job = m_model->jobById(id);
    if (!job) {
        emit errorOccurred("Job not found: " + id);
        return false;
    }

    // EN: Guard before validation: it is more useful to say "not editable" than to validate fields of a running job.
    // FR: Garde avant validation : il est plus utile d'indiquer "non éditable" que de valider les champs d'un job en cours.
    if (job->status() != JobStatus::Queued && job->status() != JobStatus::Partial) {
        emit errorOccurred("This job is not editable while it is running or finished.");
        return false;
    }

    QString normalizedDist;
    QString error;
    if (!validateJobInput(pluginPath, distPath, ueVersions, platforms,
                          &error, &normalizedDist)) {
        emit errorOccurred(error);
        return false;
    }

    // EN: Same assignment order as addJob(), including optFAB last, but status/message/progress are preserved.
    // FR: Même ordre d'affectation que addJob(), optFAB compris en dernier, mais statut/message/progression sont conservés.
    job->setName         (name.isEmpty() ? QStringLiteral("Untitled") : name);
    job->setVersion      (version.isEmpty() ? QStringLiteral("1.0") : version);
    job->setPluginPath   (QFileInfo(pluginPath).absoluteFilePath());
    job->setDistPath     (normalizedDist);
    job->setUeVersions   (ueVersions);
    job->setPlatforms    (platforms);
    job->setBuildProfile (buildProfile);
    job->setPriority     (priority);
    job->setOptZIP       (optZIP);
    job->setOptCleanInter(optCleanInter);
    job->setOptCleanBin  (optCleanBin);
    // FAB est appliqué en dernier : il force les trois options ci-dessus.
    // EN: Keep optFAB last here too, otherwise the UI values just assigned would be overwritten.
    // FR: Garde optFAB en dernier ici aussi, sinon les valeurs d'interface tout juste affectées seraient écrasées.
    job->setOptFAB       (optFAB);
    job->setOptValidation(optValidation);

    emit jobUpdated(id);
    emit statsChanged();
    persist();
    return true;
}

// ── removeJob : supprime un job par UUID ──────────────────────────────────────
// EN: Cancellation comes first so the runner never keeps a task pointing at a job that is about to disappear.
// FR: L'annulation vient d'abord afin que l'exécuteur ne conserve jamais une tâche pointant vers un job sur le point de disparaître.
void BuildQueue::removeJob(const QString &id)
{
    if (id.isEmpty())
        return;

    m_runner->cancel(id);
    // EN: Drop aggregate state before the model destroys the job; otherwise a late taskFinished() could dereference it.
    // FR: Efface l'état agrégé avant que le modèle ne détruise le job ; sinon un taskFinished() tardif pourrait le déréférencer.
    m_jobProgress.remove(id);
    m_cancelledJobs.remove(id);
    m_model->removeJob(id);

    emit jobRemoved(id);
    emit statsChanged();
    recomputeRunning();
    persist();
}

// ── clearAll : vide toute la queue ────────────────────────────────────────────
// EN: Full stop: kill the active task, empty the queue, drop all aggregates and reset every UI counter.
// FR: Arrêt complet : tue la tâche active, vide la file, efface tous les agrégats et remet à zéro chaque compteur d'interface.
void BuildQueue::clearAll()
{
    m_runner->cancelAll();
    // EN: Also clear the pause flag, otherwise a later startQueue() would remain blocked by a stale pause.
    // FR: Efface aussi l'indicateur de pause, sinon un startQueue() ultérieur resterait bloqué par une pause obsolète.
    m_runner->setPaused(false);
    m_paused = false;
    m_jobProgress.clear();
    m_cancelledJobs.clear();
    m_model->clear();
    m_activeCount = 0;
    m_running = false;
    m_elapsed.invalidate();
    if (m_elapsedTimer)
        m_elapsedTimer->stop();

    // EN: Explicit emissions: m_running was assigned directly, so no property setter fired them.
    // FR: Émissions explicites : m_running a été affecté directement, aucun setter de propriété ne les a donc déclenchées.
    emit elapsedTextChanged();
    emit pausedChanged();
    emit activeCountChanged();
    emit runningChanged();
    emit statsChanged();
    persist();
}

// ── startQueue : lance tous les jobs "queued", par ordre de priorité ─────────
// EN: Batch start. Candidates are Queued/Partial jobs not already tracked in m_jobProgress.
// FR: Démarrage par lot. Les candidats sont les jobs Queued/Partial non déjà suivis dans m_jobProgress.
void BuildQueue::startQueue()
{
    QList<BuildJob*> queued;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        BuildJob *job = m_model->jobAt(i);
        // EN: m_jobProgress acts as a "already enqueued" marker and prevents duplicate task sets.
        // FR: m_jobProgress sert de marqueur "déjà en file" et empêche les doublons de jeux de tâches.
        if (job && (job->status() == JobStatus::Queued
                    || job->status() == JobStatus::Partial)
            && !m_jobProgress.contains(job->id())) {
            queued.append(job);
        }
    }

    // EN: Descending priority, stable so equal priorities keep their model/insertion order.
    // FR: Priorité décroissante, tri stable pour que les priorités égales conservent leur ordre de modèle/insertion.
    std::stable_sort(queued.begin(), queued.end(), [](const BuildJob *a, const BuildJob *b) {
        return priorityRank(a->priority()) > priorityRank(b->priority());
    });

    for (BuildJob *job : std::as_const(queued)) {
        // EN: Late default resolution: jobs created before a default folder was configured still get one.
        // FR: Résolution tardive du défaut : les jobs créés avant la configuration d'un dossier par défaut en obtiennent un.
        if (job->distPath().isEmpty() && m_settings)
            job->setDistPath(m_settings->defaultDistPath());

        QString error;
        QString normalizedDist;
        // EN: Revalidate at start time: the plugin may have been moved or the output folder deleted since creation.
        // FR: Revalide au démarrage : le plugin a pu être déplacé ou le dossier de sortie supprimé depuis la création.
        if (!validateJobInput(job->pluginPath(), job->distPath(),
                              job->ueVersions(), job->platforms(),
                              &error, &normalizedDist)) {
            job->setStatus(JobStatus::Failed);
            job->setMessage(error);
            emit errorOccurred(job->name() + ": " + error);
            // EN: Skip this job but keep processing the others; a single bad job must not block the batch.
            // FR: Ignore ce job mais continue les autres ; un seul job invalide ne doit pas bloquer le lot.
            continue;
        }
        job->setDistPath(normalizedDist);

        enqueueJob(job);
    }

    emit statsChanged();
    recomputeRunning();
    persist();
}

// ── buildNow : lance immédiatement UN job spécifique ─────────────────────────
// EN: Manual override of the priority order: only the requested job is launched, immediately.
// FR: Contournement manuel de l'ordre de priorité : seul le job demandé est lancé, immédiatement.
void BuildQueue::buildNow(const QString &id)
{
    BuildJob *job = m_model->jobById(id);
    if (!job) {
        emit errorOccurred("Job not found: " + id);
        return;
    }

    // EN: Both conditions matter: Building covers a visible running job, m_jobProgress covers the gaps between tasks.
    // FR: Les deux conditions comptent : Building couvre un job visible en cours, m_jobProgress couvre les intervalles entre tâches.
    if (job->status() == JobStatus::Building || m_jobProgress.contains(id)) {
        emit errorOccurred("This job is already queued or running.");
        return;
    }

    if (job->distPath().isEmpty() && m_settings)
        job->setDistPath(m_settings->defaultDistPath());

    QString error;
    QString normalizedDist;
    if (!validateJobInput(job->pluginPath(), job->distPath(),
                          job->ueVersions(), job->platforms(),
                          &error, &normalizedDist)) {
        // EN: A direct request persists its failure immediately so the UI shows a terminal Failed state.
        // FR: Une demande directe persiste immédiatement son échec afin que l'interface affiche un état Failed terminal.
        job->setStatus(JobStatus::Failed);
        job->setMessage(error);
        emit errorOccurred(job->name() + ": " + error);
        emit statsChanged();
        persist();
        return;
    }
    job->setDistPath(normalizedDist);

    enqueueJob(job);
    emit statsChanged();
    recomputeRunning();
    persist();
}

// ── pauseQueue / resumeQueue ─────────────────────────────────────────────────
// EN: Pause is cooperative: BuildRunner finishes the current UBT process, then stops dequeuing.
// FR: La pause est coopérative : BuildRunner termine le processus UBT courant, puis arrête de dépiler.
void BuildQueue::pauseQueue()
{
    if (m_paused)
        return;
    m_paused = true;
    m_runner->setPaused(true);
    emit pausedChanged();
}

void BuildQueue::resumeQueue()
{
    if (!m_paused)
        return;
    m_paused = false;
    // EN: setPaused(false) may immediately start the next pending task, so recompute the running state afterwards.
    // FR: setPaused(false) peut démarrer immédiatement la tâche suivante en attente, l'état d'exécution est donc recalculé ensuite.
    m_runner->setPaused(false);
    emit pausedChanged();
    recomputeRunning();
}

// ── cancelJob : annule un job et le remet en file ────────────────────────────
// EN: User cancel returns the job to Queued (not Failed) and neutralises the runner's late completion signal.
// FR: L'annulation utilisateur remet le job en Queued (pas Failed) et neutralise le signal de fin tardif de l'exécuteur.
void BuildQueue::cancelJob(const QString &id)
{
    if (id.isEmpty())
        return;

    // EN: Capture whether this job is the one currently executing BEFORE cancelling; the runner may clear m_current.
    // FR: Capture si ce job est celui en cours AVANT l'annulation ; l'exécuteur peut effacer m_current.
    const bool isCurrent = (m_runner->currentJobId() == id);
    m_runner->cancel(id);

    BuildJob *job = m_model->jobById(id);
    if (job) {
        // EN: Reset to a restartable state, keeping the job in the queue for a later startQueue()/buildNow().
        // FR: Remet dans un état redémarrable, en conservant le job dans la file pour un startQueue()/buildNow() ultérieur.
        job->setStatus(JobStatus::Queued);
        job->setProgress(0);
        job->setMessage("Cancelled");
    }

    if (isCurrent && m_runner->isTaskActive()) {
        // Le signal taskFinished arrivera après le kill : on le neutralise.
        // EN: Mark the job as cancelled: onRunnerFinished() will consume this marker and skip status aggregation.
        // FR: Marque le job comme annulé : onRunnerFinished() consommera ce marqueur et sautera l'agrégation de statut.
        m_cancelledJobs.insert(id);
    } else {
        // EN: Nothing active for this job: the normal completion path will not run, so clean aggregates now.
        // FR: Rien d'actif pour ce job : le chemin de conclusion normal ne s'exécutera pas, les agrégats sont donc nettoyés maintenant.
        m_jobProgress.remove(id);
        m_cancelledJobs.remove(id);
        recomputeRunning();
    }

    emit statsChanged();
    emit activeCountChanged();
    persist();
}

// ── cancelRunning : annule le job actif sans toucher aux autres ──────────────
// EN: Prefer a targeted cancel; the fallback handles the brief window where the runner is active but has no current job id.
// FR: Privilégie une annulation ciblée ; le repli couvre la courte fenêtre où l'exécuteur est actif sans id de job courant.
void BuildQueue::cancelRunning()
{
    const QString current = m_runner->currentJobId();
    if (!current.isEmpty()) {
        cancelJob(current);
        return;
    }

    // EN: No current job: stop the runner entirely, then reset every tracked job and the counters manually.
    // FR: Aucun job courant : stoppe entièrement l'exécuteur, puis réinitialise manuellement chaque job suivi et les compteurs.
    m_runner->cancelAll();
    const QStringList pendingIds = m_jobProgress.keys();
    for (const QString &id : pendingIds) {
        if (BuildJob *job = m_model->jobById(id)) {
            job->setStatus(JobStatus::Queued);
            job->setProgress(0);
            job->setMessage("Cancelled");
        }
    }
    m_jobProgress.clear();
    m_cancelledJobs.clear();
    m_activeCount = 0;

    emit activeCountChanged();
    emit statsChanged();
    recomputeRunning();
    persist();
}

// ── export / import ──────────────────────────────────────────────────────────
// EN: Export is a thin wrapper: JobStorage owns the JSON schema and versioning.
// FR: L'export est une simple enveloppe : JobStorage possède le schéma JSON et son versionnage.
bool BuildQueue::exportJobs(const QString &filePath)
{
    if (m_storage->exportToFile(m_model, filePath))
        return true;

    emit errorOccurred("Could not export the queue to " + filePath);
    return false;
}

bool BuildQueue::importJobs(const QString &filePath)
{
    // EN: Import replaces the model, so it is refused while anything is running or waiting: no mixed state.
    // FR: L'import remplace le modèle, il est donc refusé tant que quelque chose tourne ou attend : aucun état mixte.
    if (m_runner->isRunning() || m_runner->hasPendingTasks()) {
        emit errorOccurred("Stop the running build before importing a queue.");
        return false;
    }

    if (!m_storage->importFromFile(m_model, filePath)) {
        // EN: JobStorage is transactional enough to keep the old model when parsing fails.
        // FR: JobStorage est suffisamment transactionnel pour conserver l'ancien modèle quand l'analyse échoue.
        emit errorOccurred("Could not import " + filePath +
                           "; the current queue was kept.");
        return false;
    }

    // EN: Imported jobs have no live tasks: drop every aggregate so counters and statuses restart cleanly.
    // FR: Les jobs importés n'ont aucune tâche vivante : efface tous les agrégats pour repartir proprement.
    m_jobProgress.clear();
    m_cancelledJobs.clear();
    m_activeCount = 0;
    m_running = false;

    // Les statuts "building" ont déjà été remis à "queued" par JobStorage.
    // EN: Persist the normalized import immediately so a restart shows exactly what the user sees now.
    // FR: Persiste immédiatement l'import normalisé afin qu'un redémarrage montre exactement ce que l'utilisateur voit.
    if (!m_storage->save(m_model))
        emit errorOccurred("Imported queue could not be persisted.");

    emit activeCountChanged();
    emit runningChanged();
    emit statsChanged();
    return true;
}

// ── logs ─────────────────────────────────────────────────────────────────────
// EN: Logs live next to the application data, independent of the build output folders.
// FR: Les logs vivent à côté des données applicatives, indépendamment des dossiers de sortie de build.
QString BuildQueue::logsFolder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/logs");
}

void BuildQueue::openLogsFolder()
{
    const QString folder = logsFolder();
    QDir{}.mkpath(folder);
    // EN: QDesktopServices is asynchronous: a false return only means the request was rejected, not that the window opened.
    // FR: QDesktopServices est asynchrone : un retour false signifie seulement que la requête a été rejetée, pas que la fenêtre s'est ouverte.
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))
        emit errorOccurred("Could not open logs folder: " + folder);
}

// EN: Elapsed time is wall-clock time since the first task started, not pure CPU/build time.
// FR: Le temps écoulé est le temps horloge depuis le démarrage de la première tâche, pas un temps CPU/build pur.
QString BuildQueue::elapsedText() const
{
    if (!m_elapsed.isValid())
        return {};

    const qint64 seconds = m_elapsed.elapsed() / 1000;
    return QStringLiteral("%1:%2:%3")
        .arg(seconds / 3600, 2, 10, QChar('0'))
        .arg((seconds / 60) % 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
}

void BuildQueue::updateElapsedText()
{
    // EN: No formatting here: the getter recomputes from m_elapsed, the signal only tells QML to re-read it.
    // FR: Aucun formatage ici : le getter recalcule depuis m_elapsed, le signal indique seulement à QML de le relire.
    emit elapsedTextChanged();
}

// EN: Per-job log files: human-readable name + short UUID, append-only, one line per UBT event.
// FR: Fichiers de log par job : nom lisible + UUID court, en ajout seul, une ligne par événement UBT.
void BuildQueue::writeLogLine(const QString &jobId, const QString &level, const QString &message)
{
    const QString folder = logsFolder();
    // EN: Silent failure: logging is diagnostics, it must never interrupt or fail a build.
    // FR: Échec silencieux : le log est du diagnostic, il ne doit jamais interrompre ni faire échouer un build.
    if (!QDir{}.mkpath(folder))
        return;

    QString fileName = QStringLiteral("global.log");
    if (!jobId.isEmpty()) {
        QString safeName = QStringLiteral("job");
        if (BuildJob *job = m_model ? m_model->jobById(jobId) : nullptr) {
            safeName = job->name().trimmed();
            // EN: Replace every character that is illegal or ambiguous in a filename with an underscore.
            // FR: Remplace par un underscore tout caractère illégal ou ambigu dans un nom de fichier.
            safeName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
                             QStringLiteral("_"));
            // EN: Bound the name so the full path stays below Windows path limits.
            // FR: Borne le nom pour que le chemin complet reste sous les limites de chemin Windows.
            safeName = safeName.left(40);
        }
        if (safeName.isEmpty())
            safeName = QStringLiteral("job");

        // EN: The short id disambiguates jobs that share the same display name.
        // FR: L'id court désambiguïse les jobs qui partagent le même nom affiché.
        fileName = safeName + "_" + jobId.left(8) + ".log";
    }

    QFile file(folder + "/" + fileName);
    if (!file.open(QIODevice::Append | QIODevice::Text))
        return;

    // EN: "[timestamp] [LEVEL] message" so a plain text editor can still filter by level or time.
    // FR: "[horodatage] [NIVEAU] message" pour qu'un simple éditeur texte puisse filtrer par niveau ou par date.
    const QString line = QStringLiteral("[%1] [%2] %3\n")
                             .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"),
                                  level.left(8),
                                  message);
    file.write(line.toUtf8());
}

// ── URL → chemin local ───────────────────────────────────────────────────────
// EN: QML file dialogs deliver file:// URLs; QProcess/UBT need native paths (and UNC must not be mangled).
// FR: Les dialogues de fichiers QML fournissent des URL file:// ; QProcess/UBT ont besoin de chemins natifs (et les UNC ne doivent pas être altérés).
QString BuildQueue::urlToLocalFile(const QUrl &url) const
{
    if (url.isLocalFile())
        return QDir::toNativeSeparators(url.toLocalFile());
    // EN: A scheme-less value is already a raw path (for example typed manually in a text field).
    // FR: Une valeur sans schéma est déjà un chemin brut (par exemple saisi manuellement dans un champ texte).
    if (url.scheme().isEmpty())
        return QDir::toNativeSeparators(url.toString());
    // EN: Anything else (http, qrc, ...) is not a filesystem path and is returned untouched.
    // FR: Tout le reste (http, qrc, ...) n'est pas un chemin de fichier et est retourné tel quel.
    return url.toString();
}

// ── Slots privés : signaux de BuildRunner ────────────────────────────────────
// EN: Progress is written straight to the job; the model notifies QML through its own dataChanged().
// FR: La progression est écrite directement dans le job ; le modèle notifie QML via son propre dataChanged().
void BuildQueue::onRunnerProgress(const QString &jobId, int progress)
{
    if (BuildJob *job = m_model->jobById(jobId))
        job->setProgress(progress);
}

// EN: Fan-out of one UBT line: UI log model first (live view), then the durable per-job text file.
// FR: Diffusion d'une ligne UBT : d'abord le modèle de logs de l'interface (vue live), puis le fichier texte durable par job.
void BuildQueue::onRunnerLogLine(const QString &jobId, const QString &level, const QString &msg)
{
    if (m_logModel)
        m_logModel->appendLine(jobId, level, msg);
    writeLogLine(jobId, level, msg);
}

// EN: Per-task start: promote the job to Building, update the active counter and lazily start the clock.
// FR: Démarrage d'une tâche : passe le job en Building, met à jour le compteur actif et démarre le chronomètre à la demande.
void BuildQueue::onRunnerTaskStarted(const QString &jobId,
                                     const QString &ueVersion,
                                     const QString &platform)
{
    BuildJob *job = m_model->jobById(jobId);
    if (!job)
        return;

    // EN: First task detection: before any task finishes, remaining still equals total. A missing entry yields 0 == 0.
    // FR: Détection de la première tâche : avant toute fin de tâche, remaining égale encore total. Une entrée absente donne 0 == 0.
    const bool firstTask = m_jobProgress.value(jobId).remaining
                        == m_jobProgress.value(jobId).total;

    job->setStatus(JobStatus::Building);
    // EN: Reset progress only once per job, otherwise a second task would jump back to 0%.
    // FR: Remet la progression à zéro une seule fois par job, sinon une seconde tâche repasserait à 0 %.
    if (firstTask)
        job->setProgress(0);
    // EN: Show which combination is currently compiling, useful when several versions/platforms are queued.
    // FR: Affiche quelle combinaison compile actuellement, utile quand plusieurs versions/plateformes sont en file.
    job->setMessage(QStringLiteral("Building UE %1 / %2…").arg(ueVersion, platform));

    // EN: Active count tracks tasks, not jobs: one job can contribute several units over time but only one at a time here.
    // FR: Le compteur actif suit les tâches, pas les jobs : un job peut en fournir plusieurs au fil du temps mais une seule à la fois ici.
    ++m_activeCount;
    emit activeCountChanged();

    // EN: Start the wall-clock timer with the first task of the session and keep it running across jobs.
    // FR: Démarre le chronomètre horloge avec la première tâche de la session et le maintient entre les jobs.
    if (!m_elapsedTimer->isActive()) {
        m_elapsed.start();
        m_elapsedTimer->start();
        emit elapsedTextChanged();
    }

    // EN: buildStarted() is a per-job event, so it is emitted on the first task only.
    // FR: buildStarted() est un événement par job, il n'est donc émis que sur la première tâche.
    if (firstTask)
        emit buildStarted(jobId);

    emit statsChanged();
    recomputeRunning();
}

// EN: Per-task completion and job-level aggregation: active counter, cancellation, intermediate progress, terminal status.
// FR: Fin d'une tâche et agrégation au niveau job : compteur actif, annulation, progression intermédiaire, statut terminal.
void BuildQueue::onRunnerFinished(const QString &jobId, bool success)
{
    BuildJob *job = m_model->jobById(jobId);

    // EN: One task left the runner (build or ZIP phase), whatever the outcome.
    // FR: Une tâche a quitté l'exécuteur (phase build ou ZIP), quel que soit le résultat.
    if (m_activeCount > 0) {
        --m_activeCount;
        emit activeCountChanged();
    }

    // EN: The whole session is idle: stop the one-second timer so QML stops refreshing elapsedText.
    // FR: Toute la session est au repos : arrête le timer d'une seconde pour que QML cesse de rafraîchir elapsedText.
    if (m_activeCount == 0 && !m_runner->isRunning() && !m_runner->hasPendingTasks()) {
        m_elapsedTimer->stop();
        emit elapsedTextChanged();
    }

    // EN: The job may have been removed while its task was running; only clean the aggregates.
    // FR: Le job a pu être supprimé pendant l'exécution de sa tâche ; seuls les agrégats sont nettoyés.
    if (!job) {
        m_jobProgress.remove(jobId);
        m_cancelledJobs.remove(jobId);
        recomputeRunning();
        return;
    }

    // EN: The user cancelled this job while it was active: swallow the late result and keep it Queued.
    // FR: L'utilisateur a annulé ce job pendant son exécution : absorbe le résultat tardif et le garde en Queued.
    if (m_cancelledJobs.remove(jobId)) {
        job->setStatus(JobStatus::Queued);
        job->setProgress(0);
        job->setMessage("Cancelled");
        m_jobProgress.remove(jobId);
        emit statsChanged();
        recomputeRunning();
        persist();
        return;
    }

    auto progress = m_jobProgress.find(jobId);
    if (progress == m_jobProgress.end()) {
        // Tâche rejetée avant démarrage (validation, UBT non configuré...).
        // EN: No aggregate exists: the task never reached taskStarted(), so this single result is the job result.
        // FR: Aucun agrégat n'existe : la tâche n'a jamais atteint taskStarted(), ce résultat unique est donc celui du job.
        job->setStatus(success ? JobStatus::Done : JobStatus::Failed);
        job->setMessage(success ? "Build completed" : "Build failed");
        if (success)
            job->setProgress(100);
        emit statsChanged();
        recomputeRunning();
        persist();
        return;
    }

    // EN: Cumulative success: one failed task fails the whole job, even if the others succeeded.
    // FR: Succès cumulatif : une tâche échouée fait échouer tout le job, même si les autres ont réussi.
    progress->success = progress->success && success;
    if (progress->remaining > 0)
        --progress->remaining;

    if (progress->remaining > 0) {
        // EN: Intermediate update: progress is the ratio of finished tasks, not the UBT percentage (which is per task).
        // FR: Mise à jour intermédiaire : la progression est le ratio de tâches terminées, pas le pourcentage UBT (qui est par tâche).
        const int done = progress->total - progress->remaining;
        job->setProgress(progress->total > 0 ? (done * 100) / progress->total : 0);
        job->setMessage(success ? "Task completed" : "Task failed");
        emit statsChanged();
        persist();
        return;
    }

    // EN: Last task: publish the terminal status, drop the aggregate and emit the single job-level completion.
    // FR: Dernière tâche : publie le statut terminal, supprime l'agrégat et émet l'unique fin de job.
    const bool finalSuccess = progress->success;
    job->setStatus(finalSuccess ? JobStatus::Done : JobStatus::Failed);
    // EN: On failure, keep the last known progress so the UI shows where it stopped; on success force 100%.
    // FR: En cas d'échec, conserve la dernière progression connue pour que l'interface montre où cela s'est arrêté ; en cas de succès force 100 %.
    job->setProgress(finalSuccess ? 100 : job->progress());
    job->setMessage(finalSuccess ? "Build completed" : "Build failed");
    m_jobProgress.erase(progress);

    emit buildFinished(jobId, finalSuccess);
    emit statsChanged();
    recomputeRunning();
    persist();
}

// ── Helpers ──────────────────────────────────────────────────────────────────
// EN: Job -> tasks expansion. The Cartesian product defines both the total counter and the runner queue order.
// FR: Décomposition job -> tâches. Le produit cartésien définit à la fois le compteur total et l'ordre de la file de l'exécuteur.
void BuildQueue::enqueueJob(BuildJob *job)
{
    if (!job)
        return;

    // EN: One task per (UE version, platform) pair; nested loops below produce exactly this many entries.
    // FR: Une tâche par paire (version UE, plateforme) ; les boucles imbriquées ci-dessous produisent exactement ce nombre.
    const int total = job->ueVersions().size() * job->platforms().size();
    if (total <= 0) {
        // EN: Defensive: validation already requires non-empty lists, but the UI may call this with stale data.
        // FR: Défensif : la validation exige déjà des listes non vides, mais l'interface peut appeler avec des données obsolètes.
        job->setStatus(JobStatus::Failed);
        job->setMessage("No target configured");
        return;
    }

    // EN: Register the aggregate before enqueueing: BuildRunner may start synchronously from enqueue().
    // FR: Enregistre l'agrégat avant la mise en file : BuildRunner peut démarrer de façon synchrone depuis enqueue().
    m_jobProgress.insert(job->id(), JobProgress{total, total, true});

    // EN: Deterministic order: versions outer loop, platforms inner loop.
    // FR: Ordre déterministe : versions en boucle externe, plateformes en boucle interne.
    for (const QString &version : job->ueVersions()) {
        for (const QString &platform : job->platforms()) {
            BuildRunner::BuildTask task;
            task.jobId        = job->id();
            task.pluginPath   = job->pluginPath();
            task.distPath     = job->distPath();
            task.ueVersion    = version;
            task.platform     = platform;
            task.buildProfile = job->buildProfile();
            task.optFAB       = job->optFAB();
            task.optZIP       = job->optZIP();
            task.optCleanInter= job->optCleanInter();
            task.optCleanBin  = job->optCleanBin();
            task.optValidation= job->optValidation();
            m_runner->enqueue(task);
        }
    }
}

// EN: Shared input gate for add/update/start/buildNow. It normalizes the output folder as a side effect.
// FR: Porte d'entrée commune des entrées pour add/update/start/buildNow. Elle normalise le dossier de sortie en effet de bord.
bool BuildQueue::validateJobInput(const QString &pluginPath,
                                  const QString &distPath,
                                  const QStringList &ueVersions,
                                  const QStringList &platforms,
                                  QString *error,
                                  QString *normalizedDistPath) const
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    // EN: Whitespace-only counts as empty; the UI often leaves a trailing space in text fields.
    // FR: Un chemin composé uniquement d'espaces compte comme vide ; l'interface laisse souvent un espace final.
    if (pluginPath.trimmed().isEmpty())
        return fail("Select a .uplugin file.");
    if (!BuildRunner::isSafeCommandValue(pluginPath))
        return fail("The plugin path contains characters that are not allowed.");

    // EN: Must be an existing regular file with the .uplugin extension (case-insensitive).
    // FR: Doit être un fichier régulier existant avec l'extension .uplugin (insensible à la casse).
    const QFileInfo plugin(pluginPath);
    if (!plugin.isFile())
        return fail("Plugin file not found: " + pluginPath);
    if (plugin.suffix().compare("uplugin", Qt::CaseInsensitive) != 0)
        return fail("The selected file must have a .uplugin extension.");

    // EN: Empty output falls back to the configured default, so the user can create jobs without choosing a folder.
    // FR: Une sortie vide utilise le défaut configuré, l'utilisateur peut donc créer des jobs sans choisir de dossier.
    QString output = distPath.trimmed();
    if (output.isEmpty() && m_settings)
        output = m_settings->defaultDistPath();
    if (output.isEmpty())
        return fail("Select an output folder (or configure a default one).");
    if (!BuildRunner::isSafeCommandValue(output))
        return fail("The output path contains characters that are not allowed.");

    // EN: Normalize to an absolute, cleaned path and create it eagerly so UBT never races with folder creation.
    // FR: Normalise en chemin absolu et nettoyé, et le crée immédiatement pour qu'UBT ne coure jamais après la création du dossier.
    output = QDir::cleanPath(QFileInfo(output).absoluteFilePath());
    if (!QDir{}.mkpath(output))
        return fail("Cannot create output folder: " + output);

    if (ueVersions.isEmpty())
        return fail("Select at least one Unreal Engine version.");
    if (platforms.isEmpty())
        return fail("Select at least one platform.");

    // EN: Every element is checked, not just the first: a single hostile/stale value must reject the whole job.
    // FR: Chaque élément est contrôlé, pas seulement le premier : une seule valeur hostile/obsolète doit rejeter tout le job.
    for (const QString &version : ueVersions) {
        if (!BuildRunner::isSafeVersion(version))
            return fail("Invalid UE version: " + version);
    }
    for (const QString &platform : platforms) {
        if (!BuildRunner::isSafePlatform(platform))
            return fail("Invalid platform: " + platform);
    }

    // EN: Only assign on success; callers keep their previous folder if validation failed.
    // FR: N'affecte qu'en cas de succès ; les appelants conservent leur dossier précédent si la validation a échoué.
    if (normalizedDistPath)
        *normalizedDistPath = output;

    return true;
}

// EN: Priority mapping used by the stable sort in startQueue(); unknown labels are normal priority.
// FR: Correspondance de priorité utilisée par le tri stable de startQueue() ; les libellés inconnus sont de priorité normale.
int BuildQueue::priorityRank(const QString &priority)
{
    if (priority == "Urgent")
        return 2;
    if (priority == "High")
        return 1;
    return 0;
}

// EN: Running is an aggregate of three sources, so it stays true across the gaps between tasks of one job.
// FR: L'état d'exécution agrège trois sources, il reste donc vrai pendant les intervalles entre les tâches d'un même job.
void BuildQueue::recomputeRunning()
{
    const bool running = m_runner->isRunning()
                      || m_runner->hasPendingTasks()
                      || !m_jobProgress.isEmpty();

    // EN: Emit only on transitions to avoid useless QML re-evaluations.
    // FR: N'émet qu'aux transitions pour éviter des réévaluations QML inutiles.
    if (m_running != running) {
        m_running = running;
        emit runningChanged();
    }
}

// EN: Best-effort persistence: failures are reported but never roll back the in-memory action.
// FR: Persistance au mieux : les échecs sont signalés mais n'annulent jamais l'action en mémoire.
void BuildQueue::persist()
{
    if (m_storage && !m_storage->save(m_model))
        emit errorOccurred("Could not save the build queue.");
}
