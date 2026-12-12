// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "ProcessTaskRunner.h"

#include "OutputParser.h"
#include "UatCommandBuilder.h"
#include "core/post/IArchiver.h"
#include "core/post/PostBuildPipeline.h"
#include "core/config/PlatformSupport.h"
#include "core/post/SystemZipArchiver.h"

#include <QDir>

namespace pb {

namespace {

/// EN: Build progress occupies 0-85%, the packaging pipeline the remaining 15%.
/// FR: La compilation occupe 0-85 %, le pipeline de packaging les 15 % restants.
constexpr int kBuildProgressCeiling = 85;

/*!
 * \brief EN: Pick an archiving backend for one runner.
 *        FR: Choisit un backend d'archivage pour un runner.
 *
 * EN: Each runner gets its own instance, so two tasks compressing at the same
 *     time never share a process or a destination path.
 *
 * FR: Chaque runner obtient sa propre instance, de sorte que deux taches qui
 *     compresses en meme temps ne partagent ni processus ni chemin de
 *     destination.
 *
 * \param parent EN: Qt parent that owns the returned archiver.
 *               FR: Parent Qt proprietaire de l'archiveur renvoye.
 * \return EN: A SystemZipArchiver when the platform supports it, otherwise a
 *             NullArchiver that reports the failure cleanly.
 *         FR: Un SystemZipArchiver si la plateforme le permet, sinon un
 *             NullArchiver qui signale proprement l'echec.
 */
IArchiver *makeArchiver(QObject *parent)
{
    auto *system = new SystemZipArchiver(parent);
    if (system->isSupported())
        return system;

    delete system;
    return new NullArchiver(parent);
}

} // namespace

// ── Construction ──────────────────────────────────────────────────────────

/*!
 * \brief EN: Wires the process, the pipeline and the escalation timer.
 *        FR: Cable le processus, le pipeline et le minuteur d'escalade.
 *
 * EN: Everything a task needs is created here, once, and reused across
 *     start() calls. The runner is single-use in practice (the scheduler
 *     creates one per task), so no cross-task state can leak.
 *
 * FR: Tout ce dont une tache a besoin est cree ici, une fois, puis reutilise
 *     entre les appels a start(). Le runner est en pratique a usage unique
 *     (l'ordonnanceur en cree un par tache), donc aucun etat ne peut fuir
 *     d'une tache a l'autre.
 *
 * \param parent EN: Qt parent that owns the runner and its children.
 *               FR: Parent Qt proprietaire du runner et de ses enfants.
 */
ProcessTaskRunner::ProcessTaskRunner(QObject *parent)
    : ITaskRunner(parent)
    , m_process(new QProcess(this))
    , m_archiver(makeArchiver(this))
{
    // EN: Merging the channels keeps interleaved output in the order UAT wrote
    //     it. Severity comes from the line's content, never from which stream
    //     it arrived on -- the legacy rule that flagged any stderr line as a
    //     failure made a harmless warning look like a broken build.
    // FR: Fusionner les canaux conserve l'ordre dans lequel UAT a ecrit les
    //     sorties entrelacees. La severite vient du contenu de la ligne,
    //     jamais du flux d'arrivee : la regle legacy qui marquait toute ligne
    //     stderr comme un echec faisait passer un simple avertissement pour un
    //     build casse.
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &ProcessTaskRunner::onReadyRead);
    connect(m_process, &QProcess::finished,
            this, &ProcessTaskRunner::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred,
            this, &ProcessTaskRunner::onProcessError);

    m_pipeline = new PostBuildPipeline(m_archiver, this);

    // EN: Pipeline logs are re-tagged with this runner's taskId before being
    //     forwarded, so a listener never has to guess which build they belong to.
    // FR: Les logs du pipeline sont reetiquetes avec le taskId de ce runner
    //     avant d'etre transmis, pour qu'un auditeur n'ait jamais a deviner a
    //     quel build ils appartiennent.
    connect(m_pipeline, &PostBuildPipeline::log, this,
            [this](LogLevel level, const QString &message) {
                emit logLine(m_task.taskId, level, message);
            });

    // EN: Packaging occupies the top 15% of the bar, whatever the number of
    //     platforms; the build phase already spread its own progress below
    //     kBuildProgressCeiling.
    // FR: Le packaging occupe les 15 % superieurs de la barre, quel que soit
    //     le nombre de plateformes ; la phase de build a deja reparti son
    //     propre avancement sous kBuildProgressCeiling.
    connect(m_pipeline, &PostBuildPipeline::progress, this, [this](int percent) {
        const int mapped = kBuildProgressCeiling
                         + percent * (100 - kBuildProgressCeiling) / 100;
        emit progress(m_task.taskId, qBound(0, mapped, 100));
    });

    // EN: The pipeline can finish after a cancellation was requested; the
    //     flag wins so the outcome is reported as Cancelled, not Failed.
    // FR: Le pipeline peut se terminer apres une demande d'annulation ; le
    //     drapeau prime pour que le resultat soit Cancelled, pas Failed.
    connect(m_pipeline, &PostBuildPipeline::finished, this,
            [this](bool ok, const QString &producedPath, const QString &error) {
                if (m_cancelRequested) {
                    emitResult(TaskStatus::Cancelled, -1,
                               QStringLiteral("Cancelled by user"), producedPath);
                    return;
                }
                emitResult(ok ? TaskStatus::Succeeded : TaskStatus::Failed,
                           ok ? 0 : 1, error, producedPath);
            });

    // EN: Escalation path: terminate() was requested, and if the process is
    //     still alive when the grace period expires, kill() it.
    // FR: Chemin d'escalade : terminate() a ete demande, et si le processus
    //     vit encore a l'expiration du delai de grace, on le tue.
    m_killTimer.setSingleShot(true);
    connect(&m_killTimer, &QTimer::timeout, this, [this]() {
        if (m_process->state() != QProcess::NotRunning) {
            emit logLine(m_task.taskId, LogLevel::Warning,
                         QStringLiteral("UAT did not stop in time, killing it."));
            m_process->kill();
        }
    });
}

/*!
 * \brief EN: Destroying a runner must not leave UAT running.
 *        FR: Detruire un runner ne doit pas laisser UAT en execution.
 *
 * EN: The process is disconnected first, otherwise kill() would deliver
 *     finished() into a half-destroyed object and re-enter emitResult().
 *
 * FR: Le processus est d'abord deconnecte, sinon kill() livrerait finished()
 *     a un objet a moitie detruit et reentrerait dans emitResult().
 */
ProcessTaskRunner::~ProcessTaskRunner()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

/// EN: True while UAT runs or the post-build pipeline has not finished.
/// FR: Vrai tant qu'UAT tourne ou que le pipeline post-build n'est pas termine.
bool ProcessTaskRunner::isRunning() const
{
    return (m_process && m_process->state() != QProcess::NotRunning)
        || (m_pipeline && m_pipeline->isRunning());
}

// ── Start ─────────────────────────────────────────────────────────────────

/*!
 * \brief EN: Starts one build: validate, resolve UAT, launch, then pipeline.
 *        FR: Demarre un build : valider, resoudre UAT, lancer, puis pipeline.
 *
 * EN: All expensive failure modes are checked *before* the process starts,
 *     because a typo discovered after ten minutes of compilation costs ten
 *     minutes. Each early return goes through emitResult(), so the contract
 *     "exactly one finished() per start()" holds even when nothing ran.
 *
 * FR: Tous les modes d'echec couteux sont verifies *avant* le lancement du
 *     processus, car une faute decouverte apres dix minutes de compilation
 *     coute dix minutes. Chaque sortie anticipee passe par emitResult(), donc
 *     le contrat "exactement un finished() par start()" tient meme si rien
 *     n'a tourne.
 *
 * \param task EN: Fully described task to execute. / FR: Tache completement decrite a executer.
 */
void ProcessTaskRunner::start(const BuildTask &task)
{
    m_task            = task;
    m_cancelRequested = false;
    m_resultEmitted   = false;
    m_sawErrorLine    = false;
    m_lastRawPercent  = -1;
    m_completedCycles = 0;
    m_highestProgress = 0;

    if (!task.isValid()) {
        emitResult(TaskStatus::Failed, -1,
                   QStringLiteral("Task is incomplete: check the plugin path, "
                                  "the output folder and the engine version."));
        return;
    }

    // EN: Pre-flight validation: cheaper to fail here than after ten minutes
    //     of compilation because a path had a typo.
    // FR: Validation prealable : il est moins couteux d'echouer ici qu'apres
    //     dix minutes de compilation a cause d'un chemin mal saisi.
    if (task.options.validate) {
        QString reason;
        if (!PostBuildPipeline::validatePluginDescriptor(task.pluginPath, &reason)) {
            emit logLine(m_task.taskId, LogLevel::Error, reason);
            emitResult(TaskStatus::Failed, -1, reason);
            return;
        }
        emit logLine(m_task.taskId, LogLevel::Info,
                     QStringLiteral("Plugin descriptor validated."));
    }

    // EN: A platform that manifestly cannot be built makes the job fail after
    //     the host compiled successfully, seventy seconds later. Saying so
    //     right away costs one second.
    // FR: Une plateforme manifestement inconstructible fait echouer le job apres
    //     avoir compile l hote avec succes, soixante-dix secondes plus tard. Le
    //     dire tout de suite coute une seconde.
    if (const QString blocked = PlatformSupport::describeUnavailable(task.platforms);
        !blocked.isEmpty()) {
        // EN: No logLine here: the result message is already logged by the
        //     caller, and emitting it twice produces a duplicate error.
        // FR: Pas de logLine ici : le message du resultat est deja journalise par
        //     l appelant, et l emettre deux fois donne une erreur en double.
        emitResult(TaskStatus::Failed, -1, blocked);
        return;
    }

    const UatCommandBuilder::Command cmd =
        UatCommandBuilder::build(task, m_extraArguments);

    if (!cmd.isValid()) {
        const QString err = QStringLiteral("No Unreal Engine installation configured "
                                           "for UE ") + task.ueVersion;
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, -1, err);
        return;
    }

    if (!QFileInfo::exists(cmd.program)) {
        const QString err = QStringLiteral("RunUAT.bat not found: ") + cmd.program;
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, -1, err);
        return;
    }

    // EN: Each task owns a distinct staging directory, so creating it here can
    //     never collide with a concurrently running sibling task.
    // FR: Chaque tache possede un dossier de staging distinct, donc le creer
    //     ici ne peut jamais entrer en collision avec une tache voisine en cours.
    QDir{}.mkpath(task.outputRoot);

    emit logLine(m_task.taskId, LogLevel::Info,
                 QStringLiteral("Building ") + task.packageName()
                     + QStringLiteral(" for ")
                     + UatCommandBuilder::targetPlatformsValue(task.platforms));
    emit logLine(m_task.taskId, LogLevel::Info,
                 cmd.program + QLatin1Char(' ') + cmd.arguments.join(QLatin1Char(' ')));

    emit progress(m_task.taskId, 0);

    m_process->setProgram(cmd.program);
    m_process->setArguments(cmd.arguments);
    m_process->setWorkingDirectory(cmd.workingDirectory);
    m_process->start();
}

// ── Output ────────────────────────────────────────────────────────────────

/*!
 * \brief EN: Consumes complete lines from the merged UAT output.
 *        FR: Consomme les lignes completes de la sortie UAT fusionnee.
 *
 * EN: Three independent extractions per line: severity (for colouring),
 *     contention (noted for a possible retry), and progress (mapped by
 *     reportBuildProgress). Nothing here decides success or failure; the exit
 *     code alone does.
 *
 * FR: Trois extractions independantes par ligne : la severite (pour la
 *     couleur), la contention (notee pour un eventuel retry) et l'avancement
 *     (transforme par reportBuildProgress). Rien ici ne decide du succes ou
 *     de l'echec ; seul le code de sortie le fait.
 */
void ProcessTaskRunner::onReadyRead()
{
    while (m_process->canReadLine()) {
        // EN: UAT writes in the console code page on Windows, not UTF-8.
        // FR: UAT ecrit dans la page de code de la console sous Windows, pas en UTF-8.
        const QString line =
            QString::fromLocal8Bit(m_process->readLine()).trimmed();
        if (line.isEmpty())
            continue;

        const LogLevel level = OutputParser::parseLevel(line);
        if (level == LogLevel::Error)
            m_sawErrorLine = true;

        // EN: Noted rather than acted on: the process is already dying, and
        //     deciding what to do about it belongs to the scheduler.
        // FR: Note plutot que traite : le processus est deja mourant, et
        //     decider quoi faire appartient a l'ordonnanceur.
        if (OutputParser::isRetryableContention(line))
            m_sawContention = true;

        if (const auto pct = OutputParser::parseProgress(line))
            reportBuildProgress(*pct);

        emit logLine(m_task.taskId, level, line);
    }
}

/*!
 * \brief EN: Maps UAT's per-platform counter into the 0-85 build band.
 *        FR: Projette le compteur par plateforme d'UAT dans la bande 0-85 du build.
 *
 * EN: A decrease in the raw counter is interpreted as "UAT moved on to the
 *     next platform", not as an error. The fraction is divided by the number
 *     of target platforms (at least one), and the emitted value is the
 *     running maximum so the bar never retreats.
 *
 * FR: Une baisse du compteur brut est interpretee comme "UAT est passe a la
 *     plateforme suivante", pas comme une erreur. La fraction est divisee par
 *     le nombre de plateformes cibles (au moins une), et la valeur emise est
 *     le maximum courant pour que la barre ne recule jamais.
 *
 * \param percent EN: Raw UBT percentage, 0-100. / FR: Pourcentage UBT brut, 0-100.
 */
void ProcessTaskRunner::reportBuildProgress(int percent)
{
    const int raw = qBound(0, percent, 100);

    // EN: A counter that goes backwards means UAT moved on to the next platform.
    // FR: Un compteur qui recule signifie qu'UAT est passe a la plateforme suivante.
    if (m_lastRawPercent >= 0 && raw < m_lastRawPercent)
        ++m_completedCycles;
    m_lastRawPercent = raw;

    // EN: One compilation cycle per target platform, at least one.
    // FR: Un cycle de compilation par plateforme cible, au moins un.
    const int cycles = qMax(1, int(m_task.platforms.size()));
    const double done = (m_completedCycles + raw / 100.0) / cycles;

    const int mapped = qBound(0, int(done * kBuildProgressCeiling),
                              kBuildProgressCeiling);

    // EN: Never retreat: a bar that goes back down reads as a failure.
    // FR: Ne jamais reculer : une barre qui redescend se lit comme un echec.
    m_highestProgress = qMax(m_highestProgress, mapped);
    emit progress(m_task.taskId, m_highestProgress);
}

// ── Termination ───────────────────────────────────────────────────────────

/*!
 * \brief EN: Decides the outcome once UAT has exited.
 *        FR: Decide du resultat une fois UAT sorti.
 *
 * EN: Precedence: explicit cancellation, then crash, then non-zero exit, then
 *     success -> post-build. The cancellation check comes first because a
 *     killed process also reports a non-zero code; without the flag it would
 *     be indistinguishable from a broken build.
 *
 * FR: Priorite : annulation explicite, puis crash, puis code non nul, puis
 *     succes -> post-build. Le test d'annulation vient en premier car un
 *     processus tue rapporte lui aussi un code non nul ; sans le drapeau, il
 *     serait impossible a distinguer d'un build casse.
 *
 * \param exitCode EN: Exit code reported by QProcess. / FR: Code de sortie rapporte par QProcess.
 * \param status EN: Normal or crash exit. / FR: Sortie normale ou crash.
 */
void ProcessTaskRunner::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    m_killTimer.stop();

    // EN: Drain whatever is still buffered so the log is complete.
    // FR: Vider ce qui reste en tampon pour que le log soit complet.
    onReadyRead();

    if (m_cancelRequested) {
        // EN: A killed process exits non-zero exactly like a broken build; the
        //     request flag is the only thing that distinguishes the two.
        // FR: Un processus tue sort avec un code non nul exactement comme un
        //     build casse ; le drapeau de demande est la seule chose qui les
        //     distingue.
        emit logLine(m_task.taskId, LogLevel::Warning,
                     QStringLiteral("Build cancelled."));
        emitResult(TaskStatus::Cancelled, exitCode,
                   QStringLiteral("Cancelled by user"));
        return;
    }

    if (status == QProcess::CrashExit) {
        const QString err = QStringLiteral("UAT crashed.");
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, exitCode, err);
        return;
    }

    if (exitCode != 0) {
        const QString err =
            QStringLiteral("Build failed (exit code ") + QString::number(exitCode)
            + QLatin1Char(')');
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, exitCode, err);
        return;
    }

    emit logLine(m_task.taskId, LogLevel::Success,
                 QStringLiteral("Build succeeded, packaging..."));
    reportBuildProgress(100);
    startPostBuild();
}

/*!
 * \brief EN: Turns QProcess errors into a result, only when terminal.
 *        FR: Transforme les erreurs QProcess en resultat, seulement si terminales.
 *
 * EN: Only FailedToStart is terminal by itself. The other errors (crashed,
 *     read/write error) are always followed by finished(), which already
 *     reports the outcome -- reporting here too would emit two results.
 *
 * FR: Seul FailedToStart est terminal par lui-meme. Les autres erreurs
 *     (crashed, erreur de lecture/ecriture) sont toujours suivies de
 *     finished(), qui rapporte deja le resultat -- rapporter ici aussi
 *     emettrait deux resultats.
 *
 * \param error EN: Error notified by QProcess. / FR: Erreur notifiee par QProcess.
 */
void ProcessTaskRunner::onProcessError(QProcess::ProcessError error)
{
    if (m_resultEmitted)
        return;

    // EN: FailedToStart is the only error that is terminal on its own; the others
    //     are followed by finished(), which already reports the outcome.
    // FR: FailedToStart est la seule erreur terminale par elle-meme ; les
    //     autres sont suivies de finished(), qui rapporte deja le resultat.
    if (error != QProcess::FailedToStart)
        return;

    const QString err = QStringLiteral("Could not start UAT: ") + m_process->errorString();
    emit logLine(m_task.taskId, LogLevel::Error, err);
    emitResult(TaskStatus::Failed, -1, err);
}

/*!
 * \brief EN: Cooperatively stops either the pipeline or UAT.
 *        FR: Arrete de facon cooperative le pipeline ou UAT.
 *
 * EN: If the pipeline is the active phase, it is asked to cancel and will
 *     emit its own finished(). If nothing runs at all, a Cancelled result is
 *     synthesized immediately -- the contract still requires exactly one
 *     result. Otherwise UAT gets terminate() first so it can tear down its
 *     child compilers, with kill() as a backstop.
 *
 * FR: Si le pipeline est la phase active, il est invite a s'annuler et emettra
 *     son propre finished(). Si rien ne tourne, un resultat Cancelled est
 *     synthetise immediatement -- le contrat exige toujours exactement un
 *     resultat. Sinon UAT recoit d'abord terminate() pour pouvoir arreter ses
 *     compilateurs enfants, avec kill() en filet de securite.
 */
void ProcessTaskRunner::requestCancel()
{
    if (m_resultEmitted)
        return;

    m_cancelRequested = true;

    if (m_pipeline && m_pipeline->isRunning()) {
        m_pipeline->cancel();
        return;
    }

    if (m_process->state() == QProcess::NotRunning) {
        emitResult(TaskStatus::Cancelled, -1, QStringLiteral("Cancelled by user"));
        return;
    }

    emit logLine(m_task.taskId, LogLevel::Info,
                 QStringLiteral("Asking UAT to stop..."));

    // EN: Ask politely first so UAT can tear down its child compilers, then
    //     force the issue if it ignores us.
    // FR: Demander poliment d'abord pour qu'UAT arrete ses compilateurs
    //     enfants, puis forcer si la demande est ignoree.
    m_process->terminate();
    m_killTimer.start(m_gracePeriodMs);
}

// ── Post-build ────────────────────────────────────────────────────────────

/*!
 * \brief EN: Starts the packaging phase after a successful build.
 *        FR: Demarre la phase de packaging apres un build reussi.
 *
 * EN: A cancellation arriving between the last UAT line and this call is
 *     honoured here: the pipeline is not started at all.
 *
 * FR: Une annulation arrivee entre la derniere ligne d'UAT et cet appel est
 *     honoree ici : le pipeline n'est pas demarre du tout.
 */
void ProcessTaskRunner::startPostBuild()
{
    if (m_cancelRequested) {
        emitResult(TaskStatus::Cancelled, 0, QStringLiteral("Cancelled by user"));
        return;
    }
    m_pipeline->run(m_task);
}

/*!
 * \brief EN: Emits the one and only finished() for this task.
 *        FR: Emet l'unique finished() de cette tache.
 *
 * EN: The guard makes every path idempotent, which is what allows early
 *     validation failures, QProcess errors, timeouts and normal completion to
 *     share the same reporting code without ever double-reporting.
 *
 *     retryable is set only for a failure that saw BuildRules contention: a
 *     cancellation was deliberate and a success has nothing to replay.
 *
 * FR: Le garde rend chaque chemin idempotent, ce qui permet aux echecs de
 *     validation, aux erreurs QProcess, aux timeouts et a la fin normale de
 *     partager le meme code de reporting sans jamais rapporter deux fois.
 *
 *     retryable n'est arme que pour un echec ayant vu une contention
 *     BuildRules : une annulation etait volontaire et un succes n'a rien a
 *     rejouer.
 *
 * \param status EN: Terminal status to report. / FR: Statut terminal a rapporter.
 * \param exitCode EN: Exit code, or -1 when no process ran. / FR: Code de sortie, ou -1 si aucun processus n'a tourne.
 * \param error EN: Message for Failed / Cancelled. / FR: Message pour Failed / Cancelled.
 * \param producedPath EN: Package path when one was produced. / FR: Chemin du package quand il y en a un.
 */
void ProcessTaskRunner::emitResult(TaskStatus status, int exitCode,
                                   const QString &error, const QString &producedPath)
{
    if (m_resultEmitted)
        return;                 // EN: finished() must fire exactly once. / FR: finished() doit etre emis exactement une fois.
    m_resultEmitted = true;

    Result result;
    result.taskId       = m_task.taskId;
    result.jobId        = m_task.jobId;
    result.status       = status;
    result.exitCode     = exitCode;
    result.errorMessage = error;
    result.producedPath = producedPath;

    // EN: Only a failure can be replayed: a cancellation was deliberate, and a
    //     success has nothing to retry.
    // FR: Seul un echec peut etre rejoue : une annulation etait volontaire, et
    //     un succes n'a rien a rejouer.
    result.retryable    = m_sawContention && status == TaskStatus::Failed;

    if (status == TaskStatus::Succeeded)
        emit progress(m_task.taskId, 100);

    emit finished(result);
}

// ── Factory ───────────────────────────────────────────────────────────────

/*!
 * \brief EN: Creates a runner and forwards the configured extra arguments.
 *        FR: Cree un runner et lui transmet les arguments supplementaires configures.
 * \param parent EN: Qt parent that owns the new runner. / FR: Parent Qt proprietaire du nouveau runner.
 * \return EN: A new ProcessTaskRunner. / FR: Un nouveau ProcessTaskRunner.
 */
ITaskRunner *ProcessTaskRunnerFactory::createRunner(QObject *parent)
{
    auto *runner = new ProcessTaskRunner(parent);
    runner->setExtraArguments(m_extraArguments);
    return runner;
}

} // namespace pb
