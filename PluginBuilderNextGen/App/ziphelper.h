#ifndef ZIPHELPER_H
#define ZIPHELPER_H

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

/*
 * ════════════════════════════════════════════════════════════════════
 *  ZipHelper — creating a ZIP archive after a successful build
 * ════════════════════════════════════════════════════════════════════
 *
 * EN:
 *  Three implementations are tried in this order:
 *    1. zipper.exe / zipper in the application folder;
 *    2. tar.exe (bsdtar, available on Windows 10+) with -a -c -f;
 *    3. zip (Unix) with -r -q.
 *
 *  The archive is first written to a temporary file, verified
 *  (exists, non-empty), then atomically renamed to the final path.
 *
 * FR:
 *  Trois implémentations sont essayées dans cet ordre :
 *    1. zipper.exe / zipper dans le dossier de l'application ;
 *    2. tar.exe (bsdtar, présent sur Windows 10+) avec -a -c -f ;
 *    3. zip (Unix) avec -r -q.
 *
 *  L'archive est d'abord écrite dans un fichier temporaire, vérifiée
 *  (existe, non vide), puis renommée atomiquement vers le chemin final.
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @class ZipHelper
 * @brief EN: Produces the distributable ZIP archive of a successful build, using
 *        whichever compression tool is available on the machine.
 *        FR: Produit l'archive ZIP distribuable d'un build réussi, avec l'outil de
 *        compression disponible sur la machine.
 *
 * EN: Three backends are tried in order: a bundled `zipper` executable next to the
 *     application, then `tar` (bsdtar, shipped with Windows 10+) which infers the ZIP
 *     format from the `.zip` extension, then Unix `zip`. Because the work is delegated
 *     to a child process, the GUI stays responsive during long compressions.
 * FR: Trois moteurs sont essayés dans l'ordre : un exécutable `zipper` fourni à côté de
 *     l'application, puis `tar` (bsdtar, présent dès Windows 10) qui déduit le format
 *     ZIP de l'extension `.zip`, puis `zip` sous Unix. Le travail étant délégué à un
 *     processus enfant, l'interface reste réactive pendant les compressions longues.
 *
 * EN: Safety model: the archive is written to `<target>.tmp.zip`, verified (exists and
 *     non-empty), and only then renamed over the final path. A failed or cancelled run
 *     therefore never leaves a truncated archive in place of a good one.
 * FR: Modèle de sûreté : l'archive est écrite dans `<cible>.tmp.zip`, vérifiée (existe
 *     et non vide), puis seulement renommée vers le chemin final. Une exécution ratée ou
 *     annulée ne laisse donc jamais une archive tronquée à la place d'une bonne.
 *
 * EN: One compression at a time: a second zipAsync() while running is rejected through
 *     zipError() rather than queued.
 * FR: Une seule compression à la fois : un second zipAsync() pendant une exécution est
 *     rejeté via zipError() plutôt que mis en file.
 */
class ZipHelper : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief EN: Creates the helper and wires the internal process and timeout timer.
     *        FR: Crée l'utilitaire et câble le processus interne et le minuteur de délai.
     *
     * EN: stdout and stderr are merged because tools report progress and errors on
     *     different channels; stdin is redirected to the null device so the tool can
     *     never block waiting for input.
     * FR: stdout et stderr sont fusionnés car les outils rapportent la progression et
     *     les erreurs sur des canaux différents ; stdin est redirigé vers le périphérique
     *     nul pour que l'outil ne puisse jamais se bloquer en attente d'entrée.
     *
     * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
     */
    explicit ZipHelper(QObject *parent = nullptr);

    /**
     * @brief EN: Starts an asynchronous compression of sourceDir into outputPath.
     *        FR: Démarre une compression asynchrone de sourceDir vers outputPath.
     *
     * EN: Validation happens before any process is started: the source must be an
     *     existing directory, the destination must be non-empty and must not live inside
     *     the source tree (which would make the archive include itself). Errors are
     *     reported through zipError() and the object stays idle.
     * FR: La validation précède tout lancement de processus : la source doit être un
     *     dossier existant, la destination doit être non vide et ne pas se trouver dans
     *     l'arborescence source (l'archive s'inclurait elle-même). Les erreurs sont
     *     signalées via zipError() et l'objet reste inactif.
     *
     * @param jobId      EN: Job UUID used to tag every emitted signal.
     *                   FR: UUID du job servant à étiqueter chaque signal émis.
     * @param sourceDir  EN: Directory to compress (the packaged build).
     *                   FR: Dossier à compresser (le build packagé).
     * @param outputPath EN: Final archive path; ".zip" is preserved for format detection.
     *                   FR: Chemin final de l'archive ; ".zip" est conservé pour la
     *                   détection de format.
     */
    /*
     * EN: zipAsync — starts the compression in the background.
     *     If a compression is already running, zipError() is emitted.
     * FR: zipAsync : lance la compression en arrière-plan.
     * Si une compression est déjà en cours, zipError() est émis.
     */
    void zipAsync(const QString &jobId,
                  const QString &sourceDir,
                  const QString &outputPath);

    /**
     * @brief EN: Tells whether a compression is active or a child process still runs.
     *        FR: Indique si une compression est active ou si un processus enfant tourne
     *        encore.
     *
     * EN: Checks both the m_active flag and QProcess::state(), because a process may
     *     still be finishing after m_active was cleared.
     * FR: Vérifie à la fois le drapeau m_active et QProcess::state(), car un processus
     *     peut encore se terminer après que m_active a été remis à false.
     *
     * @return EN: true while busy. / FR: true tant que l'opération est en cours.
     */
    bool isRunning() const;

    /**
     * @brief EN: Aborts the running compression and cleans its temporary file.
     *        FR: Interrompt la compression en cours et nettoie son fichier temporaire.
     *
     * EN: Called by BuildRunner when the user cancels a job. The process is killed and
     *     waited for (bounded to 2 s) so the temp file is no longer locked when it is
     *     removed. Emits zipFinished(false) with the reason "cancelled".
     * FR: Appelé par BuildRunner quand l'utilisateur annule un job. Le processus est tué
     *     puis attendu (borné à 2 s) pour que le fichier temporaire ne soit plus
     *     verrouillé au moment de sa suppression. Émet zipFinished(false) avec la raison
     *     "cancelled".
     */
    // EN: Interrupts the running compression (used by BuildRunner::cancel).
    // FR: Interrompt la compression en cours (utilisé par BuildRunner::cancel).
    void cancel();

signals:
    /**
     * @brief EN: Reports compression progress parsed from the tool output.
     *        FR: Rapporte la progression de compression analysée depuis la sortie de l'outil.
     *
     * @param jobId   EN: Owning job. / FR: Job concerné.
     * @param percent EN: Clamped 0..100 completion percentage.
     *                FR: Pourcentage d'avancement borné à 0..100.
     */
    void zipProgress(const QString &jobId, int percent);
    /**
     * @brief EN: Single terminal signal for every run, successful or not.
     *        FR: Unique signal terminal pour chaque exécution, réussie ou non.
     *
     * EN: Emitted exactly once per zipAsync() call, after zipError() when the run failed,
     *     so listeners can clear their state unconditionally.
     * FR: Émis exactement une fois par appel à zipAsync(), après zipError() en cas
     *     d'échec, afin que les abonnés puissent toujours remettre leur état à zéro.
     *
     * @param jobId   EN: Owning job. / FR: Job concerné.
     * @param success EN: true when a real archive now exists at zipPath.
     *                FR: true quand une archive réelle existe désormais à zipPath.
     * @param zipPath EN: Final path on success, empty string on failure.
     *                FR: Chemin final en cas de succès, chaîne vide en cas d'échec.
     */
    void zipFinished(const QString &jobId, bool success, const QString &zipPath);
    /**
     * @brief EN: Diagnostic emitted before the terminal signal when the run fails.
     *        FR: Diagnostic émis avant le signal terminal lorsque l'exécution échoue.
     *
     * @param jobId  EN: Owning job. / FR: Job concerné.
     * @param reason EN: Human readable cause (no tool, bad path, exit code, timeout...).
     *               FR: Cause lisible (aucun outil, chemin invalide, code de sortie, délai...).
     */
    void zipError   (const QString &jobId, const QString &reason);

private slots:
    /**
     * @brief EN: Reads the child output line by line and parses "PROGRESS:n" markers.
     *        FR: Lit la sortie enfant ligne par ligne et analyse les marqueurs "PROGRESS:n".
     *
     * EN: Only `zipper` emits those markers; tar and zip simply produce no progress and
     *     rely on the final signal. The percentage is clamped before being forwarded.
     * FR: Seul `zipper` émet ces marqueurs ; tar et zip ne produisent aucune progression
     *     et s'appuient sur le signal final. Le pourcentage est borné avant émission.
     */
    void onReadyRead   ();
    /**
     * @brief EN: Handles process termination and validates the produced archive.
     *        FR: Gère la fin du processus et valide l'archive produite.
     *
     * EN: A non-zero exit code or a crash is a failure. On success the temporary archive
     *     must exist and be non-empty before it replaces the final file.
     * FR: Un code de sortie non nul ou un crash est un échec. En cas de succès l'archive
     *     temporaire doit exister et être non vide avant de remplacer le fichier final.
     *
     * @param exitCode EN: Process exit code. / FR: Code de sortie du processus.
     * @param status   EN: Normal exit or crash. / FR: Sortie normale ou crash.
     */
    void onProcessExit (int exitCode, QProcess::ExitStatus status);
    /**
     * @brief EN: Reacts to QProcess errors; only FailedToStart ends the run here.
     *        FR: Réagit aux erreurs QProcess ; seul FailedToStart conclut ici.
     *
     * EN: Other errors (crash, read/write failure, timeout) are followed by a
     *     finished() signal, so they are handled by onProcessExit() to avoid emitting
     *     two terminal signals.
     * FR: Les autres erreurs (crash, échec de lecture/écriture, délai) sont suivies d'un
     *     signal finished(), elles sont donc traitées par onProcessExit() pour éviter
     *     d'émettre deux signaux terminaux.
     *
     * @param error EN: The reported process error. / FR: L'erreur de processus rapportée.
     */
    void onProcessError(QProcess::ProcessError error);
    /**
     * @brief EN: Enforces the 15-minute ceiling on a compression run.
     *        FR: Applique le plafond de 15 minutes sur une compression.
     *
     * EN: The process is killed and the run fails with an explicit timeout reason, which
     *     prevents a hung archiver from blocking the whole queue.
     * FR: Le processus est tué et l'exécution échoue avec une raison de délai explicite,
     *     ce qui évite qu'un archiveur bloqué ne bloque toute la file.
     */
    void onTimeout     ();

private:
    /// EN: Child process running the archiver; owned by the helper.
    /// FR: Processus enfant exécutant l'archiveur ; possédé par l'utilitaire.
    QProcess *m_process        { nullptr };
    /// EN: Single-shot timer enforcing kZipTimeoutMs.
    /// FR: Minuteur à un coup appliquant kZipTimeoutMs.
    QTimer   *m_timeoutTimer   { nullptr };
    /// EN: Job UUID broadcast with every signal of the current run.
    /// FR: UUID du job diffusé avec chaque signal de l'exécution courante.
    QString   m_currentJobId;
    /// EN: Requested final archive path (absolute, no temp suffix).
    /// FR: Chemin final demandé de l'archive (absolu, sans suffixe temporaire).
    QString   m_expectedZipPath; // EN: final path. / FR: chemin final
    /// EN: Temporary archive actually written by the tool, then renamed on success.
    /// FR: Archive temporaire réellement écrite par l'outil, puis renommée en cas de succès.
    QString   m_tempZipPath;     // EN: temporary path. / FR: chemin temporaire
    /// EN: Absolute source directory, also used as the child working directory.
    /// FR: Dossier source absolu, également utilisé comme répertoire de travail de l'enfant.
    QString   m_sourceDir;
    /// EN: True between a successful start and the terminal signal; guards re-entrancy.
    /// FR: Vrai entre un démarrage réussi et le signal terminal ; garde contre la ré-entrance.
    bool      m_active         { false };

    /**
     * @brief EN: Resolves the bundled `zipper` executable, falling back to PATH.
     *        FR: Résout l'exécutable `zipper` fourni avec l'application, puis le PATH.
     *
     * @return EN: Full path to zipper, or empty when not installed.
     *         FR: Chemin complet de zipper, ou vide s'il n'est pas installé.
     */
    QString zipperExecutablePath() const;
    /**
     * @brief EN: Chooses the backend and builds its command line.
     *        FR: Choisit le moteur et construit sa ligne de commande.
     *
     * EN: Fills program/arguments for zipper, tar or zip; returns false with a reason in
     *     `error` when none is available.
     * FR: Remplit program/arguments pour zipper, tar ou zip ; retourne false avec une
     *     raison dans `error` si aucun n'est disponible.
     *
     * @param program   EN: Receives the executable to run. / FR: Reçoit l'exécutable à lancer.
     * @param arguments EN: Receives the argument list. / FR: Reçoit la liste d'arguments.
     * @param error     EN: Receives the failure reason. / FR: Reçoit la raison de l'échec.
     * @return EN: true when a backend was selected. / FR: true si un moteur a été choisi.
     */
    bool    prepareTool(QString *program, QStringList *arguments, QString *error);
    /**
     * @brief EN: Deletes the temporary archive if it was created.
     *        FR: Supprime l'archive temporaire si elle a été créée.
     */
    void    cleanupTempFile();
    /**
     * @brief EN: Emits the terminal signal once and resets all per-run state.
     *        FR: Émet une seule fois le signal terminal et réinitialise tout l'état d'exécution.
     *
     * EN: Guarded by m_active so concurrent events (exit + timeout, for instance) cannot
     *     produce two zipFinished(). On failure the temp file is removed and zipError()
     *     is emitted first when a reason is given.
     * FR: Protégé par m_active pour que des événements concurrents (sortie + délai, par
     *     exemple) ne puissent produire deux zipFinished(). En cas d'échec le fichier
     *     temporaire est supprimé et zipError() est émis d'abord si une raison est fournie.
     *
     * @param success EN: Outcome reported to listeners. / FR: Résultat rapporté aux abonnés.
     * @param reason  EN: Failure detail, empty for success. / FR: Détail de l'échec, vide en cas de succès.
     */
    void    finish(bool success, const QString &reason = {});
};

#endif // ZIPHELPER_H
