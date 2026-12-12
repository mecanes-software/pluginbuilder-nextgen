#include "buildrunner.h"
#include "settingsmanager.h"
#include "ziphelper.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

/**
 * @file buildrunner.cpp
 * @brief EN: Implements the BuildRunner QProcess cycle, argument validation, output parsing, timeout/kill handling and ZIP post-processing.
 *        FR: Implémente le cycle QProcess de BuildRunner, la validation des arguments, l'analyse de sortie, la gestion timeout/kill et le post-traitement ZIP.
 */

namespace {

constexpr int kMaxLogLineLength = 4000; ///< EN: Maximum number of characters kept per emitted log line; longer lines are truncated with an ellipsis. / FR: Nombre maximal de caractères conservés par ligne de log émise ; les lignes plus longues sont tronquées avec une ellipse.
constexpr qint64 kMaxUnterminatedOutput = 1024 * 1024; ///< EN: Safety threshold (1 MiB) for output that never contains a newline, preventing unbounded buffer growth. / FR: Seuil de sécurité (1 Mio) pour une sortie sans saut de ligne, évitant une croissance illimitée du tampon.

/**
 * @brief EN: Decodes a raw console chunk as UTF-8, falling back to the local 8-bit encoding when replacement characters appear.
 *        FR: Décode un bloc console brut en UTF-8, avec repli sur l'encodage local 8 bits quand des caractères de remplacement apparaissent.
 *
 * EN: UBT and MSVC tools do not always emit UTF-8 (Windows code pages are common), so a failed UTF-8 decode
 *     is retried with QString::fromLocal8Bit() to keep accented paths and messages readable.
 * FR: UBT et les outils MSVC n'émettent pas toujours de l'UTF-8 (les pages de code Windows sont courantes), donc
 *     un décodage UTF-8 échoué est retenté avec QString::fromLocal8Bit() pour garder lisibles les chemins et
 *     messages accentués.
 *
 * @param data EN: Raw bytes read from the QProcess channel. / FR: Octets bruts lus depuis le canal QProcess.
 * @return EN: Decoded text ready to be trimmed, parsed and logged. / FR: Texte décodé prêt à être rogné, analysé et journalisé.
 */
QString decodeConsole(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    // EN: The replacement character signals that the UTF-8 assumption was wrong; retry with the system code page.
    // FR: Le caractère de remplacement indique que l'hypothèse UTF-8 était fausse ; on retente avec la page de code système.
    if (text.contains(QChar::ReplacementCharacter))
        text = QString::fromLocal8Bit(data);
    return text;
}

/**
 * @brief EN: Performs a lightweight structural validation of a .uplugin file before UBT is launched.
 *        FR: Effectue une validation structurelle légère d'un fichier .uplugin avant le lancement d'UBT.
 *
 * EN: The file is opened read-only and at most 4 MiB are parsed as JSON. It must parse without error, have a
 *     JSON object as root and contain the mandatory "FileVersion" key. An empty string means success; otherwise
 *     the returned message is ready to be logged and shown as the task failure reason.
 * FR: Le fichier est ouvert en lecture seule et au plus 4 Mio sont analysés en JSON. Il doit s'analyser sans
 *     erreur, avoir un objet JSON comme racine et contenir la clé obligatoire "FileVersion". Une chaîne vide
 *     signifie le succès ; sinon le message retourné peut être journalisé et affiché comme raison de l'échec.
 *
 * @param path EN: Path to the .uplugin file. / FR: Chemin du fichier .uplugin.
 * @return EN: Empty string on success, human-readable error message otherwise. / FR: Chaîne vide en cas de succès, message d'erreur lisible sinon.
 */
QString validateUplugin(const QString &path)
{
    QFile file(path);
    // EN: Unreadable file (permissions, deleted after selection) is reported immediately.
    // FR: Un fichier illisible (droits, supprimé après sélection) est signalé immédiatement.
    if (!file.open(QIODevice::ReadOnly))
        return "Cannot open plugin file: " + path;

    // EN: 4 MiB is a generous upper bound for descriptor files and protects against accidentally huge files.
    // FR: 4 Mio est une borne supérieure généreuse pour des fichiers descripteurs et protège contre des fichiers accidentellement énormes.
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.read(4 * 1024 * 1024), &error);
    if (error.error != QJsonParseError::NoError)
        return "Invalid .uplugin JSON: " + error.errorString();
    // EN: A .uplugin must be a JSON object, not an array or scalar.
    // FR: Un .uplugin doit être un objet JSON, pas un tableau ni un scalaire.
    if (!doc.isObject())
        return "Invalid .uplugin: root must be a JSON object";
    // EN: FileVersion is the minimal key UBT expects; its absence usually means the wrong file was selected.
    // FR: FileVersion est la clé minimale attendue par UBT ; son absence signifie souvent qu'un mauvais fichier a été sélectionné.
    if (!doc.object().contains("FileVersion"))
        return "Invalid .uplugin: missing FileVersion";

    return {};
}

} // namespace

// ── Constructeur ──────────────────────────────────────────────────────────────
// EN: Owns the process, timer and ZIP helper; all signals are connected once and reused for every task.
// FR: Possède le processus, le timer et le helper ZIP ; tous les signaux sont connectés une fois et réutilisés pour chaque tâche.
BuildRunner::BuildRunner(SettingsManager *settings, QObject *parent)
    : QObject{parent}
    , m_settings{settings}
    , m_process{new QProcess(this)}
    , m_timeoutTimer{new QTimer(this)}
    , m_zipHelper{new ZipHelper(this)}
{
    // Fusionne stdout et stderr : les erreurs UBT ne sont plus perdues et
    // l'ordre chronologique est conservé.
    // EN: MergedChannels also makes readyReadStandardOutput the single entry point for both streams.
    // FR: MergedChannels fait aussi de readyReadStandardOutput le point d'entrée unique des deux flux.
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    // EN: Null stdin: UBT must never wait for interactive console input in a GUI build.
    // FR: stdin nul : UBT ne doit jamais attendre une saisie console interactive dans un build GUI.
    m_process->setStandardInputFile(QProcess::nullDevice());

    // EN: One timeout per task: startNext() re-arms it, completeTask() stops it.
    // FR: Un timeout par tâche : startNext() le réarme, completeTask() l'arrête.
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(kBuildTimeoutMs);

    // EN: Normal output path: read parsed lines, handle normal/crash exit, handle start failures.
    // FR: Chemin de sortie normal : lire les lignes analysées, gérer la fin normale/crash, gérer les échecs de démarrage.
    connect(m_process, &QProcess::readyReadStandardOutput, this, &BuildRunner::onReadyRead);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &BuildRunner::onProcessExit);
    connect(m_process, &QProcess::errorOccurred, this, &BuildRunner::onProcessError);
    // EN: The timer fires onTimeout(), which kills the tree and completes the task as failed.
    // FR: Le timer déclenche onTimeout(), qui tue l'arbre et conclut la tâche en échec.
    connect(m_timeoutTimer, &QTimer::timeout, this, &BuildRunner::onTimeout);

    // EN: ZIP phase: the helper reports through two distinct signals; both are filtered by job id and m_taskActive.
    // FR: Phase ZIP : le helper rapporte via deux signaux distincts ; les deux sont filtrés par id de job et m_taskActive.
    connect(m_zipHelper, &ZipHelper::zipFinished, this, &BuildRunner::onZipFinished);
    connect(m_zipHelper, &ZipHelper::zipError,    this, &BuildRunner::onZipError);
}

// ── enqueue : ajoute une tâche à la file ─────────────────────────────────────
// EN: Copy into the FIFO, then opportunistically start: only when truly idle (no process, no active task, not paused).
// FR: Copie dans la file FIFO, puis tentative de démarrage : uniquement si réellement inactif (aucun processus, aucune tâche active, pas de pause).
void BuildRunner::enqueue(const BuildTask &task)
{
    m_queue.enqueue(task);
    if (!isRunning() && !m_taskActive && !m_paused)
        startNext();
}

// ── setPaused : suspend ou reprend le démarrage des tâches ───────────────────
// EN: Pause is a gate on startNext(), never a kill: the running UBT process is left untouched.
// FR: La pause est une barrière sur startNext(), jamais un kill : le processus UBT en cours n'est pas touché.
void BuildRunner::setPaused(bool paused)
{
    // EN: Idempotent: no signal, no start attempt when the state does not change.
    // FR: Idempotent : aucun signal ni tentative de démarrage quand l'état ne change pas.
    if (m_paused == paused)
        return;

    m_paused = paused;
    // EN: On resume, immediately drain the queue if nothing is currently executing.
    // FR: À la reprise, vide immédiatement la file si rien ne s'exécute actuellement.
    if (!m_paused && !isRunning() && !m_taskActive && !m_queue.isEmpty())
        startNext();
}

// ── cancel : annule les tâches d'un jobId donné ───────────────────────────────
// EN: Two-phase cancellation: first drop matching queued tasks, then stop the active task if it belongs to the job.
// FR: Annulation en deux temps : retirer les tâches en file du job, puis stopper la tâche active si elle lui appartient.
void BuildRunner::cancel(const QString &jobId)
{
    // EN: Rebuild the queue without the job's pending tasks, preserving the order of all other tasks.
    // FR: Reconstruit la file sans les tâches en attente du job, en préservant l'ordre de toutes les autres tâches.
    QQueue<BuildTask> kept;
    while (!m_queue.isEmpty()) {
        const BuildTask task = m_queue.dequeue();
        if (task.jobId != jobId)
            kept.enqueue(task);
    }
    m_queue = kept;

    if (m_current.jobId == jobId && m_taskActive) {
        if (m_zipStarted) {
            // EN: ZIP phase: cancel the archive job and conclude immediately; no process is running.
            // FR: Phase ZIP : annule le job d'archive et conclut immédiatement ; aucun processus ne tourne.
            m_zipHelper->cancel();
            m_zipStarted = false;
            completeTask(false);
        } else {
            // EN: Build phase: kill UBT and its children, then wait at most 5 s for QProcess to report the exit.
            // FR: Phase build : tue UBT et ses enfants, puis attend au plus 5 s que QProcess signale la sortie.
            killProcessTree();
            QTimer::singleShot(5000, this, [this] {
                // EN: Watchdog: if finished() never arrived (stuck process), force completion as failed.
                // FR: Chien de garde : si finished() n'arrive jamais (processus bloqué), force la conclusion en échec.
                if (m_taskActive && !isRunning())
                    completeTask(false);
            });
        }
        return;
    }

    // EN: Nothing left at all: notify BuildQueue so it can recompute its running state.
    // FR: Plus rien du tout : notifie BuildQueue pour qu'elle recalcule son état d'exécution.
    if (m_queue.isEmpty() && !isRunning() && !m_taskActive)
        emit allFinished();
}

// ── cancelAll : stoppe tout ───────────────────────────────────────────────────
// EN: Same policy as cancel() but the whole queue is dropped, regardless of job id.
// FR: Même politique que cancel() mais toute la file est abandonnée, quel que soit l'id de job.
void BuildRunner::cancelAll()
{
    m_queue.clear();
    if (m_taskActive) {
        if (m_zipStarted) {
            // EN: An archive is being produced: cancel it and fail the task immediately.
            // FR: Une archive est en cours : l'annuler et faire échouer la tâche immédiatement.
            m_zipHelper->cancel();
            m_zipStarted = false;
            completeTask(false);
        } else {
            // EN: Kill the tree and rely on finished(), with the same five-second watchdog as cancel().
            // FR: Tue l'arbre et s'appuie sur finished(), avec le même chien de garde de cinq secondes que cancel().
            killProcessTree();
            QTimer::singleShot(5000, this, [this] {
                if (m_taskActive && !isRunning())
                    completeTask(false);
            });
        }
        return;
    }

    // EN: Idle: still emit allFinished() because the queue was emptied.
    // FR: Au repos : émettre quand même allFinished() puisque la file a été vidée.
    emit allFinished();
}

// ── startNext : démarre la prochaine tâche de la file ────────────────────────
// EN: Single entry point for starting work. Every early return leaves the state consistent for the next call.
// FR: Point d'entrée unique du démarrage. Chaque retour anticipé laisse l'état cohérent pour l'appel suivant.
void BuildRunner::startNext()
{
    // EN: Re-entrancy / pause gates: one process at a time and no dequeue while paused.
    // FR: Barrières de ré-entrance / pause : un seul processus à la fois et aucun dépilage pendant la pause.
    if (m_paused || isRunning() || m_taskActive)
        return;

    if (m_queue.isEmpty()) {
        // EN: Nothing to do: BuildQueue uses this to leave the "running" state.
        // FR: Rien à faire : BuildQueue s'en sert pour quitter l'état "running".
        emit allFinished();
        return;
    }

    // EN: The task becomes current before any validation so all early errors can be attributed to its job.
    // FR: La tâche devient courante avant toute validation afin que chaque erreur précoce soit attribuée à son job.
    m_current = m_queue.dequeue();
    m_sawError = false;
    m_zipStarted = false;

    QString error;
    if (!validateTask(m_current, &error)) {
        // EN: Pre-flight rejection: m_taskActive is still false, so taskFinished() is emitted directly (not via completeTask()).
        // FR: Rejet avant démarrage : m_taskActive est encore faux, taskFinished() est donc émis directement (pas via completeTask()).
        emit logLine(m_current.jobId, "ERROR", "Invalid build task: " + error);
        emit taskFinished(m_current.jobId, false);
        // EN: Queued re-invocation instead of recursion: lets BuildQueue consume the failure and keeps the stack flat.
        // FR: Ré-invocation en file au lieu d'une récursion : laisse BuildQueue consommer l'échec et garde une pile plate.
        QMetaObject::invokeMethod(this, &BuildRunner::startNext, Qt::QueuedConnection);
        return;
    }

    if (m_current.optValidation) {
        // EN: Optional JSON sanity check: fail before spawning UBT if the descriptor is unreadable or malformed.
        // FR: Vérification JSON optionnelle : échouer avant de lancer UBT si le descripteur est illisible ou malformé.
        const QString validationError = validateUplugin(m_current.pluginPath);
        if (!validationError.isEmpty()) {
            emit logLine(m_current.jobId, "ERROR", validationError);
            emit taskFinished(m_current.jobId, false);
            QMetaObject::invokeMethod(this, &BuildRunner::startNext, Qt::QueuedConnection);
            return;
        }
        emit logLine(m_current.jobId, "INFO", "Plugin validation passed");
    }

    // EN: Resolve the configured RunUBT.bat and require an existing file; an empty settings value fails here.
    // FR: Résout le RunUBT.bat configuré et exige un fichier existant ; une valeur vide en configuration échoue ici.
    const QString path = ubtPath(m_current.ueVersion);
    if (path.isEmpty() || !QFileInfo(path).isFile()) {
        emit logLine(m_current.jobId, "ERROR",
                     "UBT not configured for UE " + m_current.ueVersion);
        emit taskFinished(m_current.jobId, false);
        QMetaObject::invokeMethod(this, &BuildRunner::startNext, Qt::QueuedConnection);
        return;
    }

    // EN: The root output folder must exist before UBT writes into it.
    // FR: Le dossier de sortie racine doit exister avant qu'UBT n'y écrive.
    if (!QDir{}.mkpath(m_current.distPath)) {
        emit logLine(m_current.jobId, "ERROR",
                     "Cannot create output directory: " + m_current.distPath);
        emit taskFinished(m_current.jobId, false);
        QMetaObject::invokeMethod(this, &BuildRunner::startNext, Qt::QueuedConnection);
        return;
    }

    // Le dossier de package inclut l'UUID court du job pour éviter que deux
    // jobs (Production/Debug, versions métier...) s'écrasent mutuellement.
    // EN: Create the per-task package folder; its failure is not fatal (UBT reports it), unlike distPath.
    // FR: Crée le dossier de package de la tâche ; son échec n'est pas fatal (UBT le signalera), contrairement à distPath.
    const QString packageDir = packageDirFor(m_current);
    QDir{}.mkpath(packageDir);

    // EN: From here on the task is considered active: taskFinished() must now go through completeTask().
    // FR: À partir d'ici la tâche est considérée active : taskFinished() doit désormais passer par completeTask().
    m_taskActive = true;
    emit taskStarted(m_current.jobId, m_current.ueVersion, m_current.platform);

    // EN: UBT resolves relative plugin paths from the plugin folder, so it becomes the process working directory.
    // FR: UBT résout les chemins relatifs du plugin depuis son dossier, qui devient donc le dossier de travail du processus.
    m_process->setWorkingDirectory(QFileInfo(m_current.pluginPath).absolutePath());
    m_process->setProgram(path);
    m_process->setArguments(buildUBTArgs(m_current));
    // EN: Arm the two-hour budget just before start; completeTask() stops it, onTimeout() consumes it.
    // FR: Arme le budget de deux heures juste avant le démarrage ; completeTask() l'arrête, onTimeout() le consomme.
    m_timeoutTimer->start();
    m_process->start();
}

// ── onReadyRead : lit la sortie UBT ligne par ligne (stdout + stderr) ────────
// EN: Bounded streaming parser: complete lines only, blank lines dropped, overlong lines truncated, error state latched.
// FR: Analyseur de flux borné : lignes complètes uniquement, lignes vides ignorées, lignes trop longues tronquées, état d'erreur mémorisé.
void BuildRunner::onReadyRead()
{
    // EN: canReadLine() guarantees a full line is buffered, so no partial line is parsed or logged.
    // FR: canReadLine() garantit qu'une ligne complète est en tampon, aucune ligne partielle n'est donc analysée ni journalisée.
    while (m_process->canReadLine()) {
        QString line = decodeConsole(m_process->readLine()).trimmed();
        if (line.isEmpty())
            continue;
        // EN: Cap pathological lines (minified JSON, binary garbage) to keep logs and UI responsive.
        // FR: Borne les lignes pathologiques (JSON minifié, déchets binaires) pour garder logs et interface réactifs.
        if (line.size() > kMaxLogLineLength)
            line = line.left(kMaxLogLineLength) + "…";

        const int pct = parseProgress(line);
        const QString level = parseLevel(line);

        // EN: Latch any error-classified line: UBT sometimes exits with code 0 despite logged errors.
        // FR: Mémorise toute ligne classée erreur : UBT sort parfois avec le code 0 malgré des erreurs journalisées.
        if (level == "ERROR")
            m_sawError = true;

        // EN: Only lines carrying a "[X/Y]" counter produce a progress signal.
        // FR: Seules les lignes portant un compteur "[X/Y]" produisent un signal de progression.
        if (pct >= 0)
            emit progressChanged(m_current.jobId, pct);

        emit logLine(m_current.jobId, level, line);
    }

    // Évite qu'une sortie sans saut de ligne ne fasse grossir le buffer.
    // EN: Drain runaway output that never terminates a line; keep only a bounded prefix and warn once per chunk.
    // FR: Vide une sortie qui ne termine jamais de ligne ; ne garde qu'un préfixe borné et avertit une fois par bloc.
    if (m_process->bytesAvailable() > kMaxUnterminatedOutput) {
        const QString chunk = decodeConsole(m_process->readAll()).left(kMaxLogLineLength);
        if (!chunk.isEmpty())
            emit logLine(m_current.jobId, "WARN", chunk + "…");
    }
}

// ── onProcessExit : UBT s'est terminé ────────────────────────────────────────
// EN: Interprets the exit triple (status, code, latched error) and hands the verdict to finishCurrentTask().
// FR: Interprète le triplet de sortie (statut, code, erreur mémorisée) et confie le verdict à finishCurrentTask().
void BuildRunner::onProcessExit(int exitCode, QProcess::ExitStatus status)
{
    // EN: A late signal from an already completed/cancelled task must not be counted twice.
    // FR: Un signal tardif d'une tâche déjà conclue/annulée ne doit pas être compté deux fois.
    if (!m_taskActive)
        return; /* EN: Late signal from an already completed process. / FR: Signal tardif d'un process déjà conclu. */

    // EN: Success requires a normal exit, code 0 and no parsed ERROR line.
    // FR: Le succès exige une sortie normale, le code 0 et aucune ligne ERROR analysée.
    const bool success = (status == QProcess::NormalExit)
                      && exitCode == 0
                      && !m_sawError;

    // EN: Log the most actionable cause first: crash, non-zero code, then output-level errors.
    // FR: Journalise d'abord la cause la plus exploitable : crash, code non nul, puis erreurs dans la sortie.
    if (status != QProcess::NormalExit)
        emit logLine(m_current.jobId, "ERROR", "UBT crashed");
    else if (exitCode != 0)
        emit logLine(m_current.jobId, "ERROR",
                     QString("UBT exited with code %1").arg(exitCode));
    else if (m_sawError)
        emit logLine(m_current.jobId, "ERROR",
                     "UBT reported errors on its output");

    // EN: finishCurrentTask() may defer completion until the optional ZIP export ends.
    // FR: finishCurrentTask() peut différer la conclusion jusqu'à la fin de l'export ZIP optionnel.
    finishCurrentTask(success);
}

// ── onProcessError : QProcess n'a pas pu démarrer UBT ────────────────────────
// EN: Only FailedToStart is terminal here; every other error is followed by finished(), handled by onProcessExit().
// FR: Seul FailedToStart est terminal ici ; toute autre erreur est suivie de finished(), traitée par onProcessExit().
void BuildRunner::onProcessError(QProcess::ProcessError error)
{
    if (!m_taskActive)
        return;

    // Sur crash, Qt émet errorOccurred(Crashed) puis finished(CrashExit).
    // Seul FailedToStart n'émet pas finished() : on conclut uniquement ce cas.
    // EN: Calling completeTask() for the other error kinds would emit taskFinished() twice.
    // FR: Appeler completeTask() pour les autres types d'erreur émettrait taskFinished() deux fois.
    if (error == QProcess::FailedToStart) {
        emit logLine(m_current.jobId, "ERROR",
                     "Failed to start UBT: " + m_process->errorString());
        completeTask(false);
    }
}

// EN: Timeout handler: two hours is a hard ceiling for a single UBT invocation.
// FR: Gestionnaire de timeout : deux heures est un plafond dur pour une invocation UBT unique.
void BuildRunner::onTimeout()
{
    if (!m_taskActive)
        return;

    emit logLine(m_current.jobId, "ERROR",
                 "Build timed out after 2 hours; terminating process tree");
    // EN: Kill the tree first so compile/link children stop consuming CPU, then fail the task immediately.
    // FR: Tue d'abord l'arbre pour arrêter les enfants compilation/édition de liens, puis fait échouer la tâche immédiatement.
    killProcessTree();
    completeTask(false);
}

// ── onZipFinished / onZipError ───────────────────────────────────────────────
// EN: ZIP callbacks are accepted only for the active task of the same job; stale callbacks are ignored.
// FR: Les callbacks ZIP ne sont acceptés que pour la tâche active du même job ; les callbacks obsolètes sont ignorés.
void BuildRunner::onZipFinished(const QString &jobId, bool success, const QString &zipPath)
{
    if (!m_taskActive || jobId != m_current.jobId)
        return;

    m_zipStarted = false;
    if (success) {
        // EN: Archive produced: the task (build + deliverable) is fully successful.
        // FR: Archive produite : la tâche (build + livrable) est entièrement réussie.
        emit logLine(jobId, "SUCCESS", "ZIP export created: " + zipPath);
        completeTask(true);
    } else {
        // EN: Build succeeded but the requested archive failed, so the atomic task fails as a whole.
        // FR: Le build a réussi mais l'archive demandée a échoué, la tâche atomique échoue donc globalement.
        emit logLine(jobId, "ERROR", "ZIP export failed");
        completeTask(false);
    }
}

void BuildRunner::onZipError(const QString &jobId, const QString &reason)
{
    if (!m_taskActive || jobId != m_current.jobId)
        return;

    // EN: ZipHelper reported an exception/IO problem: log the reason and fail the task.
    // FR: ZipHelper a signalé une exception/un problème d'E/S : journaliser la raison et faire échouer la tâche.
    m_zipStarted = false;
    emit logLine(jobId, "ERROR", "ZIP export error: " + reason);
    completeTask(false);
}

// ── finishCurrentTask : conclut ou enchaîne sur l'export ZIP ─────────────────
// EN: Post-build pipeline: (success) cleanup -> (success && requested) ZIP -> completeTask().
// FR: Pipeline post-build : (succès) nettoyage -> (succès && demandé) ZIP -> completeTask().
void BuildRunner::finishCurrentTask(bool success)
{
    if (!m_taskActive)
        return;

    const QString packageDir = packageDirFor(m_current);

    // Nettoie avant l'archive pour que le ZIP ne contienne pas les dossiers
    // Intermediate/Binaries demandés à la suppression.
    // EN: Cleanup only on success, and before zipping, so the archive reflects the requested exclusions.
    // FR: Nettoyage uniquement en cas de succès, et avant le zip, afin que l'archive reflète les exclusions demandées.
    if (success)
        postProcess(m_current, packageDir);

    // EN: Start the ZIP only if requested, not already running, the folder exists and the helper is idle.
    // FR: Démarre le ZIP seulement s'il est demandé, pas déjà lancé, que le dossier existe et que le helper est libre.
    if (success && m_current.optZIP && !m_zipStarted
        && QFileInfo(packageDir).isDir() && !m_zipHelper->isRunning()) {
        m_zipStarted = true;
        emit logLine(m_current.jobId, "INFO", "Creating ZIP export…");
        // EN: Asynchronous export: return now and let onZipFinished()/onZipError() call completeTask().
        // FR: Export asynchrone : retour immédiat, onZipFinished()/onZipError() appellera completeTask().
        m_zipHelper->zipAsync(m_current.jobId, packageDir,
                              packageDir + QStringLiteral(".zip"));
        return;
    }

    // EN: No ZIP phase (disabled, failed build, missing folder or busy helper): conclude immediately.
    // FR: Pas de phase ZIP (désactivée, build échoué, dossier absent ou helper occupé) : conclure immédiatement.
    completeTask(success);
}

// ── completeTask : émet taskFinished une seule fois et enchaîne ──────────────
// EN: Single completion point. The m_taskActive guard makes timeout/kill/late-signal races harmless.
// FR: Point de conclusion unique. La garde m_taskActive rend inoffensives les courses timeout/kill/signal tardif.
void BuildRunner::completeTask(bool success)
{
    if (!m_taskActive)
        return;

    // EN: Disarm the timeout before anything else; the task is over whatever the cause.
    // FR: Désarme le timeout avant tout le reste ; la tâche est finie quelle qu'en soit la cause.
    m_timeoutTimer->stop();
    m_taskActive = false;

    // EN: Capture what the next task needs before clearing the current slot.
    // FR: Capture ce dont la tâche suivante a besoin avant d'effacer l'emplacement courant.
    const QString jobId = m_current.jobId;
    const bool hasNext = !m_queue.isEmpty();
    m_current = BuildTask{};
    m_zipStarted = false;

    // EN: Exactly one taskFinished() per task; BuildQueue aggregates it into the job counter.
    // FR: Exactement un taskFinished() par tâche ; BuildQueue l'agrège dans le compteur du job.
    emit taskFinished(jobId, success);

    // EN: Chain through the event loop to avoid recursion; respect pause and stop when the queue is empty.
    // FR: Enchaîne via la boucle d'événements pour éviter la récursion ; respecte la pause et s'arrête quand la file est vide.
    if (!m_paused && hasNext)
        QMetaObject::invokeMethod(this, &BuildRunner::startNext, Qt::QueuedConnection);
    else if (!hasNext)
        emit allFinished();
}

// ── buildUBTArgs : construit la liste d'arguments pour UBT ───────────────────
// EN: Pure translation from BuildTask to the BuildPlugin command line; no validation here.
// FR: Traduction pure de BuildTask vers la ligne de commande BuildPlugin ; aucune validation ici.
QStringList BuildRunner::buildUBTArgs(const BuildTask &task)
{
    // EN: Production maps to Shipping, Debug to Development; validateTask() guarantees only these two profiles.
    // FR: Production correspond à Shipping, Debug à Development ; validateTask() garantit que ces deux profils seulement arrivent ici.
    const QString config = (task.buildProfile == "Debug")
                               ? QStringLiteral("Development")
                               : QStringLiteral("Shipping");

    // EN: Argument order is stable and matches RunUBT.bat's expected BuildPlugin syntax.
    // FR: L'ordre des arguments est stable et correspond à la syntaxe BuildPlugin attendue par RunUBT.bat.
    return {
        QStringLiteral("BuildPlugin"),
        QStringLiteral("-Plugin=") + task.pluginPath,
        QStringLiteral("-Package=") + packageDirFor(task),
        QStringLiteral("-TargetPlatforms=") + task.platform,
        QStringLiteral("-Configuration=") + config
    };
}

// ── packageDirFor : dossier de sortie unique par job/tâche ───────────────────
// EN: Deterministic naming: plugin base name, UE version, platform and short job UUID.
// FR: Nommage déterministe : nom de base du plugin, version UE, plateforme et UUID court du job.
QString BuildRunner::packageDirFor(const BuildTask &task)
{
    // EN: baseName() strips the .uplugin extension, e.g. "EOSAuth".
    // FR: baseName() retire l'extension .uplugin, par exemple "EOSAuth".
    const QString base = QFileInfo(task.pluginPath).baseName();
    // EN: Eight hex characters are enough to separate jobs while keeping paths readable.
    // FR: Huit caractères hexadécimaux suffisent à séparer les jobs tout en gardant des chemins lisibles.
    const QString suffix = task.jobId.left(8);
    return QDir(task.distPath).filePath(
        base + "_" + task.ueVersion + "_" + task.platform + "_" + suffix);
}

// ── postProcess : nettoyage optionnel après un build réussi ──────────────────
// EN: Destructive cleanup limited to the source plugin folder, with a root-path safety check.
// FR: Nettoyage destructif limité au dossier source du plugin, avec contrôle de sécurité sur la racine.
void BuildRunner::postProcess(const BuildTask &task, const QString &packageDir)
{
    // EN: Parameter kept for future package-side cleanup; current implementation only cleans the plugin tree.
    // FR: Paramètre conservé pour un futur nettoyage côté package ; l'implémentation actuelle ne nettoie que l'arborescence du plugin.
    Q_UNUSED(packageDir)

    const QDir pluginDir(QFileInfo(task.pluginPath).absolutePath());
    const QString root = QDir::cleanPath(pluginDir.absolutePath());
    // EN: Refuse an empty path or "C:/" / "/": removeRecursively() would be catastrophic there.
    // FR: Refuse un chemin vide ou "C:/" / "/" : removeRecursively() y serait catastrophique.
    if (root.isEmpty() || root == QDir::rootPath())
        return;

    // EN: Helper that recursively deletes <root>/<name> and logs the removal only when it succeeded.
    // FR: Helper qui supprime récursivement <root>/<name> et journalise la suppression uniquement en cas de succès.
    auto removeSubdir = [&](const QString &name) {
        const QString path = QDir(root).filePath(name);
        if (QFileInfo(path).isDir() && QDir(path).removeRecursively())
            emit logLine(task.jobId, "INFO", "Removed " + path);
    };

    if (task.optCleanInter)
        removeSubdir("Intermediate");
    if (task.optCleanBin)
        removeSubdir("Binaries");

}

// ── ubtPath : chemin vers RunUBT.bat pour une version donnée ─────────────────
// EN: Null-safe settings lookup; the caller still checks that the file exists.
// FR: Interrogation de la configuration tolérante au null ; l'appelant vérifie ensuite que le fichier existe.
QString BuildRunner::ubtPath(const QString &ueVersion) const
{
    return m_settings ? m_settings->ubtPathForVersion(ueVersion) : QString{};
}

// ── Validation des valeurs utilisées sur la ligne de commande ────────────────
// EN: Command-line hardening: even though QProcess avoids a shell, UBT is a .bat, so cmd.exe parses the arguments.
// FR: Durcissement de la ligne de commande : même si QProcess évite un shell, UBT est un .bat, donc cmd.exe analyse les arguments.
bool BuildRunner::isSafeCommandValue(const QString &value)
{
    // EN: Empty values and absurd lengths are rejected before any regex work.
    // FR: Les valeurs vides et les longueurs absurdes sont rejetées avant tout travail de regex.
    if (value.isEmpty() || value.size() > 4096)
        return false;

    // Caractères interprétés par cmd.exe même entre guillemets ou capables
    // de casser l'argumentation CRT.
    // EN: Includes double quote and CR/LF, which can escape an argument or inject a second command line.
    // FR: Inclut le guillemet double et CR/LF, qui peuvent échapper un argument ou injecter une seconde ligne de commande.
    static const QRegularExpression forbidden(R"([&|<>^%!"\r\n])");
    return !forbidden.match(value).hasMatch();
}

bool BuildRunner::isSafePlatform(const QString &platform)
{
    // EN: UBT platform identifiers are simple tokens (Win64, Linux, Mac, Android...), max 32 chars.
    // FR: Les identifiants de plateforme UBT sont des jetons simples (Win64, Linux, Mac, Android...), 32 caractères max.
    static const QRegularExpression re(R"(^[A-Za-z][A-Za-z0-9_]{0,31}$)");
    // EN: Belt and braces: the pattern already excludes metacharacters, but the shared check documents intent.
    // FR: Ceinture et bretelles : le motif exclut déjà les métacaractères, mais le contrôle partagé documente l'intention.
    return re.match(platform).hasMatch() && isSafeCommandValue(platform);
}

bool BuildRunner::isSafeVersion(const QString &version)
{
    // EN: Exactly one dot and one/two digits per component: "5.3", "5.4", "10.2"; nothing else reaches paths.
    // FR: Exactement un point et un/deux chiffres par composant : "5.3", "5.4", "10.2" ; rien d'autre n'atteint les chemins.
    static const QRegularExpression re(R"(^\d{1,2}\.\d{1,2}$)");
    return re.match(version).hasMatch();
}

// EN: Ordered validation with fail-fast semantics; the first problem is stored in *error when provided.
// FR: Validation ordonnée à échec rapide ; le premier problème est stocké dans *error s'il est fourni.
bool BuildRunner::validateTask(const BuildTask &task, QString *error)
{
    // EN: Small helper that writes the reason and returns false, keeping each check a one-liner.
    // FR: Petit helper qui écrit la raison et retourne false, gardant chaque contrôle sur une ligne.
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    if (task.jobId.isEmpty())
        return fail("missing job id");
    // EN: Version and platform are embedded in paths/args, so they are validated before anything else.
    // FR: Version et plateforme sont intégrées aux chemins/arguments, elles sont donc validées en premier.
    if (!isSafeVersion(task.ueVersion))
        return fail("invalid UE version: " + task.ueVersion);
    if (!isSafePlatform(task.platform))
        return fail("invalid platform: " + task.platform);
    if (task.buildProfile != "Production" && task.buildProfile != "Debug")
        return fail("invalid build profile: " + task.buildProfile);

    // EN: Paths are checked for shell metacharacters before any filesystem or process operation.
    // FR: Les chemins sont contrôlés pour les métacaractères shell avant toute opération fichier ou processus.
    if (!isSafeCommandValue(task.pluginPath) || !isSafeCommandValue(task.distPath))
        return fail("plugin/output path contains forbidden characters");

    // EN: The plugin must exist and have the .uplugin extension (case-insensitive on Windows).
    // FR: Le plugin doit exister et avoir l'extension .uplugin (insensible à la casse sous Windows).
    const QFileInfo plugin(task.pluginPath);
    if (!plugin.isFile())
        return fail("plugin file not found: " + task.pluginPath);
    if (plugin.suffix().compare("uplugin", Qt::CaseInsensitive) != 0)
        return fail("plugin file must have a .uplugin extension");

    if (task.distPath.isEmpty())
        return fail("output directory is empty");

    return true;
}

// ── killProcessTree : tue le process et ses enfants ─────────────────────────
// EN: UBT is a .bat that spawns cl.exe/link.exe; killing only the batch wrapper would leave compilers running.
// FR: UBT est un .bat qui lance cl.exe/link.exe ; tuer seulement le wrapper batch laisserait les compilateurs actifs.
void BuildRunner::killProcessTree()
{
    if (!m_process || m_process->state() == QProcess::NotRunning)
        return;

#ifdef Q_OS_WIN
    // EN: taskkill /T walks the child tree and /F forces termination; 3 s bounds the wait so the UI never hangs.
    // FR: taskkill /T parcourt l'arbre des enfants et /F force la terminaison ; 3 s bornent l'attente pour ne jamais figer l'interface.
    const qint64 pid = m_process->processId();
    if (pid > 0) {
        QProcess killer;
        killer.setProgram(QStringLiteral("taskkill"));
        killer.setArguments({QStringLiteral("/PID"), QString::number(pid),
                             QStringLiteral("/T"), QStringLiteral("/F")});
        killer.start();
        killer.waitForFinished(3000);
    }
#endif

    // EN: Fallback / non-Windows path: ask QProcess to terminate its own direct child.
    // FR: Repli / chemin non Windows : demande à QProcess de terminer son enfant direct.
    m_process->kill();
}

// ── parseProgress : extrait le % depuis "[X/Y]" ───────────────────────────────
// EN: Simple regex matching the first "[X/Y]" counter found in the line.
// FR: Regex simple correspondant au premier compteur "[X/Y]" trouvé dans la ligne.
int BuildRunner::parseProgress(const QString &line) const
{
    static QRegularExpression re(R"(\[(\d+)/(\d+)\])");
    const auto match = re.match(line);
    // EN: No counter in this line: it is not a progress line.
    // FR: Aucun compteur dans cette ligne : ce n'est pas une ligne de progression.
    if (!match.hasMatch())
        return -1;

    bool okCurrent = false;
    bool okTotal = false;
    // EN: 64-bit parsing avoids overflow on huge counters before the final int conversion.
    // FR: L'analyse 64 bits évite tout débordement sur de gros compteurs avant la conversion finale en int.
    const qint64 current = match.captured(1).toLongLong(&okCurrent);
    const qint64 total = match.captured(2).toLongLong(&okTotal);
    if (!okCurrent || !okTotal || total <= 0)
        return -1;

    // EN: Integer percentage clamped to [0,100]; current can exceed total in odd UBT output.
    // FR: Pourcentage entier borné à [0,100] ; current peut dépasser total dans certaines sorties UBT.
    return int(qBound<qint64>(0LL, (current * 100) / total, 100LL));
}

// ── parseLevel : déduit INFO/WARN/ERROR/SUCCESS depuis le contenu ────────────
// EN: Case-insensitive keyword classification; ERROR wins over WARN and SUCCESS.
// FR: Classification par mots-clés insensible à la casse ; ERROR prime sur WARN et SUCCESS.
QString BuildRunner::parseLevel(const QString &line) const
{
    const QString lower = line.toLower();
    if (lower.contains("error:"))
        return "ERROR";
    if (lower.contains("warning:"))
        return "WARN";
    if (lower.contains("build successful") ||
        lower.contains("plugin built successfully"))
        return "SUCCESS";
    return "INFO";
}
