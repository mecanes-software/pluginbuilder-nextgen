#ifndef BUILDRUNNER_H
#define BUILDRUNNER_H

#include <QObject>
#include <QProcess>
#include <QQueue>
#include <QSet>
#include <QStringList>
#include <QTimer>

class SettingsManager;
class ZipHelper;

/**
 * @file buildrunner.h
 * @brief EN: Declares BuildRunner, the QProcess-based UnrealBuildTool worker that turns queued BuildTask entries into UBT invocations.
 *        FR: Déclare BuildRunner, l'exécuteur UnrealBuildTool basé sur QProcess qui transforme les BuildTask en file en invocations UBT.
 */

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildRunner — Runs UBT and reads its output
 *  FR: BuildRunner — Lance UBT et lit sa sortie
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: UBT = UnrealBuildTool, Unreal Engine's build tool.
 *      BuildRunner calls it through QProcess (Qt's equivalent of system()).
 *
 *  EN: ONE JOB = SEVERAL TASKS:
 *      A job "EOSAuth" on UE 5.3 + UE 5.4 + Win64 + Linux produces 4 tasks:
 *        - EOSAuth / 5.3 / Win64
 *        - EOSAuth / 5.3 / Linux
 *        - EOSAuth / 5.4 / Win64
 *        - EOSAuth / 5.4 / Linux
 *      Each one is a BuildTask placed in the m_queue queue.
 *      BuildRunner processes them one by one (or in parallel when configured).
 *
 *  EN: GENERATED UBT COMMAND (example):
 *      RunUBT.bat BuildPlugin
 *        -Plugin=C:/Projects/EOSAuth/EOSAuth.uplugin
 *        -Package=C:/Builds/Output/EOSAuth_5.3_Win64_<jobId>
 *        -TargetPlatforms=Win64
 *        -Configuration=Shipping   (Production) or Development (Debug)
 *
 *  EN: READING THE OUTPUT:
 *      UBT writes lines such as:
 *        "[1/42] Compiling Module.EOSAuth.cpp..."
 *        "Warning: Missing dependency..."
 *        "BUILD SUCCESSFUL"
 *      BuildRunner parses these lines to extract a progress percentage
 *      and a level (INFO/WARN/ERROR/SUCCESS) sent to the LogModel.
 *
 *  EN: WHO USES IT:
 *      - BuildQueue: instantiates it and connects its signals
 *      - Nobody else: BuildRunner is internal to BuildQueue
 *
 *  FR: UBT = UnrealBuildTool, le compilateur d'Unreal Engine.
 *      BuildRunner l'appelle via QProcess (l'équivalent Qt de system()).
 *
 *  FR: UN JOB = PLUSIEURS TÂCHES :
 *      Un job "EOSAuth" sur UE 5.3 + UE 5.4 + Win64 + Linux génère 4 tâches :
 *        - EOSAuth / 5.3 / Win64
 *        - EOSAuth / 5.3 / Linux
 *        - EOSAuth / 5.4 / Win64
 *        - EOSAuth / 5.4 / Linux
 *      Chacune est une BuildTask mise dans la file m_queue.
 *      BuildRunner les traite une par une (ou en parallèle si configuré).
 *
 *  FR: COMMANDE UBT GÉNÉRÉE (exemple) :
 *      RunUBT.bat BuildPlugin
 *        -Plugin=C:/Projects/EOSAuth/EOSAuth.uplugin
 *        -Package=C:/Builds/Output/EOSAuth_5.3_Win64_<jobId>
 *        -TargetPlatforms=Win64
 *        -Configuration=Shipping   (Production) ou Development (Debug)
 *
 *  FR: LECTURE DE LA SORTIE :
 *      UBT écrit des lignes comme :
 *        "[1/42] Compiling Module.EOSAuth.cpp..."
 *        "Warning: Missing dependency..."
 *        "BUILD SUCCESSFUL"
 *      BuildRunner parse ces lignes pour en extraire un % de progression
 *      et un niveau (INFO/WARN/ERROR/SUCCESS) envoyés au LogModel.
 *
 *  FR: QUI L'UTILISE :
 *      - BuildQueue : l'instancie et connecte ses signaux
 *      - Personne d'autre : BuildRunner est interne à BuildQueue
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @brief EN: Sequentially runs atomic UBT builds (one plugin × one UE version × one platform), streams their output and reports progress, completion and failure to BuildQueue.
 *        FR: Exécute séquentiellement des builds UBT atomiques (un plugin × une version UE × une plateforme), diffuse leur sortie et remonte progression, fin et échec à BuildQueue.
 *
 * EN: BuildRunner owns one QProcess dedicated to UnrealBuildTool. Tasks arrive through enqueue(), wait in
 *     m_queue (FIFO) and are started one at a time by startNext(). For every task the runner validates the
 *     command-line values, optionally validates the .uplugin JSON, resolves RunUBT.bat, creates the output
 *     directories, launches UBT with merged stdout/stderr, parses progress and log levels, enforces a
 *     two-hour timeout, optionally creates a ZIP archive and finally emits taskFinished() exactly once
 *     before chaining the next task or emitting allFinished().
 * FR: BuildRunner possède un unique QProcess dédié à UnrealBuildTool. Les tâches arrivent via enqueue(),
 *     attendent dans m_queue (FIFO) et sont démarrées une par une par startNext(). Pour chaque tâche,
 *     l'exécuteur valide les valeurs de ligne de commande, valide éventuellement le JSON .uplugin, résout
 *     RunUBT.bat, crée les dossiers de sortie, lance UBT avec stdout/stderr fusionnés, analyse la
 *     progression et les niveaux de log, applique un timeout de deux heures, crée éventuellement une
 *     archive ZIP et émet enfin taskFinished() exactement une fois avant d'enchaîner la tâche suivante
 *     ou d'émettre allFinished().
 *
 * EN: Error handling: QProcess emits finished() after a crash but not after FailedToStart, so
 *     onProcessError() only concludes that specific case while onProcessExit() handles the rest.
 *     completeTask() is guarded by m_taskActive so late, duplicated or cross-task signals are ignored.
 * FR: Gestion d'erreur : QProcess émet finished() après un crash mais pas après FailedToStart ;
 *     onProcessError() ne conclut donc que ce cas précis et onProcessExit() traite le reste.
 *     completeTask() est protégé par m_taskActive afin d'ignorer les signaux tardifs, dupliqués ou
 *     appartenant à une autre tâche.
 *
 * EN: The class is internal to BuildQueue, which instantiates it, connects its signals and owns its lifetime.
 * FR: La classe est interne à BuildQueue, qui l'instancie, connecte ses signaux et gère sa durée de vie.
 *
 * @note EN: No Q_PROPERTY is exposed here; everything reaches QML through BuildQueue. / FR: Aucune Q_PROPERTY n'est exposée ici ; tout passe par BuildQueue pour atteindre QML.
 */
class BuildRunner : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief EN: Creates the runner with its QProcess, timeout timer and ZIP helper, and connects all internal signals.
     *        FR: Crée l'exécuteur avec son QProcess, son timer de timeout et son helper ZIP, puis connecte tous les signaux internes.
     *
     * EN: Output channels are merged so UBT errors are never lost and chronological order is preserved; stdin
     *     is redirected to the null device so UBT can never block waiting for console input. The single-shot
     *     timeout timer is armed per task and enforces kBuildTimeoutMs.
     * FR: Les canaux de sortie sont fusionnés pour ne jamais perdre les erreurs UBT et conserver l'ordre
     *     chronologique ; stdin est redirigé vers le périphérique nul afin qu'UBT ne bloque jamais en attente
     *     d'une saisie console. Le timer de timeout à un seul tir est armé par tâche et applique kBuildTimeoutMs.
     *
     * @param settings EN: Configuration source providing the per-version RunUBT.bat path; may be null but then every build fails at the UBT-path check. / FR: Source de configuration fournissant le chemin RunUBT.bat par version ; peut être nul mais chaque build échouera alors au contrôle du chemin UBT.
     * @param parent EN: Standard QObject parent, normally the owning BuildQueue. / FR: Parent QObject standard, normalement le BuildQueue propriétaire.
     */
    explicit BuildRunner(SettingsManager *settings, QObject *parent = nullptr);

    /*
     * EN: BuildTask: one atomic task = 1 plugin × 1 UE version × 1 platform.
     *     BuildQueue creates as many BuildTask objects as needed from a BuildJob
     *     and enqueues them via enqueue().
     * FR: BuildTask : une tâche atomique = 1 plugin × 1 version UE × 1 platform.
     *     BuildQueue crée autant de BuildTask que nécessaire depuis un BuildJob
     *     et les enfile via enqueue().
     */
    /**
     * @brief EN: One atomic unit of work: one plugin built for one UE version on one target platform.
     *        FR: Une unité de travail atomique : un plugin compilé pour une version UE et une plateforme cible.
     *
     * EN: A BuildJob with N UE versions and M platforms is expanded by BuildQueue into N×M BuildTask objects,
     *     each carrying the job identifier plus the shared plugin, output folder and options. Tasks are the
     *     granularity at which BuildRunner schedules, reports and aggregates results.
     * FR: Un BuildJob à N versions UE et M plateformes est décomposé par BuildQueue en N×M BuildTask, chacune
     *     portant l'identifiant du job ainsi que le plugin, le dossier de sortie et les options partagés.
     *     La tâche est la granularité selon laquelle BuildRunner planifie, rapporte et agrège les résultats.
     */
    struct BuildTask {
        /**
         * @brief EN: UUID of the parent BuildJob, copied into every signal so BuildQueue can aggregate tasks per job.
         *        FR: UUID du BuildJob parent, recopié dans chaque signal afin que BuildQueue puisse agréger les tâches par job.
         */
        QString jobId;          /* EN: UUID of the parent BuildJob (for signals). / FR: UUID du BuildJob parent (pour les signaux). */
        /**
         * @brief EN: Absolute path to the .uplugin file, sent as -Plugin= and used to derive the package name and UBT working directory.
         *        FR: Chemin absolu du fichier .uplugin, envoyé via -Plugin= et utilisé pour dériver le nom du package et le dossier de travail d'UBT.
         */
        QString pluginPath;     /* EN: Path to the .uplugin. / FR: Chemin vers le .uplugin. */
        /**
         * @brief EN: Root folder receiving the build artefacts; packageDirFor() appends a unique per-task subfolder.
         *        FR: Dossier racine recevant les artefacts ; packageDirFor() ajoute un sous-dossier unique par tâche.
         */
        QString distPath;       /* EN: Destination folder for artefacts. / FR: Dossier de destination des artefacts. */
        /**
         * @brief EN: UE version such as "5.3" or "5.4"; selects RunUBT.bat and participates in the package folder name.
         *        FR: Version UE telle que "5.3" ou "5.4" ; sélectionne RunUBT.bat et participe au nom du dossier de package.
         */
        QString ueVersion;      /* EN: Examples: "5.3", "5.4"... / FR: Exemples : "5.3", "5.4"... */
        /**
         * @brief EN: UBT target platform such as "Win64", "Linux" or "Mac", passed as -TargetPlatforms=.
         *        FR: Plateforme cible UBT telle que "Win64", "Linux" ou "Mac", transmise via -TargetPlatforms=.
         */
        QString platform;       /* EN: Examples: "Win64", "Linux", "Mac"... / FR: Exemples : "Win64", "Linux", "Mac"... */
        /**
         * @brief EN: Build profile: "Production" maps to -Configuration=Shipping, "Debug" maps to Development; anything else is rejected.
         *        FR: Profil de build : "Production" correspond à -Configuration=Shipping, "Debug" à Development ; toute autre valeur est rejetée.
         */
        QString buildProfile;   /* EN: "Production" maps to -Configuration=Shipping. / FR: "Production" → -Configuration=Shipping. */
        // EN: "Debug" maps to -Configuration=Development.
        // FR: "Debug"      → -Configuration=Development.
        /**
         * @brief EN: Reserved Fab flag, currently not implemented by the runner; BuildJob may nevertheless force related options.
         *        FR: Indicateur Fab réservé, actuellement non implémenté par l'exécuteur ; BuildJob peut néanmoins forcer les options associées.
         */
        bool    optFAB         { false }; /* EN: Reserved (not implemented). / FR: Réservé (non implémenté). */
        /**
         * @brief EN: When true, a .zip archive of the package folder is created after a successful build.
         *        FR: Si vrai, une archive .zip du dossier de package est créée après un build réussi.
         */
        bool    optZIP         { true };  /* EN: Creates an archive after the build. / FR: Crée une archive après le build. */
        /**
         * @brief EN: When true, removes <plugin>/Intermediate after a successful build and before zipping.
         *        FR: Si vrai, supprime <plugin>/Intermediate après un build réussi et avant la création du ZIP.
         */
        bool    optCleanInter  { true };  /* EN: Removes <plugin>/Intermediate. / FR: Supprime <plugin>/Intermediate. */
        /**
         * @brief EN: When true, removes <plugin>/Binaries after a successful build and before zipping.
         *        FR: Si vrai, supprime <plugin>/Binaries après un build réussi et avant la création du ZIP.
         */
        bool    optCleanBin    { false }; /* EN: Removes <plugin>/Binaries. / FR: Supprime <plugin>/Binaries. */
        /**
         * @brief EN: When true, parses the .uplugin JSON and checks FileVersion before starting UBT.
         *        FR: Si vrai, analyse le JSON .uplugin et vérifie FileVersion avant de démarrer UBT.
         */
        bool    optValidation  { true };  /* EN: Validates the .uplugin before the build. / FR: Valide le .uplugin avant le build. */
    };

    /*
     * EN: enqueue: adds a task to the queue. If no build is running, it starts immediately;
     *     otherwise the task waits for its turn in m_queue (FIFO).
     * FR: enqueue : ajoute une tâche à la file. Si aucun build n'est en cours, démarre immédiatement.
     *     Sinon, la tâche attend son tour dans m_queue (FIFO).
     */
    /**
     * @brief EN: Appends a task to the FIFO queue and starts it immediately when the runner is idle and not paused.
     *        FR: Ajoute une tâche à la file FIFO et la démarre immédiatement si l'exécuteur est inactif et non en pause.
     *
     * EN: The task is copied into m_queue; BuildRunner preserves strict enqueue order. A start is attempted only
     *     when no QProcess is running, no task is active and the runner is not paused; otherwise the task waits
     *     until completion of the previous task calls startNext().
     * FR: La tâche est copiée dans m_queue ; BuildRunner conserve strictement l'ordre d'insertion. Un démarrage
     *     n'est tenté que si aucun QProcess ne tourne, aucune tâche n'est active et l'exécuteur n'est pas en pause ;
     *     sinon la tâche attend que la fin de la tâche précédente appelle startNext().
     *
     * @param task EN: Fully populated atomic task (job id, plugin, output folder, UE version, platform, profile and options). / FR: Tâche atomique complètement renseignée (id de job, plugin, dossier de sortie, version UE, plateforme, profil et options).
     */
    void enqueue(const BuildTask &task);

    /*
     * EN: cancel: cancels all tasks of a given jobId. If the task is running, kills the process
     *     tree (taskkill /T on Windows) then lets finished() conclude. If it is waiting, simply
     *     removes it from m_queue.
     * FR: cancel : annule toutes les tâches d'un jobId donné. Si la tâche est en cours, tue l'arbre
     *     de processus (taskkill /T sous Windows) puis laisse finished() conclure. Si elle est en
     *     attente, la retire simplement de m_queue.
     */
    /**
     * @brief EN: Cancels every pending task of one job and stops the current task when it belongs to that job.
     *        FR: Annule toutes les tâches en attente d'un job et stoppe la tâche courante lorsqu'elle appartient à ce job.
     *
     * EN: Pending entries are filtered out of m_queue. When the active task matches, a running ZIP export is
     *     cancelled immediately; otherwise the whole process tree is killed and a five-second watchdog calls
     *     completeTask(false) if QProcess has not reported its exit yet. Late finished()/errorOccurred signals
     *     are absorbed by the m_taskActive guard of completeTask(). allFinished() is emitted when nothing remains.
     * FR: Les entrées en attente sont filtrées de m_queue. Si la tâche active correspond, un export ZIP en cours
     *     est annulé immédiatement ; sinon l'arbre de processus complet est tué et un chien de garde de cinq
     *     secondes appelle completeTask(false) si QProcess n'a pas encore signalé sa fin. Les signaux tardifs
     *     finished()/errorOccurred sont absorbés par la garde m_taskActive de completeTask(). allFinished() est
     *     émis quand plus rien ne reste.
     *
     * @param jobId EN: UUID of the job whose queued tasks must be dropped and whose running task must be stopped. / FR: UUID du job dont les tâches en file doivent être retirées et dont la tâche en cours doit être stoppée.
     */
    void cancel (const QString &jobId);

    /*
     * EN: cancelAll: empties the whole queue and stops the running process.
     *     Called by BuildQueue::pauseQueue() or clearAll().
     * FR: cancelAll : vide toute la file et stoppe le process en cours.
     *     Appelé par BuildQueue::pauseQueue() ou clearAll().
     */
    /**
     * @brief EN: Empties the queue and stops the active task, whether it is currently building or exporting a ZIP.
     *        FR: Vide la file et stoppe la tâche active, qu'elle soit en compilation ou en export ZIP.
     *
     * EN: Queue-control entry point used by BuildQueue for clearAll() and cancelRunning(). It applies the same
     *     kill-then-watchdog strategy as cancel(), and emits allFinished() when no task remains active.
     * FR: Point d'entrée de contrôle utilisé par BuildQueue pour clearAll() et cancelRunning(). Il applique la
     *     même stratégie kill puis chien de garde que cancel(), et émet allFinished() quand aucune tâche ne
     *     reste active.
     */
    void cancelAll();

    /**
     * @brief EN: Returns true while the underlying QProcess is alive, i.e. Starting or Running.
     *        FR: Retourne vrai tant que le QProcess sous-jacent est actif, c'est-à-dire en démarrage ou en exécution.
     *
     * @return EN: true when a UBT process currently exists and has not reached NotRunning. / FR: true lorsqu'un processus UBT existe et n'a pas atteint NotRunning.
     */
    // EN: true when a QProcess is currently running.
    // FR: true si un QProcess est actuellement en train de tourner.
    bool isRunning() const { return m_process && m_process->state() != QProcess::NotRunning; }
    /**
     * @brief EN: Returns true when at least one BuildTask is still waiting in the FIFO queue.
     *        FR: Retourne vrai lorsqu'au moins une BuildTask attend encore dans la file FIFO.
     *
     * @return EN: true if m_queue is not empty (the active task excluded). / FR: true si m_queue n'est pas vide (tâche active exclue).
     */
    bool hasPendingTasks() const { return !m_queue.isEmpty(); }
    /**
     * @brief EN: Returns true between taskStarted() and taskFinished(), including validation, build, timeout and ZIP phases.
     *        FR: Retourne vrai entre taskStarted() et taskFinished(), y compris les phases de validation, build, timeout et ZIP.
     *
     * @return EN: Value of m_taskActive, the re-entrancy guard for task completion. / FR: Valeur de m_taskActive, la garde de ré-entrance pour la conclusion d'une tâche.
     */
    bool isTaskActive() const { return m_taskActive; }
    /**
     * @brief EN: Returns true when the runner has been asked to stop dequeuing new tasks.
     *        FR: Retourne vrai lorsque l'exécuteur a reçu l'ordre de ne plus dépiler de nouvelles tâches.
     *
     * @return EN: Value of the pause flag; the running process is not interrupted. / FR: Valeur de l'indicateur de pause ; le processus en cours n'est pas interrompu.
     */
    bool isPaused() const { return m_paused; }
    /**
     * @brief EN: Returns the job id stored in the current task slot, or an empty string when no task has been dequeued since the last completion.
     *        FR: Retourne l'id du job stocké dans l'emplacement de tâche courant, ou une chaîne vide si aucune tâche n'a été dépilée depuis la dernière conclusion.
     *
     * EN: m_current is reset by completeTask(), so the value is fully reliable only while isTaskActive() is true;
     *     a pre-flight rejection leaves the dequeued task visible until the queued startNext() consumes it.
     * FR: m_current est réinitialisée par completeTask(), la valeur n'est donc pleinement fiable que si
     *     isTaskActive() est vrai ; un rejet avant démarrage laisse la tâche dépilée visible jusqu'à ce que le
     *     startNext() en file la consomme.
     *
     * @return EN: The UUID stored in m_current.jobId. / FR: L'UUID stocké dans m_current.jobId.
     */
    QString currentJobId() const { return m_current.jobId; }

    // EN: Pauses / resumes the start of subsequent tasks.
    // FR: Met en pause / reprend le démarrage des tâches suivantes.
    /**
     * @brief EN: Pauses or resumes the launch of subsequent tasks without interrupting the one already running.
     *        FR: Met en pause ou reprend le lancement des tâches suivantes sans interrompre celle déjà en cours.
     *
     * EN: A pause only blocks startNext(); the active QProcess keeps running, and completeTask() will not chain
     *     the next task while m_paused is true. Resuming starts the next queued task immediately when the runner
     *     is otherwise idle.
     * FR: La pause bloque uniquement startNext() ; le QProcess actif continue, et completeTask() n'enchaîne pas
     *     la tâche suivante tant que m_paused est vrai. La reprise démarre immédiatement la tâche suivante si
     *     l'exécuteur est par ailleurs inactif.
     *
     * @param paused EN: true to stop dequeuing new tasks, false to resume immediately. / FR: true pour arrêter le dépilage de nouvelles tâches, false pour reprendre immédiatement.
     */
    void setPaused(bool paused);

    /*
     * EN: Validation and argument construction are exposed for tests (tst_core.cpp) and for
     *     callers that want to pre-validate a job.
     * FR: Validation et construction des arguments sont exposées pour les tests
     *     (tst_core.cpp) et pour les appelants qui veulent pré-valider un job.
     */
    /**
     * @brief EN: Returns true when a platform name matches the strict UBT identifier pattern and contains no shell metacharacter.
     *        FR: Retourne vrai quand un nom de plateforme respecte le motif d'identifiant UBT strict et ne contient aucun métacaractère de shell.
     *
     * EN: The value must start with a letter, contain only letters, digits or underscores and be at most 32
     *     characters; it must also pass isSafeCommandValue(). This prevents command injection through
     *     -TargetPlatforms= even though the process is started without a shell.
     * FR: La valeur doit commencer par une lettre, ne contenir que lettres, chiffres ou underscores et faire au
     *     plus 32 caractères ; elle doit aussi passer isSafeCommandValue(). Cela empêche toute injection via
     *     -TargetPlatforms= même si le processus est lancé sans shell.
     *
     * @param platform EN: Candidate platform such as "Win64" or "Linux". / FR: Plateforme candidate telle que "Win64" ou "Linux".
     * @return EN: true if the platform is safe to place on the UBT command line. / FR: true si la plateforme peut être placée sans risque sur la ligne de commande UBT.
     */
    static bool isSafePlatform(const QString &platform);
    /**
     * @brief EN: Returns true when a version looks like a two-component UE version such as "5.3" or "5.4".
     *        FR: Retourne vrai quand une version ressemble à une version UE à deux composants telle que "5.3" ou "5.4".
     *
     * EN: The pattern accepts one or two digits on each side of a single dot. It protects both the
     *     SettingsManager lookup and the package folder name constructed from the version.
     * FR: Le motif accepte un ou deux chiffres de chaque côté d'un point unique. Il protège à la fois la
     *     recherche dans SettingsManager et le nom du dossier de package construit à partir de la version.
     *
     * @param version EN: Candidate version string. / FR: Chaîne de version candidate.
     * @return EN: true if the version matches ^\d{1,2}\.\d{1,2}$. / FR: true si la version correspond à ^\d{1,2}\.\d{1,2}$.
     */
    static bool isSafeVersion(const QString &version);
    /**
     * @brief EN: Returns true when a value is non-empty, reasonably short and free of cmd.exe/CRT metacharacters.
     *        FR: Retourne vrai quand une valeur est non vide, de longueur raisonnable et exempte de métacaractères cmd.exe/CRT.
     *
     * EN: Rejects & | < > ^ % ! " and CR/LF, plus values longer than 4096 characters. Used for plugin and
     *     output paths before they are concatenated into UBT arguments.
     * FR: Rejette & | < > ^ % ! " et les retours chariot/saut de ligne, ainsi que les valeurs de plus de
     *     4096 caractères. Utilisé pour les chemins de plugin et de sortie avant leur concaténation dans les
     *     arguments UBT.
     *
     * @param value EN: Raw string that will be embedded in a command-line argument. / FR: Chaîne brute qui sera intégrée à un argument de ligne de commande.
     * @return EN: true if the value contains no forbidden character. / FR: true si la valeur ne contient aucun caractère interdit.
     */
    static bool isSafeCommandValue(const QString &value);
    /**
     * @brief EN: Builds the complete UBT argument list for one task.
     *        FR: Construit la liste complète d'arguments UBT pour une tâche.
     *
     * EN: Produces BuildPlugin, -Plugin=<path>, -Package=<unique package dir>, -TargetPlatforms=<platform>
     *     and -Configuration=<Shipping|Development>. "Debug" maps to Development, every other profile to
     *     Shipping (validateTask() restricts profiles to those two values).
     * FR: Produit BuildPlugin, -Plugin=<chemin>, -Package=<dossier de package unique>,
     *     -TargetPlatforms=<plateforme> et -Configuration=<Shipping|Development>. "Debug" correspond à
     *     Development, tout autre profil à Shipping (validateTask() limite les profils à ces deux valeurs).
     *
     * @param task EN: Task whose paths, version, platform and profile are used. / FR: Tâche dont les chemins, la version, la plateforme et le profil sont utilisés.
     * @return EN: Ordered argument list ready for QProcess::setArguments(). / FR: Liste ordonnée d'arguments prête pour QProcess::setArguments().
     */
    static QStringList buildUBTArgs(const BuildTask &task);
    /**
     * @brief EN: Validates every field of a task before any process is started.
     *        FR: Valide chaque champ d'une tâche avant tout démarrage de processus.
     *
     * EN: Checks the job id, UE version, platform, build profile, command-line safety of both paths, the
     *     existence of the .uplugin file, its extension and the non-empty output directory. On failure the
     *     first problem is written to *error (when provided) and false is returned.
     * FR: Vérifie l'id de job, la version UE, la plateforme, le profil de build, l'innocuité des deux chemins
     *     pour la ligne de commande, l'existence du fichier .uplugin, son extension et la non-vacuité du
     *     dossier de sortie. En cas d'échec, le premier problème est écrit dans *error (si fourni) et false
     *     est retourné.
     *
     * @param task EN: Task to validate. / FR: Tâche à valider.
     * @param error EN: Optional out-parameter receiving a human-readable reason. / FR: Paramètre de sortie optionnel recevant une raison lisible.
     * @return EN: true when the task can safely be turned into a UBT invocation. / FR: true quand la tâche peut être transformée sans risque en invocation UBT.
     */
    static bool validateTask(const BuildTask &task, QString *error = nullptr);

signals:
    /*
     * EN: progressChanged: emitted for each parsed line that indicates progress.
     *     percent: 0–100, computed from "[X/Y]" in the UBT output.
     *     BuildQueue receives it and calls job->setProgress(percent).
     * FR: progressChanged : émis à chaque ligne parsée qui indique une progression.
     *     percent : 0–100, calculé depuis "[X/Y]" dans la sortie UBT.
     *     BuildQueue le reçoit et appelle job->setProgress(percent).
     */
    /**
     * @brief EN: Reports parsed build progress for the task's parent job.
     *        FR: Rapporte la progression de build analysée pour le job parent de la tâche.
     *
     * EN: Emitted only when a line contains a valid "[X/Y]" counter; percent is clamped to 0–100 by parseProgress().
     * FR: Émis uniquement quand une ligne contient un compteur "[X/Y]" valide ; percent est borné à 0–100 par parseProgress().
     *
     * @param jobId EN: UUID of the job owning the running task. / FR: UUID du job propriétaire de la tâche en cours.
     * @param percent EN: Clamped progress percentage. / FR: Pourcentage de progression borné.
     */
    void progressChanged (const QString &jobId, int percent);

    /*
     * EN: logLine: emitted for every UBT output line.
     *     level: "INFO", "WARN", "ERROR", "SUCCESS" (deduced from the content).
     *     message: the cleaned raw line.
     *     BuildQueue receives it and calls logModel->appendLine().
     * FR: logLine : émis pour chaque ligne de sortie UBT.
     *     level : "INFO", "WARN", "ERROR", "SUCCESS" (déduit du contenu).
     *     message : la ligne brute nettoyée.
     *     BuildQueue le reçoit et appelle logModel->appendLine().
     */
    /**
     * @brief EN: Emits one cleaned output line with its deduced severity.
     *        FR: Émet une ligne de sortie nettoyée avec sa sévérité déduite.
     *
     * EN: Lines are trimmed, capped at kMaxLogLineLength and classified by parseLevel(). BuildQueue forwards
     *     them to LogModel and appends them to the per-job log file.
     * FR: Les lignes sont rognées, limitées à kMaxLogLineLength et classées par parseLevel(). BuildQueue les
     *     transmet à LogModel et les ajoute au fichier de log par job.
     *
     * @param jobId EN: UUID of the job owning the running task. / FR: UUID du job propriétaire de la tâche en cours.
     * @param level EN: "INFO", "WARN", "ERROR" or "SUCCESS". / FR: "INFO", "WARN", "ERROR" ou "SUCCESS".
     * @param message EN: The raw, trimmed UBT line (possibly truncated with an ellipsis). / FR: La ligne UBT brute et rognée (éventuellement tronquée avec une ellipse).
     */
    void logLine         (const QString &jobId, const QString &level, const QString &message);

    /*
     * EN: taskFinished: emitted when a QProcess finishes.
     *     success: true if exit code == 0 and there is no "Error" in the output.
     *     BuildQueue updates the job status ("done" or "failed") and triggers the next task in the queue.
     * FR: taskFinished : émis quand un QProcess se termine.
     *     success : true si exit code == 0 et pas d'"Error" dans la sortie.
     *     BuildQueue met à jour le status du job ("done" ou "failed")
     *     et déclenche la tâche suivante dans la file.
     */
    /**
     * @brief EN: Announces that one atomic task reached a final state; emitted exactly once per task.
     *        FR: Annonce qu'une tâche atomique a atteint un état final ; émis exactement une fois par tâche.
     *
     * EN: Fired for pre-flight rejections as well as real process completions. BuildQueue decrements the
     *     remaining counter of the job, aggregates success and decides whether the job is done or failed.
     *     Emission happens after the optional ZIP phase and before the next task is started.
     * FR: Émis aussi bien pour les rejets avant démarrage que pour les fins de processus réelles. BuildQueue
     *     décrémente le compteur restant du job, agrège le succès et décide si le job est terminé ou en échec.
     *     L'émission a lieu après la phase ZIP optionnelle et avant le démarrage de la tâche suivante.
     *
     * @param jobId EN: UUID of the job that owns the finished task. / FR: UUID du job propriétaire de la tâche terminée.
     * @param success EN: true only for a normal exit with code 0 and no error-classified output. / FR: true uniquement pour une sortie normale avec code 0 et aucune sortie classée en erreur.
     */
    void taskFinished    (const QString &jobId, bool success);

    // EN: taskStarted: emitted when a task actually starts.
    //     BuildQueue uses it to switch the job to "building" at the right moment.
    // FR: taskStarted : émis quand une tâche démarre réellement.
    //     BuildQueue s'en sert pour passer le job à "building" au bon moment.
    /**
     * @brief EN: Announces that a task passed pre-flight validation and its UBT process is about to start.
     *        FR: Annonce qu'une tâche a passé la validation préalable et que son processus UBT va démarrer.
     *
     * EN: Emitted once per task, after the output directories exist and just before QProcess::start().
     *     BuildQueue uses it to switch the job to Building, count active tasks and start the elapsed timer.
     * FR: Émis une fois par tâche, après création des dossiers de sortie et juste avant QProcess::start().
     *     BuildQueue s'en sert pour passer le job à Building, compter les tâches actives et démarrer le
     *     chronomètre écoulé.
     *
     * @param jobId EN: UUID of the job being built. / FR: UUID du job en cours de build.
     * @param ueVersion EN: UE version handled by this task. / FR: Version UE traitée par cette tâche.
     * @param platform EN: Target platform handled by this task. / FR: Plateforme cible traitée par cette tâche.
     */
    void taskStarted     (const QString &jobId,
                          const QString &ueVersion,
                          const QString &platform);

    // EN: allFinished: emitted when m_queue is empty AND no process is running.
    // FR: allFinished : émis quand m_queue est vide ET aucun process en cours.
    /**
     * @brief EN: Signals that the runner has no active task and no more queued tasks.
     *        FR: Signale que l'exécuteur n'a plus de tâche active ni de tâche en file.
     *
     * EN: Emitted by startNext()/completeTask()/cancel paths. BuildQueue reacts by recomputing its running
     *     state; it is not emitted while tasks remain queued during a pause.
     * FR: Émis par startNext()/completeTask()/les chemins d'annulation. BuildQueue réagit en recalculant son
     *     état d'exécution ; il n'est pas émis tant que des tâches restent en file pendant une pause.
     */
    void allFinished     ();

private slots:
    /*
     * EN: startNext: starts the next BuildTask from m_queue.
     *     Called by taskFinished (chaining) or directly by enqueue() when the queue was empty.
     * FR: startNext : démarre la prochaine BuildTask de m_queue.
     *     Appelé par taskFinished (enchaînement) ou directement par enqueue()
     *     si la file était vide.
     */
    /**
     * @brief EN: Dequeues and starts the next task, or emits allFinished() when the queue is empty.
     *        FR: Dépile et démarre la tâche suivante, ou émet allFinished() quand la file est vide.
     *
     * EN: Returns immediately when paused or when a process/task is still active. Pre-flight failures (invalid
     *     task, .uplugin validation, missing UBT, uncreatable output folder) emit logLine() + taskFinished(false)
     *     and re-invoke startNext() through a queued connection so BuildQueue can process the failure and the
     *     stack never grows with long invalid queues. The happy path creates both output directories, records
     *     the working directory (plugin folder), sets program/arguments, arms the timeout and starts QProcess.
     * FR: Retourne immédiatement en pause ou si un processus/une tâche est encore actif. Les échecs préalables
     *     (tâche invalide, validation .uplugin, UBT absent, dossier de sortie incréable) émettent
     *     logLine() + taskFinished(false) puis rappellent startNext() via une connexion en file afin que
     *     BuildQueue traite l'échec et que la pile ne grandisse pas sur de longues files invalides. Le chemin
     *     nominal crée les deux dossiers de sortie, fixe le dossier de travail (dossier du plugin), programme
     *     et arguments, arme le timeout et démarre QProcess.
     */
    void startNext     ();

    /*
     * EN: onReadyRead: triggered by QProcess when new lines are available on the UBT process
     *     stdout/stderr. Reads the lines, parses them, and emits logLine() + progressChanged().
     * FR: onReadyRead : déclenché par QProcess quand de nouvelles lignes
     *     sont disponibles sur stdout/stderr du process UBT.
     *     Lit les lignes, les parse, et émet logLine() + progressChanged().
     */
    /**
     * @brief EN: Reads available UBT output line by line, classifies each line and forwards progress and logs.
     *        FR: Lit la sortie UBT disponible ligne par ligne, classe chaque ligne et transmet progression et logs.
     *
     * EN: Only complete lines are consumed; blank lines are skipped and overlong lines are truncated. An ERROR
     *     line latches m_sawError so a zero exit code can still be treated as a failure. If UBT produces more
     *     than kMaxUnterminatedOutput bytes without a newline, the buffer is drained and logged as a warning.
     * FR: Seules les lignes complètes sont consommées ; les lignes vides sont ignorées et les lignes trop
     *     longues sont tronquées. Une ligne ERROR mémorise m_sawError afin qu'un code de sortie nul puisse
     *     malgré tout être traité comme un échec. Si UBT produit plus de kMaxUnterminatedOutput octets sans
     *     saut de ligne, le tampon est vidé et journalisé en avertissement.
     */
    void onReadyRead   ();

    /*
     * EN: onProcessExit: triggered when UBT finishes normally.
     *     exitCode == 0 → success, otherwise failure.
     *     Emits taskFinished() then calls startNext().
     * FR: onProcessExit : déclenché quand UBT se termine normalement.
     *     exitCode == 0 → succès, sinon échec.
     *     Émet taskFinished() puis appelle startNext().
     */
    /**
     * @brief EN: Concludes the active task when QProcess finishes, whether normally or through a crash.
     *        FR: Conclut la tâche active quand QProcess se termine, normalement ou par crash.
     *
     * EN: A task succeeds only with NormalExit, exit code 0 and no latched error line. The most precise reason
     *     is logged first, then finishCurrentTask() runs cleanup and the optional ZIP phase before
     *     taskFinished() is emitted. Late signals after cancellation are ignored via m_taskActive.
     * FR: Une tâche ne réussit qu'avec NormalExit, un code de sortie 0 et aucune ligne d'erreur mémorisée. La
     *     raison la plus précise est journalisée d'abord, puis finishCurrentTask() exécute le nettoyage et la
     *     phase ZIP optionnelle avant l'émission de taskFinished(). Les signaux tardifs après annulation sont
     *     ignorés via m_taskActive.
     *
     * @param exitCode EN: Process exit code (meaningful only for NormalExit). / FR: Code de sortie du processus (significatif seulement pour NormalExit).
     * @param status EN: NormalExit or CrashExit. / FR: NormalExit ou CrashExit.
     */
    void onProcessExit (int exitCode, QProcess::ExitStatus status);

    /*
     * EN: onProcessError: triggered when QProcess cannot start UBT (wrong path, insufficient
     *     rights, etc.). Emits taskFinished(false) with an error message in the log.
     * FR: onProcessError : déclenché si QProcess ne peut pas démarrer UBT
     *     (mauvais chemin, droits insuffisants, etc.).
     *     Émet taskFinished(false) avec un message d'erreur dans le log.
     */
    /**
     * @brief EN: Handles QProcess errors, concluding the task only for FailedToStart.
     *        FR: Traite les erreurs QProcess et ne conclut la tâche que pour FailedToStart.
     *
     * EN: After a crash Qt emits errorOccurred(Crashed) then finished(CrashExit), so concluding there would
     *     emit taskFinished() twice; those cases are left to onProcessExit(). FailedToStart is the only error
     *     that is never followed by finished(), hence completeTask(false) is called here.
     * FR: Après un crash, Qt émet errorOccurred(Crashed) puis finished(CrashExit) ; conclure ici émettrait
     *     taskFinished() deux fois, ces cas sont donc laissés à onProcessExit(). FailedToStart est la seule
     *     erreur jamais suivie de finished(), c'est pourquoi completeTask(false) est appelé ici.
     *
     * @param error EN: Error reported by QProcess. / FR: Erreur rapportée par QProcess.
     */
    void onProcessError(QProcess::ProcessError error);
    /**
     * @brief EN: Kills the build after kBuildTimeoutMs (two hours) and marks the task as failed.
     *        FR: Tue le build après kBuildTimeoutMs (deux heures) et marque la tâche comme échouée.
     *
     * EN: Logs the timeout, kills the whole process tree so cl.exe/link.exe children do not linger, and calls
     *     completeTask(false) immediately; the later finished() signal is ignored by the m_taskActive guard.
     * FR: Journalise le timeout, tue tout l'arbre de processus pour éviter que les enfants cl.exe/link.exe ne
     *     survivent, et appelle immédiatement completeTask(false) ; le signal finished() ultérieur est ignoré
     *     par la garde m_taskActive.
     */
    void onTimeout       ();
    /**
     * @brief EN: Completes the task after the asynchronous ZIP export succeeded or failed.
     *        FR: Conclut la tâche après la réussite ou l'échec de l'export ZIP asynchrone.
     *
     * @param jobId EN: Job that requested the archive; used to reject stale callbacks. / FR: Job ayant demandé l'archive ; sert à rejeter les callbacks obsolètes.
     * @param success EN: true when ZipHelper produced the archive. / FR: true quand ZipHelper a produit l'archive.
     * @param zipPath EN: Path of the created archive, for logging. / FR: Chemin de l'archive créée, pour le log.
     */
    void onZipFinished   (const QString &jobId, bool success, const QString &zipPath);
    /**
     * @brief EN: Completes the task as failed when ZipHelper reports an error.
     *        FR: Conclut la tâche en échec quand ZipHelper rapporte une erreur.
     *
     * EN: A failed archive makes the whole atomic task fail because the requested deliverable is incomplete.
     * FR: Une archive en échec fait échouer toute la tâche atomique car le livrable demandé est incomplet.
     *
     * @param jobId EN: Job that requested the archive. / FR: Job ayant demandé l'archive.
     * @param reason EN: Human-readable cause reported by ZipHelper. / FR: Cause lisible rapportée par ZipHelper.
     */
    void onZipError      (const QString &jobId, const QString &reason);

private:
    SettingsManager  *m_settings; ///< EN: Settings provider used to resolve the RunUBT.bat path per UE version; not owned. / FR: Fournisseur de configuration utilisé pour résoudre le chemin RunUBT.bat par version UE ; non possédé.
    /**
     * @brief EN: Single QProcess child of this object, reused for every task; its signals are wired once in the constructor.
     *        FR: Unique QProcess enfant de cet objet, réutilisé pour chaque tâche ; ses signaux sont connectés une fois dans le constructeur.
     */
    QProcess         *m_process  { nullptr }; /* EN: The active UBT process. / FR: Le process UBT actif. */
    /**
     * @brief EN: FIFO of tasks waiting for their turn; cancel() rebuilds it without the matching job's entries.
     *        FR: File FIFO des tâches en attente ; cancel() la reconstruit sans les entrées du job concerné.
     */
    QQueue<BuildTask> m_queue;                /* EN: Queue of pending tasks. / FR: File des tâches en attente. */
    /**
     * @brief EN: Copy of the task being processed; reset to a default BuildTask by completeTask().
     *        FR: Copie de la tâche en cours de traitement ; réinitialisée à une BuildTask par défaut par completeTask().
     */
    BuildTask         m_current;              /* EN: Task currently being executed. / FR: Tâche en cours d'exécution. */
    QTimer           *m_timeoutTimer { nullptr }; ///< EN: Single-shot timer enforcing kBuildTimeoutMs per task; stopped in completeTask(). / FR: Timer à un seul tir appliquant kBuildTimeoutMs par tâche ; arrêté dans completeTask().
    ZipHelper        *m_zipHelper    { nullptr }; ///< EN: Asynchronous ZIP helper; its zipFinished/zipError callbacks drive the post-build phase. / FR: Helper ZIP asynchrone ; ses callbacks zipFinished/zipError pilotent la phase post-build.

    bool m_taskActive     { false }; ///< EN: Re-entrancy guard: true from task activation until completeTask(), preventing duplicate taskFinished(). / FR: Garde de ré-entrance : vrai de l'activation d'une tâche jusqu'à completeTask(), évitant les taskFinished() en double.
    bool m_paused         { false }; ///< EN: When true, startNext() refuses to dequeue new tasks; the running process is unaffected. / FR: Si vrai, startNext() refuse de dépiler de nouvelles tâches ; le processus en cours n'est pas affecté.
    bool m_sawError       { false }; ///< EN: Latched when a parsed line is classified ERROR, so a zero exit code can still fail the task. / FR: Mémorisé quand une ligne analysée est classée ERROR, afin qu'un code de sortie nul puisse quand même faire échouer la tâche.
    bool m_zipStarted     { false }; ///< EN: Guards the optional ZIP phase against double starts and tells cancellation whether a ZIP is in flight. / FR: Protège la phase ZIP optionnelle contre les doubles démarrages et indique à l'annulation si un ZIP est en cours.

    /**
     * @brief EN: Concludes a finished UBT process: cleanup, optional ZIP, then completion.
     *        FR: Conclut un processus UBT terminé : nettoyage, ZIP optionnel, puis conclusion.
     *
     * EN: On success, postProcess() removes Intermediate/Binaries before any archive is created. When ZIP is
     *     requested, the package folder exists and ZipHelper is idle, the method starts the asynchronous
     *     export and returns; completion is deferred to onZipFinished()/onZipError(). Otherwise completeTask()
     *     is called immediately.
     * FR: En cas de succès, postProcess() supprime Intermediate/Binaries avant toute création d'archive. Si le
     *     ZIP est demandé, que le dossier de package existe et que ZipHelper est inactif, la méthode lance
     *     l'export asynchrone et retourne ; la conclusion est différée à onZipFinished()/onZipError(). Sinon
     *     completeTask() est appelé immédiatement.
     *
     * @param success EN: Result of the UBT process (exit status, code and error scan). / FR: Résultat du processus UBT (statut, code et analyse des erreurs).
     */
    void finishCurrentTask(bool success);
    /**
     * @brief EN: Emits taskFinished() exactly once, resets the task state and chains the next task or allFinished().
     *        FR: Émet taskFinished() exactement une fois, réinitialise l'état de la tâche et enchaîne la suivante ou allFinished().
     *
     * EN: Guarded by m_taskActive so timeouts, kills and late QProcess signals cannot double-complete a task.
     *     The timer is stopped, m_current is cleared and the next start is posted through a queued invocation to
     *     avoid deep recursion. If the queue is empty, allFinished() is emitted even while paused.
     * FR: Protégé par m_taskActive afin que les timeouts, kills et signaux QProcess tardifs ne puissent pas
     *     conclure deux fois une tâche. Le timer est arrêté, m_current est effacé et le démarrage suivant est
     *     posté via une invocation en file pour éviter une récursion profonde. Si la file est vide, allFinished()
     *     est émis même en pause.
     *
     * @param success EN: Aggregated success of the task (build and optional ZIP). / FR: Succès agrégé de la tâche (build et ZIP optionnel).
     */
    void completeTask(bool success);
    /**
     * @brief EN: Kills the UBT process and all of its children.
     *        FR: Tue le processus UBT et tous ses enfants.
     *
     * EN: No-op when no process is running. On Windows, taskkill /PID <pid> /T /F terminates the tree (UBT
     *     spawns cl.exe/link.exe) with a three-second wait; QProcess::kill() then acts as a fallback and covers
     *     non-Windows platforms.
     * FR: Sans effet si aucun processus ne tourne. Sous Windows, taskkill /PID <pid> /T /F termine l'arbre
     *     (UBT lance cl.exe/link.exe) avec une attente de trois secondes ; QProcess::kill() sert ensuite de
     *     repli et couvre les plateformes non Windows.
     */
    void killProcessTree();
    /**
     * @brief EN: Computes the unique package folder for a task: <pluginBase>_<version>_<platform>_<jobId[0..7]> under distPath.
     *        FR: Calcule le dossier de package unique d'une tâche : <basePlugin>_<version>_<plateforme>_<jobId[0..7]> sous distPath.
     *
     * EN: The short job UUID prevents two jobs that share the same plugin, version and platform (for example
     *     Production and Debug runs) from overwriting each other's artefacts.
     * FR: L'UUID court du job empêche deux jobs partageant le même plugin, la même version et la même
     *     plateforme (par exemple des exécutions Production et Debug) d'écraser mutuellement leurs artefacts.
     *
     * @param task EN: Task providing plugin path, UE version, platform and job id. / FR: Tâche fournissant le chemin du plugin, la version UE, la plateforme et l'id de job.
     * @return EN: Absolute or distPath-relative package directory path. / FR: Chemin du dossier de package, absolu ou relatif à distPath.
     */
    static QString packageDirFor(const BuildTask &task);
    /**
     * @brief EN: Applies the optional post-build cleanup in the source plugin tree.
     *        FR: Applique le nettoyage post-build optionnel dans l'arborescence source du plugin.
     *
     * EN: Removes <plugin>/Intermediate and/or <plugin>/Binaries entirely when the corresponding flags are set,
     *     logging each deletion. It refuses to operate on an empty path or the filesystem root as a safety net.
     *     The packageDir parameter is currently unused (kept for API symmetry and future package-side cleanup).
     * FR: Supprime entièrement <plugin>/Intermediate et/ou <plugin>/Binaries quand les indicateurs correspondants
     *     sont actifs, en journalisant chaque suppression. La méthode refuse d'agir sur un chemin vide ou la
     *     racine du système de fichiers par sécurité. Le paramètre packageDir est actuellement inutilisé (conservé
     *     pour la symétrie de l'API et un futur nettoyage côté package).
     *
     * @param task EN: Task carrying cleanup flags and the plugin path. / FR: Tâche portant les indicateurs de nettoyage et le chemin du plugin.
     * @param packageDir EN: Package output folder (unused for now). / FR: Dossier de sortie du package (inutilisé pour l'instant).
     */
    void postProcess(const BuildTask &task, const QString &packageDir);

    /*
     * EN: ubtPath: returns the path to RunUBT.bat for a given UE version.
     *     Ex: "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     *     Read from SettingsManager.
     * FR: ubtPath : retourne le chemin vers RunUBT.bat pour une version UE.
     *     Ex: "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     *     Lu depuis SettingsManager.
     */
    /**
     * @brief EN: Resolves the RunUBT.bat path configured for a given UE version.
     *        FR: Résout le chemin RunUBT.bat configuré pour une version UE donnée.
     *
     * EN: Pure lookup through SettingsManager; returns an empty string when settings are unavailable. The
     *     caller checks that the returned path is an existing file before starting the process.
     * FR: Simple interrogation de SettingsManager ; retourne une chaîne vide si la configuration est
     *     indisponible. L'appelant vérifie que le chemin retourné est un fichier existant avant de démarrer
     *     le processus.
     *
     * @param ueVersion EN: UE version whose UBT path is requested, e.g. "5.3". / FR: Version UE dont le chemin UBT est demandé, par exemple "5.3".
     * @return EN: Configured path to RunUBT.bat, or an empty string. / FR: Chemin configuré vers RunUBT.bat, ou une chaîne vide.
     */
    QString ubtPath(const QString &ueVersion) const;

    /*
     * EN: parseProgress: analyzes a UBT line and returns 0–100 or -1.
     *     UBT writes "[1/42]", "[2/42]"... → 1/42 * 100 = 2%.
     *     Returns -1 if the line contains no progress information.
     * FR: parseProgress : analyse une ligne UBT et retourne 0–100 ou -1.
     *     UBT écrit "[1/42]", "[2/42]"... → 1/42 * 100 = 2%.
     *     Retourne -1 si la ligne ne contient pas d'info de progression.
     */
    /**
     * @brief EN: Extracts a clamped percentage from a UBT "[X/Y]" progress counter.
     *        FR: Extrait un pourcentage borné d'un compteur de progression UBT "[X/Y]".
     *
     * EN: Uses the first match in the line, parses both numbers as 64-bit integers and computes current*100/total
     *     with integer division, clamped to 0–100. Returns -1 when there is no match or the total is not positive.
     * FR: Utilise la première correspondance de la ligne, analyse les deux nombres en entiers 64 bits et calcule
     *     current*100/total en division entière, borné à 0–100. Retourne -1 sans correspondance ou si le total
     *     n'est pas positif.
     *
     * @param line EN: One cleaned UBT output line. / FR: Une ligne de sortie UBT nettoyée.
     * @return EN: 0–100 when a counter is found, otherwise -1. / FR: 0–100 quand un compteur est trouvé, sinon -1.
     */
    int     parseProgress(const QString &line) const;

    /*
     * EN: parseLevel: deduces the log level from the content of a line.
     *     Looks for keywords such as "Error:", "Warning:", "Successful".
     *     Returns "INFO" by default.
     * FR: parseLevel : déduit le niveau de log depuis le contenu d'une ligne.
     *     Cherche des mots-clés comme "Error:", "Warning:", "Successful".
     *     Retourne "INFO" par défaut.
     */
    /**
     * @brief EN: Deduces a log severity from the lowercase content of a UBT line.
     *        FR: Déduit une sévérité de log à partir du contenu en minuscules d'une ligne UBT.
     *
     * EN: Priority order is ERROR ("error:") then WARN ("warning:"), then SUCCESS ("build successful" or
     *     "plugin built successfully"), and INFO as the default. The ERROR result also feeds m_sawError.
     * FR: L'ordre de priorité est ERROR ("error:"), puis WARN ("warning:"), puis SUCCESS ("build successful"
     *     ou "plugin built successfully"), et INFO par défaut. Le résultat ERROR alimente aussi m_sawError.
     *
     * @param line EN: One cleaned UBT output line. / FR: Une ligne de sortie UBT nettoyée.
     * @return EN: "ERROR", "WARN", "SUCCESS" or "INFO". / FR: "ERROR", "WARN", "SUCCESS" ou "INFO".
     */
    QString parseLevel   (const QString &line) const;

    /**
     * @brief EN: Hard per-task timeout: two hours after QProcess::start(), onTimeout() kills the process tree.
     *        FR: Timeout dur par tâche : deux heures après QProcess::start(), onTimeout() tue l'arbre de processus.
     */
    static constexpr int kBuildTimeoutMs = 2 * 60 * 60 * 1000; /* EN: 2 hours. / FR: 2 heures. */
};

#endif // BUILDRUNNER_H
