#include "ziphelper.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace {
// EN: Hard ceiling on one compression: packaging a large plugin can legitimately take
//     minutes, but a hung tar/zip must never block the build queue forever.
// FR: Plafond strict d'une compression : packager un gros plugin peut légitimement
//     prendre des minutes, mais un tar/zip bloqué ne doit jamais bloquer la file
//     indéfiniment.
constexpr int kZipTimeoutMs = 15 * 60 * 1000; // 15 minutes
}

// ── EN: Constructor ───────────────────────────────────────────────────────────
// ── FR: Constructeur ──────────────────────────────────────────────────────────
/**
 * @brief EN: Creates the child process, the watchdog timer and their connections.
 *        FR: Crée le processus enfant, le minuteur de surveillance et leurs connexions.
 *
 * @param parent EN: Optional QObject owner; children are parented to `this`.
 *               FR: Propriétaire QObject optionnel ; les enfants sont rattachés à `this`.
 */
ZipHelper::ZipHelper(QObject *parent)
    : QObject{parent}
    , m_process{new QProcess(this)}
    , m_timeoutTimer{new QTimer(this)}
{
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->setStandardInputFile(QProcess::nullDevice());

    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(kZipTimeoutMs);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &ZipHelper::onReadyRead);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &ZipHelper::onProcessExit);
    connect(m_process, &QProcess::errorOccurred, this, &ZipHelper::onProcessError);
    connect(m_timeoutTimer, &QTimer::timeout, this, &ZipHelper::onTimeout);
}

// ── isRunning ─────────────────────────────────────────────────────────────────
/**
 * @brief EN: Busy test used to reject overlapping compression requests.
 *        FR: Test d'occupation servant à rejeter les demandes de compression simultanées.
 *
 * @return EN: true when m_active is set or the child process is still alive.
 *         FR: true si m_active est posé ou si le processus enfant est encore vivant.
 */
bool ZipHelper::isRunning() const
{
    return m_active || (m_process && m_process->state() != QProcess::NotRunning);
}

// ── EN: zipAsync — starts the compression in the background ───────────────────
// ── FR: zipAsync : lance la compression en arrière-plan ───────────────────────
/**
 * @brief EN: Validates the request, selects a backend and starts the archiver.
 *        FR: Valide la requête, choisit un moteur et lance l'archiveur.
 *
 * EN: Validation order mirrors the cost of discovery: cheap state checks first, then
 *     filesystem checks, then the containment test that prevents an archive from being
 *     written inside the tree it compresses. On any rejection the state is cleared
 *     before emitting, so a listener reacting to zipError() can immediately retry.
 * FR: L'ordre de validation suit le coût des vérifications : d'abord l'état interne,
 *     puis le système de fichiers, puis le test de confinement qui empêche d'écrire
 *     l'archive dans l'arborescence qu'elle compresse. En cas de rejet l'état est
 *     nettoyé avant l'émission, un abonné qui réagit à zipError() peut donc réessayer
 *     immédiatement.
 *
 * @param jobId      EN: Job UUID echoed in every signal. / FR: UUID du job repris dans chaque signal.
 * @param sourceDir  EN: Directory to archive. / FR: Dossier à archiver.
 * @param outputPath EN: Final archive path. / FR: Chemin final de l'archive.
 */
void ZipHelper::zipAsync(const QString &jobId,
                         const QString &sourceDir,
                         const QString &outputPath)
{
    if (isRunning()) {
        emit zipError(jobId, "a compression is already running");
        return;
    }

    const QFileInfo source(sourceDir);
    if (!source.isDir()) {
        emit zipError(jobId, "source directory not found: " + sourceDir);
        return;
    }

    if (outputPath.isEmpty()) {
        emit zipError(jobId, "empty ZIP destination");
        return;
    }

    const QString canonicalSource = source.canonicalFilePath();
    const QString canonicalOutput = QFileInfo(outputPath).absoluteFilePath();
    // EN: Writing the ZIP inside the directory being zipped would make the archive grow
    //     while tar reads it (infinite loop, corrupt archive), hence the hard refusal.
    // FR: Écrire le ZIP dans le dossier compressé ferait grossir l'archive pendant que
    //     tar la lit (boucle infinie, archive corrompue), d'où le refus catégorique.
    if (!canonicalSource.isEmpty()
        && canonicalOutput.startsWith(canonicalSource + QDir::separator(),
                                      Qt::CaseInsensitive)) {
        emit zipError(jobId, "ZIP destination must be outside the source directory");
        return;
    }

    m_currentJobId    = jobId;
    m_expectedZipPath = canonicalOutput;
    // EN: Keeps the .zip extension: the temporary file keeps it on purpose because
    //     bsdtar -a infers the output format from the extension, so ".tmp" would produce
    //     a tar instead.
    // FR: Conserve l'extension .zip : le fichier temporaire la garde volontairement car
    //     bsdtar -a déduit le format de sortie de l'extension, un ".tmp" produirait donc
    //     un tar.
    m_tempZipPath     = canonicalOutput + QStringLiteral(".tmp.zip");
    // EN: canonicalFilePath() is empty for a path that cannot be resolved, in which case
    //     the cleaned absolute path is a safe fallback.
    // FR: canonicalFilePath() est vide pour un chemin non résoluble ; le chemin absolu
    //     nettoyé sert alors de repli sûr.
    m_sourceDir       = canonicalSource.isEmpty() ? source.absoluteFilePath()
                                                  : canonicalSource;

    QString program;
    QStringList arguments;
    QString error;
    // EN: No backend: roll back the state fields we just filled so the object looks idle.
    // FR: Aucun moteur : on annule les champs d'état qui viennent d'être remplis pour que
    //     l'objet paraisse inactif.
    if (!prepareTool(&program, &arguments, &error)) {
        m_currentJobId.clear();
        m_expectedZipPath.clear();
        m_tempZipPath.clear();
        m_sourceDir.clear();
        emit zipError(jobId, error);
        return;
    }

    m_active = true;

    // EN: Replaces any leftovers from an interrupted run.
    // FR: Remplace les éventuels résidus d'une exécution interrompue.
    QFile::remove(m_tempZipPath);

    QDir{}.mkpath(QFileInfo(m_expectedZipPath).absolutePath());

    m_process->setWorkingDirectory(m_sourceDir);
    m_process->setProgram(program);
    m_process->setArguments(arguments);
    // EN: start() is asynchronous: this function returns immediately and the completion
    //     arrives through onProcessExit()/onProcessError().
    // FR: start() est asynchrone : cette fonction rend la main immédiatement et la fin
    //     arrive via onProcessExit()/onProcessError().
    m_process->start();
    m_timeoutTimer->start();
}

// ── EN: cancel — interrupts the compression ──────────────────────────────────
// ── FR: cancel : interrompt la compression ───────────────────────────────────
/**
 * @brief EN: Stops the archiver on user request and reports a cancelled run.
 *        FR: Arrête l'archiveur sur demande de l'utilisateur et signale une exécution annulée.
 *
 * EN: kill() is immediate but the process may need a moment to release its handles, so
 *     waitForFinished(2000) gives it a bounded grace period before finish() deletes the
 *     temp file. The 2 s bound keeps the GUI thread responsive.
 * FR: kill() est immédiat mais le processus peut avoir besoin d'un instant pour libérer
 *     ses handles ; waitForFinished(2000) lui accorde donc un délai de grâce borné avant
 *     que finish() ne supprime le fichier temporaire. La borne de 2 s garde le thread GUI
 *     réactif.
 */
void ZipHelper::cancel()
{
    if (!m_active)
        return;

    m_timeoutTimer->stop();
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(2000);
    }
    finish(false, "cancelled");
}

// ── EN: prepareTool — zipper.exe, then tar (Windows), then zip (Unix) ────────
// ── FR: prepareTool : zipper.exe, puis tar (Windows), puis zip (Unix) ────────
/**
 * @brief EN: Backend selection, from the most controlled to the most generic.
 *        FR: Sélection du moteur, du plus maîtrisé au plus générique.
 *
 * EN: 1. `zipper` (bundled, reports PROGRESS: lines). Arguments are source then output,
 *        and the child working directory is already the source.
 *     2. On Windows, `tar`: `-a` lets bsdtar pick the format from the `.zip`
 *        extension, `-c -f` creates the archive and `-C <src> .` stores the content
 *        without the parent folder prefix.
 *     3. Elsewhere, `zip -r -q <tmp> .` with the same working-directory trick.
 *     The two branches are mutually exclusive at compile time, so a Windows build never
 *     depends on a Unix tool and vice versa.
 * FR: 1. `zipper` (fourni, émet des lignes PROGRESS:). Les arguments sont source puis
 *        sortie, et le répertoire de travail de l'enfant est déjà la source.
 *     2. Sous Windows, `tar` : `-a` laisse bsdtar choisir le format d'après l'extension
 *        `.zip`, `-c -f` crée l'archive et `-C <src> .` stocke le contenu sans préfixer
 *        par le dossier parent.
 *     3. Ailleurs, `zip -r -q <tmp> .` avec le même tour de répertoire courant.
 *     Les deux branches sont mutuellement exclusives à la compilation : un build Windows
 *     ne dépend donc jamais d'un outil Unix, et inversement.
 *
 * @param program   EN: Receives the executable path. / FR: Reçoit le chemin de l'exécutable.
 * @param arguments EN: Receives the argument list. / FR: Reçoit la liste d'arguments.
 * @param error     EN: Receives the reason when nothing is found. / FR: Reçoit la raison si rien n'est trouvé.
 * @return EN: true when a backend was selected. / FR: true si un moteur a été choisi.
 */
bool ZipHelper::prepareTool(QString *program, QStringList *arguments, QString *error)
{
    const QString zipper = zipperExecutablePath();
    if (!zipper.isEmpty()) {
        *program = zipper;
        *arguments = { m_sourceDir, m_tempZipPath };
        return true;
    }

#ifdef Q_OS_WIN
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (!tar.isEmpty()) {
        *program = tar;
        *arguments = { QStringLiteral("-a"), QStringLiteral("-c"),
                       QStringLiteral("-f"), m_tempZipPath,
                       QStringLiteral("-C"), m_sourceDir,
                       QStringLiteral(".") };
        return true;
    }
#else
    const QString zip = QStandardPaths::findExecutable(QStringLiteral("zip"));
    if (!zip.isEmpty()) {
        *program = zip;
        *arguments = { QStringLiteral("-r"), QStringLiteral("-q"),
                       m_tempZipPath, QStringLiteral(".") };
        return true;
    }
#endif

    if (error)
        *error = "no ZIP tool found (zipper.exe, tar, or zip)";
    return false;
}

// ── EN: onReadyRead — reads "PROGRESS:42" from the tool output ───────────────
// ── FR: onReadyRead : lit "PROGRESS:42" sur la sortie de l'outil ─────────────
/**
 * @brief EN: Parses optional progress markers from the merged output stream.
 *        FR: Analyse les marqueurs de progression optionnels du flux de sortie fusionné.
 *
 * EN: canReadLine() guarantees each readLine() returns a complete line, so a marker cut
 *     across two chunks is never misparsed. Lines from tar/zip never start with
 *     "PROGRESS:" and are ignored.
 * FR: canReadLine() garantit que chaque readLine() renvoie une ligne complète, un
 *     marqueur coupé entre deux morceaux n'est donc jamais mal interprété. Les lignes de
 *     tar/zip ne commencent jamais par "PROGRESS:" et sont ignorées.
 */
void ZipHelper::onReadyRead()
{
    while (m_process->canReadLine()) {
        QString line = QString::fromUtf8(m_process->readLine()).trimmed();
        if (line.startsWith("PROGRESS:")) {
            bool ok = false;
            const int pct = QStringView{line}.mid(9).toInt(&ok);
            if (ok)
                emit zipProgress(m_currentJobId, qBound(0, pct, 100));
        }
    }
}

// ── EN: onProcessExit — verifies the produced archive before concluding ──────
// ── FR: onProcessExit : vérifie l'archive produite avant de conclure ─────────
/**
 * @brief EN: Validates the tool result and promotes the temporary archive.
 *        FR: Valide le résultat de l'outil et promeut l'archive temporaire.
 *
 * EN: Three acceptance conditions: normal exit with code 0, a temporary file that
 *     exists, and a strictly positive size. The "success but empty archive" case is
 *     explicitly caught because some archivers exit 0 after failing to read files.
 * FR: Trois conditions d'acceptation : sortie normale avec code 0, fichier temporaire
 *     existant, et taille strictement positive. Le cas "succès mais archive vide" est
 *     explicitement traité car certains archiveurs sortent en 0 après avoir échoué à
 *     lire des fichiers.
 *
 * @param exitCode EN: Process exit code. / FR: Code de sortie du processus.
 * @param status   EN: Normal exit or crash. / FR: Sortie normale ou crash.
 */
void ZipHelper::onProcessExit(int exitCode, QProcess::ExitStatus status)
{
    if (!m_active)
        return;

    if (status != QProcess::NormalExit || exitCode != 0) {
        finish(false, QString("zip tool exited with code %1").arg(exitCode));
        return;
    }

    const QFileInfo archive(m_tempZipPath);
    if (!archive.isFile() || archive.size() <= 0) {
        finish(false, "zip tool reported success but produced no archive");
        return;
    }

    QFile::remove(m_expectedZipPath);
    // EN: remove() then rename() gives "replace" semantics on all platforms; a bare
    //     rename would fail on Windows when the destination already exists.
    // FR: remove() puis rename() donnent une sémantique de remplacement sur toutes les
    //     plateformes ; un rename() seul échouerait sous Windows si la destination existe.
    if (!QFile::rename(m_tempZipPath, m_expectedZipPath)) {
        finish(false, "cannot move temporary archive to " + m_expectedZipPath);
        return;
    }

    finish(true);
}

// ── EN: onProcessError — only FailedToStart concludes without finished() ─────
// ── FR: onProcessError : seul FailedToStart conclut sans finished() ──────────
/**
 * @brief EN: Handles the only QProcess error that is not followed by finished().
 *        FR: Traite la seule erreur QProcess qui n'est pas suivie de finished().
 *
 * EN: For Crashed, ReadError, WriteError and Timedout, Qt still emits finished(), so
 *     concluding here would double-report. FailedToStart is terminal on its own.
 * FR: Pour Crashed, ReadError, WriteError et Timedout, Qt émet tout de même finished(),
 *     conclure ici produirait donc un double rapport. FailedToStart est terminal à lui seul.
 *
 * @param error EN: The reported process error. / FR: L'erreur de processus rapportée.
 */
void ZipHelper::onProcessError(QProcess::ProcessError error)
{
    if (!m_active)
        return;
    if (error == QProcess::FailedToStart) {
        finish(false, "failed to start zip tool: " + m_process->errorString());
    }
}

/**
 * @brief EN: Fails the run when the 15-minute watchdog fires.
 *        FR: Fait échouer l'exécution quand le chien de garde de 15 minutes se déclenche.
 *
 * EN: kill() may produce a finished() signal later, but finish() is idempotent thanks
 *     to m_active, so the timeout always wins and no duplicate terminal signal leaks.
 * FR: kill() peut produire un signal finished() plus tard, mais finish() est idempotent
 *     grâce à m_active : le délai l'emporte donc toujours et aucun signal terminal en
 *     double ne fuit.
 */
void ZipHelper::onTimeout()
{
    if (!m_active)
        return;
    m_process->kill();
    finish(false, "ZIP timed out after 15 minutes");
}

// ── EN: finish — emits a single terminal signal and cleans up the state ──────
// ── FR: finish : émet un seul signal terminal et nettoie l'état ──────────────
/**
 * @brief EN: Single exit point: emits zipError() then zipFinished() and resets state.
 *        FR: Point de sortie unique : émet zipError() puis zipFinished() et réinitialise l'état.
 *
 * EN: The job id and the result path are copied before the fields are cleared, because
 *     listeners may call zipAsync() again from inside the signal handler. zipPath is
 *     reported only on success: a stale path on failure would be misleading.
 * FR: L'identifiant du job et le chemin résultat sont copiés avant de vider les champs,
 *     car un abonné peut rappeler zipAsync() depuis le gestionnaire de signal. zipPath
 *     n'est rapporté qu'en cas de succès : un chemin périmé en cas d'échec serait trompeur.
 *
 * @param success EN: Outcome. / FR: Résultat.
 * @param reason  EN: Failure detail, ignored on success. / FR: Détail de l'échec, ignoré en cas de succès.
 */
void ZipHelper::finish(bool success, const QString &reason)
{
    if (!m_active)
        return;

    m_active = false;
    m_timeoutTimer->stop();

    const QString jobId = m_currentJobId;
    const QString zipPath = success ? m_expectedZipPath : QString{};

    if (!success) {
        cleanupTempFile();
        if (!reason.isEmpty())
            emit zipError(jobId, reason);
    }

    m_currentJobId.clear();
    m_expectedZipPath.clear();
    m_tempZipPath.clear();
    m_sourceDir.clear();

    emit zipFinished(jobId, success, zipPath);
}

/**
 * @brief EN: Removes the temporary archive, if any, after a failure.
 *        FR: Supprime l'archive temporaire, s'il y en a une, après un échec.
 *
 * EN: Called by finish() before the path fields are cleared; the removal is
 *     best-effort and its failure is deliberately ignored.
 * FR: Appelée par finish() avant que les champs de chemin ne soient vidés ; la
 *     suppression est au mieux et son échec est volontairement ignoré.
 */
void ZipHelper::cleanupTempFile()
{
    if (!m_tempZipPath.isEmpty())
        QFile::remove(m_tempZipPath);
}

// ── EN: zipperExecutablePath — applicationDirPath then PATH ──────────────────
// ── FR: zipperExecutablePath : applicationDirPath puis PATH ──────────────────
/**
 * @brief EN: Prefers the zipper shipped next to the executable, then the PATH.
 *        FR: Préfère le zipper livré à côté de l'exécutable, puis le PATH.
 *
 * EN: Shipping zipper with the application guarantees deterministic progress reporting
 *     on machines where bsdtar is missing or too old. The ".exe" suffix is only appended
 *     on Windows; the string concatenation is intentional so the extension stays inside
 *     the #ifdef.
 * FR: Livrer zipper avec l'application garantit un rapport de progression déterministe
 *     sur les machines où bsdtar manque ou est trop ancien. Le suffixe ".exe" n'est
 *     ajouté que sous Windows ; la concaténation est intentionnelle pour que l'extension
 *     reste dans le #ifdef.
 *
 * @return EN: Full path to zipper, or empty when it cannot be found.
 *         FR: Chemin complet de zipper, ou vide s'il est introuvable.
 */
QString ZipHelper::zipperExecutablePath() const
{
    const QString exe = QCoreApplication::applicationDirPath()
    + "/zipper"
#ifdef Q_OS_WIN
        + ".exe"
#endif
        ;

    if (QFileInfo(exe).isFile())
        return exe;

    return QStandardPaths::findExecutable(QStringLiteral("zipper"));
}
