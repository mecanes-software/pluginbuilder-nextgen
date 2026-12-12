#ifndef BUILDQUEUE_H
#define BUILDQUEUE_H

#include "buildjobmodel.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QUrl>

class QTimer;

class BuildRunner;
class JobStorage;
class LogModel;
class SettingsManager;

/**
 * @file buildqueue.h
 * @brief EN: Declares BuildQueue, the QML-facing orchestrator that owns jobs, persistence, the runner and per-job aggregation.
 *        FR: Déclare BuildQueue, l'orchestrateur exposé au QML qui possède les jobs, la persistance, l'exécuteur et l'agrégation par job.
 */

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildQueue — central orchestrator exposed to QML
 *  FR: BuildQueue — orchestrateur central exposé au QML
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Responsibilities:
 *    1. Create / edit / delete BuildJob objects
 *    2. Persist the queue (JobStorage)
 *    3. Delegate execution to BuildRunner
 *    4. Track remaining tasks per job (one job = N tasks)
 *    5. Relay progress, logs and build completion to QML
 *
 *  FR: Responsabilités :
 *    1. Créer / modifier / supprimer des BuildJob
 *    2. Persister la queue (JobStorage)
 *    3. Déléguer l'exécution à BuildRunner
 *    4. Suivre les tâches restantes par job (un job = N tâches)
 *    5. Relayer progression, logs et fin de build au QML
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @brief EN: Central orchestrator exposed to QML: manages BuildJob objects, persists the queue, drives BuildRunner and aggregates per-job task results.
 *        FR: Orchestrateur central exposé au QML : gère les BuildJob, persiste la file, pilote BuildRunner et agrège les résultats de tâches par job.
 *
 * EN: BuildQueue is the façade used by the QML layer. It owns the BuildJobModel (list model), JobStorage
 *     (jobs.json persistence), BuildRunner (actual UBT execution) and an elapsed-time timer. Jobs can be
 *     added, edited, removed, started, paused, cancelled, exported and imported. Because one job expands into
 *     N×M tasks (UE versions × platforms), BuildQueue keeps a JobProgress entry per job to count remaining
 *     tasks, accumulate success and publish a single buildFinished() when the last task completes.
 * FR: BuildQueue est la façade utilisée par la couche QML. Elle possède le BuildJobModel (modèle de liste),
 *     JobStorage (persistance jobs.json), BuildRunner (exécution UBT réelle) et un timer de temps écoulé. Les
 *     jobs peuvent être ajoutés, modifiés, supprimés, démarrés, mis en pause, annulés, exportés et importés.
 *     Comme un job se décompose en N×M tâches (versions UE × plateformes), BuildQueue conserve une entrée
 *     JobProgress par job pour compter les tâches restantes, cumuler le succès et publier un unique
 *     buildFinished() quand la dernière tâche se termine.
 *
 * EN: State model: m_running is recomputed from the runner and the progress map, m_paused only gates the
 *     dequeue of new tasks, m_activeCount counts tasks currently inside UBT (or ZIP), and m_cancelledJobs
 *     neutralises the late taskFinished() signal of a job that the user cancelled while it was running.
 * FR: Modèle d'état : m_running est recalculé depuis l'exécuteur et la table de progression, m_paused ne
 *     bloque que le dépilage de nouvelles tâches, m_activeCount compte les tâches actuellement dans UBT (ou
 *     le ZIP), et m_cancelledJobs neutralise le signal taskFinished() tardif d'un job annulé par l'utilisateur
 *     pendant son exécution.
 *
 * EN: Persistence is best-effort: every mutating action calls persist(), which delegates to JobStorage::save()
 *     and reports failures through errorOccurred() without rolling back the in-memory state.
 * FR: La persistance est au mieux : chaque action de mutation appelle persist(), qui délègue à
 *     JobStorage::save() et signale les échecs via errorOccurred() sans annuler l'état en mémoire.
 *
 * @note EN: All Q_INVOKABLE methods and Q_PROPERTY getters are designed to be called directly from QML. / FR: Toutes les méthodes Q_INVOKABLE et les getters Q_PROPERTY sont conçus pour être appelés directement depuis QML.
 */
class BuildQueue : public QObject
{
    Q_OBJECT

    Q_PROPERTY(BuildJobModel* model READ model CONSTANT) ///< EN: Constant access to the job list model rendered by QML; created in the constructor and never replaced. / FR: Accès constant au modèle de liste de jobs affiché par QML ; créé dans le constructeur et jamais remplacé.
    Q_PROPERTY(bool running READ running NOTIFY runningChanged) ///< EN: true while the runner is active, tasks are pending or jobs are still tracked in m_jobProgress. / FR: true tant que l'exécuteur est actif, des tâches sont en attente ou des jobs sont encore suivis dans m_jobProgress.
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged) ///< EN: true when the queue is paused; the current task keeps running but no new task is dequeued. / FR: true quand la file est en pause ; la tâche courante continue mais aucune nouvelle tâche n'est dépilée.
    Q_PROPERTY(int activeCount READ activeCount NOTIFY activeCountChanged) ///< EN: Number of tasks currently executing (UBT process or ZIP export); exposed to QML for live activity display. / FR: Nombre de tâches en cours d'exécution (processus UBT ou export ZIP) ; exposé au QML pour l'affichage de l'activité en direct.

    Q_PROPERTY(int countBuilding READ countBuilding NOTIFY statsChanged) ///< EN: Number of jobs whose status is JobStatus::Building. / FR: Nombre de jobs dont le statut est JobStatus::Building.
    Q_PROPERTY(int countQueued READ countQueued NOTIFY statsChanged) ///< EN: Number of jobs whose status is JobStatus::Queued. / FR: Nombre de jobs dont le statut est JobStatus::Queued.
    Q_PROPERTY(int countDone READ countDone NOTIFY statsChanged) ///< EN: Number of jobs whose status is JobStatus::Done. / FR: Nombre de jobs dont le statut est JobStatus::Done.
    Q_PROPERTY(int countFailed READ countFailed NOTIFY statsChanged) ///< EN: Number of jobs whose status is JobStatus::Failed. / FR: Nombre de jobs dont le statut est JobStatus::Failed.
    Q_PROPERTY(int countPartial READ countPartial NOTIFY statsChanged) ///< EN: Number of jobs whose status is JobStatus::Partial (some tasks succeeded, some failed). / FR: Nombre de jobs dont le statut est JobStatus::Partial (certaines tâches ont réussi, d'autres échoué).
    Q_PROPERTY(QString elapsedText READ elapsedText NOTIFY elapsedTextChanged) ///< EN: Elapsed queue time formatted as hh:mm:ss, or an empty string before the first task. / FR: Temps écoulé de la file formaté en hh:mm:ss, ou chaîne vide avant la première tâche.

public:
    /**
     * @brief EN: Builds the queue, creates the model, storage and runner, wires their signals and restores the persisted jobs.
     *        FR: Construit la file, crée le modèle, le stockage et l'exécuteur, connecte leurs signaux et restaure les jobs persistés.
     *
     * EN: The runner's progress, log, task-started and task-finished signals are forwarded to the private slots;
     *     allFinished() simply triggers a running-state recomputation. A one-second timer refreshes elapsedText.
     *     JobStorage::saveError/loadError are promoted to errorOccurred(). When loading fails, the previous queue
     *     is kept and an error is surfaced instead of clearing the model.
     * FR: Les signaux progression, log, début et fin de tâche de l'exécuteur sont transmis aux slots privés ;
     *     allFinished() déclenche simplement un recalcul de l'état d'exécution. Un timer d'une seconde rafraîchit
     *     elapsedText. Les signaux saveError/loadError de JobStorage sont promus en errorOccurred(). Si le
     *     chargement échoue, la file précédente est conservée et une erreur est remontée au lieu de vider le modèle.
     *
     * @param settings EN: Settings provider forwarded to BuildRunner (UBT paths, default output folder); may be null. / FR: Fournisseur de configuration transmis à BuildRunner (chemins UBT, dossier de sortie par défaut) ; peut être nul.
     * @param logModel EN: Log sink receiving every UBT line; may be null, in which case only file logs are written. / FR: Puits de logs recevant chaque ligne UBT ; peut être nul, auquel cas seuls les logs fichier sont écrits.
     * @param parent EN: Standard QObject parent, normally the QML engine or application root. / FR: Parent QObject standard, normalement le moteur QML ou la racine applicative.
     */
    explicit BuildQueue(SettingsManager *settings,
                        LogModel *logModel,
                        QObject *parent = nullptr);

    /**
     * @brief EN: Returns the job list model exposed to QML.
     *        FR: Retourne le modèle de liste de jobs exposé au QML.
     *
     * @return EN: The owned BuildJobModel; never null after construction. / FR: Le BuildJobModel possédé ; jamais nul après construction.
     */
    BuildJobModel* model()       const { return m_model; }
    /**
     * @brief EN: Returns the cached running state of the queue.
     *        FR: Retourne l'état d'exécution mis en cache de la file.
     *
     * EN: Updated by recomputeRunning() from the runner state, pending tasks and m_jobProgress; not a direct
     *     query of QProcess, so it also stays true between two tasks of the same job.
     * FR: Mis à jour par recomputeRunning() à partir de l'état de l'exécuteur, des tâches en attente et de
     *     m_jobProgress ; ce n'est pas une interrogation directe de QProcess, il reste donc vrai entre deux
     *     tâches d'un même job.
     *
     * @return EN: Value of m_running. / FR: Valeur de m_running.
     */
    bool           running()     const { return m_running; }
    /**
     * @brief EN: Returns the pause flag of the queue.
     *        FR: Retourne l'indicateur de pause de la file.
     *
     * @return EN: Value of m_paused, mirrored to BuildRunner through setPaused(). / FR: Valeur de m_paused, répercutée sur BuildRunner via setPaused().
     */
    bool           paused()      const { return m_paused; }
    /**
     * @brief EN: Returns the number of atomic tasks currently executing.
     *        FR: Retourne le nombre de tâches atomiques en cours d'exécution.
     *
     * @return EN: Value of m_activeCount, incremented per taskStarted() and decremented per taskFinished(). / FR: Valeur de m_activeCount, incrémentée à chaque taskStarted() et décrémentée à chaque taskFinished().
     */
    int            activeCount() const { return m_activeCount; }

    /**
     * @brief EN: Counts jobs currently in the Building status.
     *        FR: Compte les jobs actuellement au statut Building.
     *
     * @return EN: Number of matching rows returned by countByStatus(). / FR: Nombre de lignes correspondantes retourné par countByStatus().
     */
    int countBuilding() const { return countByStatus(JobStatus::Building); }
    /**
     * @brief EN: Counts jobs currently in the Queued status.
     *        FR: Compte les jobs actuellement au statut Queued.
     *
     * @return EN: Number of matching rows returned by countByStatus(). / FR: Nombre de lignes correspondantes retourné par countByStatus().
     */
    int countQueued()   const { return countByStatus(JobStatus::Queued);   }
    /**
     * @brief EN: Counts jobs currently in the Done status.
     *        FR: Compte les jobs actuellement au statut Done.
     *
     * @return EN: Number of matching rows returned by countByStatus(). / FR: Nombre de lignes correspondantes retourné par countByStatus().
     */
    int countDone()     const { return countByStatus(JobStatus::Done);     }
    /**
     * @brief EN: Counts jobs currently in the Failed status.
     *        FR: Compte les jobs actuellement au statut Failed.
     *
     * @return EN: Number of matching rows returned by countByStatus(). / FR: Nombre de lignes correspondantes retourné par countByStatus().
     */
    int countFailed()   const { return countByStatus(JobStatus::Failed);   }
    /**
     * @brief EN: Counts jobs currently in the Partial status.
     *        FR: Compte les jobs actuellement au statut Partial.
     *
     * @return EN: Number of matching rows returned by countByStatus(). / FR: Nombre de lignes correspondantes retourné par countByStatus().
     */
    int countPartial()  const { return countByStatus(JobStatus::Partial);  }
    /**
     * @brief EN: Formats the elapsed queue time as hh:mm:ss.
     *        FR: Formate le temps écoulé de la file en hh:mm:ss.
     *
     * EN: Returns an empty string while m_elapsed is invalid (no task has started yet). Hours are not capped
     *     at 24 and every field is zero-padded to two digits.
     * FR: Retourne une chaîne vide tant que m_elapsed est invalide (aucune tâche n'a encore démarré). Les heures
     *     ne sont pas limitées à 24 et chaque champ est complété à deux chiffres avec des zéros.
     *
     * @return EN: "hh:mm:ss" or an empty string. / FR: "hh:mm:ss" ou une chaîne vide.
     */
    QString elapsedText() const;

    // ── Actions QML ─────────────────────────────────────────────────
    /**
     * @brief EN: Validates the inputs, creates a queued BuildJob and returns its UUID (or an empty string on failure).
     *        FR: Valide les entrées, crée un BuildJob en file et retourne son UUID (ou une chaîne vide en cas d'échec).
     *
     * EN: Empty names/versions are defaulted to "Untitled"/"1.0", the plugin path is made absolute and the output
     *     folder is normalized/created by validateJobInput(). Options are applied in a fixed order and optFAB is
     *     set last because BuildJob::setOptFAB forces the cleanup/ZIP options. The job starts in Queued with the
     *     message "Waiting for worker"; jobAdded/statsChanged are emitted and the queue is persisted. Validation
     *     failures are reported through errorOccurred() and no job is created.
     * FR: Les noms/versions vides deviennent "Untitled"/"1.0", le chemin du plugin est rendu absolu et le dossier
     *     de sortie est normalisé/créé par validateJobInput(). Les options sont appliquées dans un ordre fixe et
     *     optFAB en dernier car BuildJob::setOptFAB force les options de nettoyage/ZIP. Le job démarre en Queued
     *     avec le message "Waiting for worker" ; jobAdded/statsChanged sont émis et la file est persistée. Les
     *     échecs de validation sont signalés via errorOccurred() et aucun job n'est créé.
     *
     * @param name EN: Display name; empty becomes "Untitled". / FR: Nom affiché ; vide devient "Untitled".
     * @param version EN: Business version string; empty becomes "1.0". / FR: Chaîne de version métier ; vide devient "1.0".
     * @param pluginPath EN: Path to the .uplugin supplied by QML. / FR: Chemin du .uplugin fourni par QML.
     * @param distPath EN: Root output folder; empty falls back to SettingsManager's default. / FR: Dossier de sortie racine ; vide utilise le défaut de SettingsManager.
     * @param ueVersions EN: Selected UE versions, at least one. / FR: Versions UE sélectionnées, au moins une.
     * @param platforms EN: Selected target platforms, at least one. / FR: Plateformes cibles sélectionnées, au moins une.
     * @param buildProfile EN: "Production" or "Debug". / FR: "Production" ou "Debug".
     * @param priority EN: "Urgent", "High" or any other value treated as normal. / FR: "Urgent", "High" ou toute autre valeur traitée comme normale.
     * @param optFAB EN: Fab option, reserved and forced last. / FR: Option Fab, réservée et appliquée en dernier.
     * @param optZIP EN: Create a ZIP after a successful build. / FR: Créer un ZIP après un build réussi.
     * @param optCleanInter EN: Remove Intermediate after a successful build. / FR: Supprimer Intermediate après un build réussi.
     * @param optCleanBin EN: Remove Binaries after a successful build. / FR: Supprimer Binaries après un build réussi.
     * @param optValidation EN: Validate the .uplugin before building. / FR: Valider le .uplugin avant le build.
     * @return EN: UUID of the new job, or an empty QString if validation failed. / FR: UUID du nouveau job, ou QString vide si la validation a échoué.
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
        bool optCleanInter, bool optCleanBin, bool optValidation
        );

    /**
     * @brief EN: Validates and updates an existing job that is still editable (Queued or Partial).
     *        FR: Valide et met à jour un job existant encore éditable (Queued ou Partial).
     *
     * EN: Jobs that are Building, Done or Failed are rejected with errorOccurred(). The same validation and
     *     normalization as addJob() is applied, but status/message are left untouched so the job keeps its
     *     place and state. optFAB is again applied last. Emits jobUpdated/statsChanged and persists on success.
     * FR: Les jobs Building, Done ou Failed sont rejetés avec errorOccurred(). La même validation et
     *     normalisation que addJob() est appliquée, mais le statut/message restent inchangés afin que le job
     *     conserve sa place et son état. optFAB est de nouveau appliqué en dernier. Émet jobUpdated/statsChanged
     *     et persiste en cas de succès.
     *
     * @param id EN: UUID of the job to update. / FR: UUID du job à mettre à jour.
     * @param name EN: New display name; empty becomes "Untitled". / FR: Nouveau nom affiché ; vide devient "Untitled".
     * @param version EN: New business version; empty becomes "1.0". / FR: Nouvelle version métier ; vide devient "1.0".
     * @param pluginPath EN: New .uplugin path. / FR: Nouveau chemin .uplugin.
     * @param distPath EN: New root output folder. / FR: Nouveau dossier de sortie racine.
     * @param ueVersions EN: New UE version list. / FR: Nouvelle liste de versions UE.
     * @param platforms EN: New platform list. / FR: Nouvelle liste de plateformes.
     * @param buildProfile EN: New build profile. / FR: Nouveau profil de build.
     * @param priority EN: New priority. / FR: Nouvelle priorité.
     * @param optFAB EN: Fab option, reserved and forced last. / FR: Option Fab, réservée et appliquée en dernier.
     * @param optZIP EN: Create a ZIP after a successful build. / FR: Créer un ZIP après un build réussi.
     * @param optCleanInter EN: Remove Intermediate after a successful build. / FR: Supprimer Intermediate après un build réussi.
     * @param optCleanBin EN: Remove Binaries after a successful build. / FR: Supprimer Binaries après un build réussi.
     * @param optValidation EN: Validate the .uplugin before building. / FR: Valider le .uplugin avant le build.
     * @return EN: true when the job was found, editable and updated; false otherwise. / FR: true si le job a été trouvé, était éditable et a été mis à jour ; false sinon.
     */
    Q_INVOKABLE bool updateJob(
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
        bool optCleanInter, bool optCleanBin, bool optValidation
        );

    /**
     * @brief EN: Removes a job: cancels its runner tasks, drops its progress/cancellation state and deletes the model row.
     *        FR: Supprime un job : annule ses tâches dans l'exécuteur, efface sa progression/annulation et supprime la ligne du modèle.
     *
     * EN: Does nothing for an empty id. After removal it emits jobRemoved/statsChanged, recomputes the running
     *     state and persists the queue.
     * FR: Ne fait rien pour un id vide. Après suppression, émet jobRemoved/statsChanged, recalcule l'état
     *     d'exécution et persiste la file.
     *
     * @param id EN: UUID of the job to remove. / FR: UUID du job à supprimer.
     */
    Q_INVOKABLE void removeJob (const QString &id);
    /**
     * @brief EN: Clears the whole queue: stops the runner, drops all jobs, resets counters and the elapsed timer.
     *        FR: Vide toute la file : stoppe l'exécuteur, supprime tous les jobs, remet à zéro les compteurs et le chronomètre.
     *
     * EN: Also unpauses both BuildQueue and BuildRunner. Every state-change signal is emitted explicitly and the
     *     empty queue is persisted.
     * FR: Retire aussi la pause de BuildQueue et de BuildRunner. Tous les signaux de changement d'état sont émis
     *     explicitement et la file vide est persistée.
     */
    Q_INVOKABLE void clearAll  ();
    /**
     * @brief EN: Starts every Queued/Partial job that is not already tracked, in descending priority order.
     *        FR: Démarre tous les jobs Queued/Partial non déjà suivis, par ordre de priorité décroissante.
     *
     * EN: Uses a stable sort so jobs with equal priority keep their model order. Each job receives the default
     *     output folder when empty, is validated again (invalid jobs move to Failed with the reason) and is
     *     expanded into BuildTask entries by enqueueJob(). Finally stats are refreshed, the running state is
     *     recomputed and the queue is persisted.
     * FR: Utilise un tri stable afin que les jobs de même priorité conservent l'ordre du modèle. Chaque job reçoit
     *     le dossier de sortie par défaut s'il est vide, est revalidé (les jobs invalides passent en Failed avec la
     *     raison) et est décomposé en BuildTask par enqueueJob(). Enfin les statistiques sont rafraîchies, l'état
     *     d'exécution recalculé et la file persistée.
     */
    Q_INVOKABLE void startQueue();
    /**
     * @brief EN: Starts one specific job immediately, bypassing the priority ordering of startQueue().
     *        FR: Démarre immédiatement un job précis, sans tenir compte de l'ordre de priorité de startQueue().
     *
     * EN: Rejects unknown ids and jobs already Building or tracked in m_jobProgress. Validation failures move the
     *     job to Failed, persist that state and return; success enqueues all of its tasks.
     * FR: Rejette les ids inconnus et les jobs déjà Building ou suivis dans m_jobProgress. Les échecs de validation
     *     passent le job en Failed, persistent cet état et retournent ; en cas de succès, toutes ses tâches sont
     *     mises en file.
     *
     * @param id EN: UUID of the job to start. / FR: UUID du job à démarrer.
     */
    Q_INVOKABLE void buildNow  (const QString &id);

    // EN: Pause/resume toggle. The current build finishes; subsequent tasks wait for resume.
    // FR: Bascule pause/reprise. Le build en cours se termine ; les suivants attendent la reprise.
    /**
     * @brief EN: Pauses the queue: the current task finishes, subsequent tasks wait for resume.
     *        FR: Met la file en pause : la tâche courante se termine, les suivantes attendent la reprise.
     *
     * EN: Idempotent. Forwards the flag to BuildRunner and emits pausedChanged().
     * FR: Idempotent. Transmet l'indicateur à BuildRunner et émet pausedChanged().
     */
    Q_INVOKABLE void pauseQueue();
    /**
     * @brief EN: Resumes the queue and lets BuildRunner start the next pending task immediately.
     *        FR: Reprend la file et laisse BuildRunner démarrer immédiatement la tâche suivante en attente.
     *
     * EN: Idempotent. Clears the flag on both objects, emits pausedChanged() and recomputes the running state.
     * FR: Idempotent. Efface l'indicateur sur les deux objets, émet pausedChanged() et recalcule l'état d'exécution.
     */
    Q_INVOKABLE void resumeQueue();
    /**
     * @brief EN: Cancels one job and returns it to the Queued state with progress reset and message "Cancelled".
     *        FR: Annule un job et le remet à l'état Queued avec progression à zéro et message "Cancelled".
     *
     * EN: The runner drops its queued tasks and, if the job is current, kills the active process/ZIP. When the
     *     task is still active, the id is inserted into m_cancelledJobs so the incoming taskFinished() is
     *     neutralised and cannot mark the job Done/Failed; otherwise progress state is removed immediately.
     * FR: L'exécuteur retire ses tâches en file et, si le job est courant, tue le processus/ZIP actif. Quand la
     *     tâche est encore active, l'id est inséré dans m_cancelledJobs afin que le taskFinished() à venir soit
     *     neutralisé et ne marque pas le job Done/Failed ; sinon l'état de progression est retiré immédiatement.
     *
     * @param id EN: UUID of the job to cancel. / FR: UUID du job à annuler.
     */
    Q_INVOKABLE void cancelJob (const QString &id);
    /**
     * @brief EN: Cancels the currently running job without touching the others.
     *        FR: Annule le job en cours d'exécution sans toucher aux autres.
     *
     * EN: If the runner reports a current job id, delegates to cancelJob(). Otherwise it calls cancelAll() on the
     *     runner and resets every tracked job to Queued/0/"Cancelled", clears the progress maps and active count.
     * FR: Si l'exécuteur rapporte un id de job courant, délègue à cancelJob(). Sinon, appelle cancelAll() sur
     *     l'exécuteur et remet chaque job suivi à Queued/0/"Cancelled", efface les tables de progression et le
     *     compteur actif.
     */
    Q_INVOKABLE void cancelRunning();

    /**
     * @brief EN: Exports the whole queue to a JSON file through JobStorage.
     *        FR: Exporte toute la file dans un fichier JSON via JobStorage.
     *
     * @param filePath EN: Destination file chosen in QML. / FR: Fichier de destination choisi dans QML.
     * @return EN: true on success; on failure errorOccurred() is emitted and false is returned. / FR: true en cas de succès ; en cas d'échec, errorOccurred() est émis et false est retourné.
     */
    Q_INVOKABLE bool exportJobs (const QString &filePath);
    /**
     * @brief EN: Imports a queue from a JSON file, replacing the current jobs.
     *        FR: Importe une file depuis un fichier JSON, en remplaçant les jobs actuels.
     *
     * EN: Refused while the runner is running or has pending tasks. JobProgress/cancellation state is cleared,
     *     because imported jobs start fresh (JobStorage has already turned "building" statuses back to "queued").
     *     The imported queue is then persisted; a save failure is reported without undoing the import.
     * FR: Refusé tant que l'exécuteur tourne ou a des tâches en attente. L'état de progression/annulation est
     *     effacé, car les jobs importés repartent de zéro (JobStorage a déjà retransformé les statuts "building"
     *     en "queued"). La file importée est ensuite persistée ; un échec de sauvegarde est signalé sans annuler
     *     l'import.
     *
     * @param filePath EN: Source JSON file chosen in QML. / FR: Fichier JSON source choisi dans QML.
     * @return EN: true when the import succeeded, false otherwise. / FR: true quand l'import a réussi, false sinon.
     */
    Q_INVOKABLE bool importJobs (const QString &filePath);

    /**
     * @brief EN: Returns the directory where per-job and global log files are appended.
     *        FR: Retourne le dossier où sont ajoutés les fichiers de log par job et globaux.
     *
     * @return EN: <AppDataLocation>/logs. / FR: <AppDataLocation>/logs.
     */
    Q_INVOKABLE QString logsFolder() const;
    /**
     * @brief EN: Opens the logs folder in the platform file manager, creating it first if needed.
     *        FR: Ouvre le dossier des logs dans le gestionnaire de fichiers de la plateforme, en le créant au besoin.
     *
     * EN: Reports errorOccurred() when QDesktopServices cannot open the folder.
     * FR: Signale errorOccurred() quand QDesktopServices ne peut pas ouvrir le dossier.
     */
    Q_INVOKABLE void    openLogsFolder();

    // EN: Reliable QML URL → local path conversion (UNC, spaces, encoding).
    // FR: Conversion fiable URL QML → chemin local (UNC, espaces, encodage).
    /**
     * @brief EN: Converts a QML URL to a local filesystem path, preserving UNC paths, spaces and percent-decoding.
     *        FR: Convertit une URL QML en chemin local, en préservant les chemins UNC, les espaces et le décodage des pourcentages.
     *
     * EN: Local file URLs use QUrl::toLocalFile() and native separators; a scheme-less string is treated as a raw
     *     path; any other URL (http, qrc...) is returned unchanged.
     * FR: Les URL de fichier local passent par QUrl::toLocalFile() et les séparateurs natifs ; une chaîne sans
     *     schéma est traitée comme un chemin brut ; toute autre URL (http, qrc...) est retournée inchangée.
     *
     * @param url EN: URL received from a QML file dialog. / FR: URL reçue d'une boîte de dialogue de fichiers QML.
     * @return EN: Native local path, raw string or unchanged URL. / FR: Chemin local natif, chaîne brute ou URL inchangée.
     */
    Q_INVOKABLE QString urlToLocalFile(const QUrl &url) const;

signals:
    /**
     * @brief EN: Emitted when the cached running state of the queue changes.
     *        FR: Émis quand l'état d'exécution mis en cache de la file change.
     */
    void runningChanged();
    /**
     * @brief EN: Emitted when the queue enters or leaves the paused state.
     *        FR: Émis quand la file entre ou sort de l'état de pause.
     */
    void pausedChanged();
    /**
     * @brief EN: Emitted when the number of executing tasks changes.
     *        FR: Émis quand le nombre de tâches en cours d'exécution change.
     */
    void activeCountChanged();

    /**
     * @brief EN: Emitted after a job was created; carries its UUID.
     *        FR: Émis après la création d'un job ; porte son UUID.
     *
     * @param id EN: UUID of the new job. / FR: UUID du nouveau job.
     */
    void jobAdded    (const QString &id);
    /**
     * @brief EN: Emitted after a job was removed from the model.
     *        FR: Émis après le retrait d'un job du modèle.
     *
     * @param id EN: UUID of the removed job. / FR: UUID du job supprimé.
     */
    void jobRemoved  (const QString &id);
    /**
     * @brief EN: Emitted after an editable job was updated.
     *        FR: Émis après la mise à jour d'un job éditable.
     *
     * @param id EN: UUID of the updated job. / FR: UUID du job mis à jour.
     */
    void jobUpdated  (const QString &id);
    /**
     * @brief EN: Emitted when the first task of a job actually starts, i.e. once per build run.
     *        FR: Émis quand la première tâche d'un job démarre réellement, soit une fois par exécution.
     *
     * @param id EN: UUID of the job that started building. / FR: UUID du job dont le build démarre.
     */
    void buildStarted(const QString &id);
    /**
     * @brief EN: Emitted exactly once when all tasks of a job have completed.
     *        FR: Émis exactement une fois quand toutes les tâches d'un job sont terminées.
     *
     * EN: success is true only if every task of the job succeeded (logical AND accumulated in JobProgress).
     * FR: success est vrai uniquement si toutes les tâches du job ont réussi (ET logique cumulé dans JobProgress).
     *
     * @param id EN: UUID of the finished job. / FR: UUID du job terminé.
     * @param success EN: true when no task of the job failed. / FR: true quand aucune tâche du job n'a échoué.
     */
    void buildFinished(const QString &id, bool success);
    /**
     * @brief EN: Emitted for validation, IO, persistence and import/export errors that QML should surface.
     *        FR: Émis pour les erreurs de validation, d'E/S, de persistance et d'import/export que QML doit signaler.
     *
     * @param message EN: Human-readable error message. / FR: Message d'erreur lisible.
     */
    void errorOccurred(const QString &message);

    /**
     * @brief EN: Emitted whenever the per-status job counts may have changed.
     *        FR: Émis quand les compteurs de jobs par statut ont pu changer.
     *
     * EN: Not used by a dedicated property setter, but drives every countXxx NOTIFY binding.
     * FR: Aucun setter dédié ne l'utilise, mais il pilote toutes les liaisons NOTIFY countXxx.
     */
    void statsChanged();
    /**
     * @brief EN: Emitted once per second while the elapsed timer runs, and when it starts/stops.
     *        FR: Émis une fois par seconde pendant que le chronomètre tourne, et à son démarrage/arrêt.
     */
    void elapsedTextChanged();

private slots:
    /**
     * @brief EN: Applies a progress percentage reported by BuildRunner to the matching job.
     *        FR: Applique un pourcentage de progression rapporté par BuildRunner au job correspondant.
     *
     * @param jobId EN: UUID of the job being built. / FR: UUID du job en cours de build.
     * @param progress EN: 0–100 value parsed from UBT output. / FR: Valeur 0–100 extraite de la sortie UBT.
     */
    void onRunnerProgress (const QString &jobId, int progress);
    /**
     * @brief EN: Forwards one UBT line to LogModel and to the per-job log file.
     *        FR: Transmet une ligne UBT au LogModel et au fichier de log par job.
     *
     * @param jobId EN: UUID of the job being built. / FR: UUID du job en cours de build.
     * @param level EN: INFO/WARN/ERROR/SUCCESS. / FR: INFO/WARN/ERROR/SUCCESS.
     * @param msg EN: Cleaned output line. / FR: Ligne de sortie nettoyée.
     */
    void onRunnerLogLine  (const QString &jobId, const QString &level, const QString &msg);
    /**
     * @brief EN: Handles the real start of a task: marks its job Building, counts it active and starts the elapsed timer.
     *        FR: Traite le démarrage réel d'une tâche : passe son job en Building, la compte active et démarre le chronomètre.
     *
     * EN: A job is considered to start on its first task (remaining == total); only then is progress reset to 0
     *     and buildStarted() emitted. Every task increments m_activeCount and updates the job message with the
     *     UE version and platform currently being compiled.
     * FR: Un job est considéré démarrer à sa première tâche (remaining == total) ; c'est seulement alors que la
     *     progression est remise à 0 et que buildStarted() est émis. Chaque tâche incrémente m_activeCount et met
     *     à jour le message du job avec la version UE et la plateforme en cours de compilation.
     *
     * @param jobId EN: UUID of the job owning the task. / FR: UUID du job propriétaire de la tâche.
     * @param ueVersion EN: UE version being built. / FR: Version UE en cours de build.
     * @param platform EN: Target platform being built. / FR: Plateforme cible en cours de build.
     */
    void onRunnerTaskStarted(const QString &jobId,
                             const QString &ueVersion,
                             const QString &platform);
    /**
     * @brief EN: Aggregates one finished task into its job and publishes the job-level result when the last task completes.
     *        FR: Agrège une tâche terminée dans son job et publie le résultat du job quand la dernière tâche se termine.
     *
     * EN: Decrements m_activeCount, stops the elapsed timer when nothing remains, neutralises cancelled jobs via
     *     m_cancelledJobs, handles tasks rejected before any JobProgress entry existed, accumulates success with
     *     a logical AND, decrements remaining, updates the job progress/message and finally emits buildFinished()
     *     with the cumulative result. Each path persists and recomputes the running state.
     * FR: Décrémente m_activeCount, arrête le chronomètre quand plus rien ne reste, neutralise les jobs annulés via
     *     m_cancelledJobs, traite les tâches rejetées avant toute entrée JobProgress, cumule le succès par ET
     *     logique, décrémente remaining, met à jour la progression/le message du job et émet enfin buildFinished()
     *     avec le résultat cumulé. Chaque branche persiste et recalcule l'état d'exécution.
     *
     * @param jobId EN: UUID of the job owning the task. / FR: UUID du job propriétaire de la tâche.
     * @param success EN: Result of this atomic task. / FR: Résultat de cette tâche atomique.
     */
    void onRunnerFinished (const QString &jobId, bool success);

private:
    /**
     * @brief EN: Per-job aggregation of task results, used to turn N×M atomic tasks into one job-level status.
     *        FR: Agrégation par job des résultats de tâches, utilisée pour transformer N×M tâches atomiques en un statut unique de job.
     */
    struct JobProgress {
        int  total     { 0 }; ///< EN: Total number of tasks created for the job (UE versions × platforms). / FR: Nombre total de tâches créées pour le job (versions UE × plateformes).
        int  remaining { 0 }; ///< EN: Tasks not yet finished; reaching 0 triggers the final job status. / FR: Tâches pas encore terminées ; atteindre 0 déclenche le statut final du job.
        bool success   { true }; ///< EN: Logical AND of every task result so far; one failure makes the whole job fail. / FR: ET logique de tous les résultats de tâches ; un seul échec fait échouer tout le job.
    };

    BuildJobModel  *m_model     { nullptr }; ///< EN: List model of jobs exposed to QML; owned child. / FR: Modèle de liste des jobs exposé au QML ; enfant possédé.
    JobStorage     *m_storage   { nullptr }; ///< EN: JSON persistence helper for jobs.json and import/export; owned child. / FR: Helper de persistance JSON pour jobs.json et l'import/export ; enfant possédé.
    BuildRunner    *m_runner    { nullptr }; ///< EN: Actual UBT executor; owned child whose signals feed the private slots. / FR: Exécuteur UBT réel ; enfant possédé dont les signaux alimentent les slots privés.
    SettingsManager*m_settings  { nullptr }; ///< EN: Configuration provider (UBT paths, default output folder); not owned, may be null. / FR: Fournisseur de configuration (chemins UBT, dossier de sortie par défaut) ; non possédé, peut être nul.
    LogModel       *m_logModel  { nullptr }; ///< EN: UI log sink receiving every UBT line; not owned, may be null. / FR: Puits de logs de l'interface recevant chaque ligne UBT ; non possédé, peut être nul.

    bool m_running     { false }; ///< EN: Cached "queue is working" state, recomputed from runner/pending/progress. / FR: État mis en cache "la file travaille", recalculé depuis l'exécuteur/les tâches en attente/la progression.
    bool m_paused      { false }; ///< EN: Queue pause flag mirrored to BuildRunner; blocks new task starts only. / FR: Indicateur de pause répercuté sur BuildRunner ; bloque uniquement le démarrage de nouvelles tâches.
    int  m_activeCount { 0 }; ///< EN: Number of tasks currently executing; incremented on taskStarted, decremented on taskFinished. / FR: Nombre de tâches en cours d'exécution ; incrémenté à taskStarted, décrémenté à taskFinished.

    QElapsedTimer m_elapsed; ///< EN: Wall-clock timer from the first task start until the queue goes idle; invalidated by clearAll(). / FR: Chronomètre horloge depuis le démarrage de la première tâche jusqu'à l'inactivité de la file ; invalidé par clearAll().
    QTimer       *m_elapsedTimer { nullptr }; ///< EN: One-second timer that republishes elapsedText while builds are active. / FR: Timer d'une seconde qui republie elapsedText pendant que des builds sont actifs.

    QHash<QString, JobProgress> m_jobProgress; ///< EN: Progress/aggregation entry for each job that has tasks enqueued; erased when the job reaches its final status. / FR: Entrée de progression/agrégation pour chaque job ayant des tâches en file ; effacée quand le job atteint son statut final.
    QSet<QString>               m_cancelledJobs; ///< EN: Jobs cancelled while active, so the incoming taskFinished() is neutralised and cannot change their status. / FR: Jobs annulés pendant leur exécution, afin que le taskFinished() à venir soit neutralisé et ne change pas leur statut.

    /**
     * @brief EN: Saves the current queue through JobStorage and reports failures.
     *        FR: Sauvegarde la file courante via JobStorage et signale les échecs.
     *
     * EN: Best-effort: an error does not roll back the in-memory mutation. Does nothing if m_storage is null.
     * FR: Au mieux : une erreur n'annule pas la mutation en mémoire. Ne fait rien si m_storage est nul.
     */
    void persist();
    /**
     * @brief EN: Recomputes m_running from the runner state, pending tasks and tracked jobs, emitting runningChanged() on change.
     *        FR: Recalcule m_running depuis l'état de l'exécuteur, les tâches en attente et les jobs suivis, en émettant runningChanged() au changement.
     *
     * EN: The queue is considered running while a task is tracked in m_jobProgress even between two UBT processes,
     *     which keeps the UI in "running" state for the whole job.
     * FR: La file est considérée en cours tant qu'une tâche est suivie dans m_jobProgress, même entre deux processus
     *     UBT, ce qui maintient l'interface en état "running" pendant tout le job.
     */
    void recomputeRunning();
    /**
     * @brief EN: Expands one job into BuildTask entries (one per UE version × platform) and enqueues them in BuildRunner.
     *        FR: Décompose un job en BuildTask (une par version UE × plateforme) et les met en file dans BuildRunner.
     *
     * EN: Rejects a job with no target ("No target configured"), registers JobProgress{total,total,true}, then
     *     copies every job field into each task. The nested loops define the deterministic task order.
     * FR: Rejette un job sans cible ("No target configured"), enregistre JobProgress{total,total,true}, puis copie
     *     chaque champ du job dans chaque tâche. Les boucles imbriquées définissent l'ordre déterministe des tâches.
     *
     * @param job EN: Job to expand; does nothing when null. / FR: Job à décomposer ; ne fait rien s'il est nul.
     */
    void enqueueJob(BuildJob *job);
    /**
     * @brief EN: Appends one formatted line to the per-job log file (or global.log when no job id is given).
     *        FR: Ajoute une ligne formatée au fichier de log du job (ou global.log sans id de job).
     *
     * EN: The file name is derived from the job name, sanitized to [A-Za-z0-9._-], truncated to 40 characters and
     *     suffixed with the first 8 characters of the UUID. Lines are timestamped and the severity is truncated
     *     to 8 characters. Any IO failure is silently ignored: logging must never break a build.
     * FR: Le nom de fichier dérive du nom du job, nettoyé en [A-Za-z0-9._-], tronqué à 40 caractères et suffixé
     *     par les 8 premiers caractères de l'UUID. Les lignes sont horodatées et la sévérité est tronquée à
     *     8 caractères. Tout échec d'E/S est ignoré silencieusement : le log ne doit jamais casser un build.
     *
     * @param jobId EN: Job UUID, or empty for the global log. / FR: UUID du job, ou vide pour le log global.
     * @param level EN: Severity label. / FR: Libellé de sévérité.
     * @param message EN: Message text to append. / FR: Texte du message à ajouter.
     */
    void writeLogLine(const QString &jobId, const QString &level, const QString &message);
    /**
     * @brief EN: Re-emits elapsedTextChanged() so QML refreshes the formatted duration.
     *        FR: Réémet elapsedTextChanged() pour que QML rafraîchisse la durée formatée.
     */
    void updateElapsedText();
    /**
     * @brief EN: Validates and normalizes the user-supplied job fields shared by addJob(), updateJob(), startQueue() and buildNow().
     *        FR: Valide et normalise les champs de job fournis par l'utilisateur, communs à addJob(), updateJob(), startQueue() et buildNow().
     *
     * EN: Checks the plugin path (non-empty, shell-safe, existing file, .uplugin extension), resolves the output
     *     folder (argument, then SettingsManager default), checks shell safety, makes it absolute, creates it and
     *     verifies that at least one UE version and one platform are selected and safe. The normalized output
     *     folder is returned through normalizedDistPath when provided.
     * FR: Vérifie le chemin du plugin (non vide, sûr pour le shell, fichier existant, extension .uplugin), résout
     *     le dossier de sortie (argument, puis défaut de SettingsManager), vérifie son innocuité, le rend absolu,
     *     le crée et s'assure qu'au moins une version UE et une plateforme sont sélectionnées et sûres. Le dossier
     *     de sortie normalisé est retourné via normalizedDistPath s'il est fourni.
     *
     * @param pluginPath EN: Raw .uplugin path. / FR: Chemin .uplugin brut.
     * @param distPath EN: Raw output folder, possibly empty. / FR: Dossier de sortie brut, éventuellement vide.
     * @param ueVersions EN: Selected UE versions. / FR: Versions UE sélectionnées.
     * @param platforms EN: Selected platforms. / FR: Plateformes sélectionnées.
     * @param error EN: Optional out-parameter receiving the first validation error. / FR: Paramètre de sortie optionnel recevant la première erreur de validation.
     * @param normalizedDistPath EN: Optional out-parameter receiving the cleaned, absolute and created output folder. / FR: Paramètre de sortie optionnel recevant le dossier de sortie nettoyé, absolu et créé.
     * @return EN: true when every input is valid and the output folder exists. / FR: true quand toutes les entrées sont valides et que le dossier de sortie existe.
     */
    bool validateJobInput(const QString &pluginPath,
                          const QString &distPath,
                          const QStringList &ueVersions,
                          const QStringList &platforms,
                          QString *error,
                          QString *normalizedDistPath = nullptr) const;
    /**
     * @brief EN: Maps a priority label to a sort rank used by startQueue().
     *        FR: Associe un libellé de priorité à un rang de tri utilisé par startQueue().
     *
     * EN: "Urgent" → 2, "High" → 1, anything else (including "Normal"/"Low"/empty) → 0. Higher ranks start first.
     * FR: "Urgent" → 2, "High" → 1, tout le reste (y compris "Normal"/"Low"/vide) → 0. Les rangs élevés démarrent d'abord.
     *
     * @param priority EN: Priority label stored on the job. / FR: Libellé de priorité stocké sur le job.
     * @return EN: 0, 1 or 2. / FR: 0, 1 ou 2.
     */
    static int priorityRank(const QString &priority);

    /**
     * @brief EN: Counts model rows whose job has the given status.
     *        FR: Compte les lignes du modèle dont le job possède le statut donné.
     *
     * EN: Defensive against a null model. Used by every countXxx() property getter, so each call walks the full
     *     model; the lists are small (user-defined build jobs).
     * FR: Protégé contre un modèle nul. Utilisé par chaque getter de propriété countXxx(), donc chaque appel
     *     parcourt tout le modèle ; les listes sont petites (jobs définis par l'utilisateur).
     *
     * @param status EN: Status string to match, typically a JobStatus constant. / FR: Chaîne de statut à comparer, typiquement une constante JobStatus.
     * @return EN: Number of matching jobs, or 0 when the model is null. / FR: Nombre de jobs correspondants, ou 0 quand le modèle est nul.
     */
    int countByStatus(const QString &status) const
    {
        if (!m_model)
            return 0;
        // EN: Linear scan of the model; jobs without a valid pointer are skipped.
        // FR: Parcours linéaire du modèle ; les jobs sans pointeur valide sont ignorés.
        int n = 0;
        for (int i = 0; i < m_model->rowCount(); ++i) {
            const BuildJob *job = m_model->jobAt(i);
            if (job && job->status() == status)
                ++n;
        }
        return n;
    }
};

#endif // BUILDQUEUE_H
