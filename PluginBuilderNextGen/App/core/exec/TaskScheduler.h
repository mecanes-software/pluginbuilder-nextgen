// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "ITaskRunner.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>

namespace pb {

/*!
 * \brief Runs up to N BuildTasks concurrently, in priority order.
 *
 * EN: This is the concurrency engine, and it deliberately uses **no threads**.
 *     UAT is an external process and QProcess is already asynchronous, so N
 *     builds can run at once from the main thread. That removes, by
 *     construction, every data race the orchestration could otherwise have:
 *     there is no shared mutable state between two in-flight tasks, and no
 *     lock to forget.
 *
 *     Scheduling model: a slot holds a **plugin**, not a task. Think of it as
 *     N workers; each takes one plugin, builds its engine versions one after
 *     another, and only once finished picks up the next plugin waiting.
 *
 *     N defaults to 1, because on one Windows account concurrency does not
 *     pay. Two plugins on the same engine version are serialised by
 *     AutomationTool's own mutex -- measured at 2 min 15 s of a slot waiting
 *     and doing nothing -- and two plugins on different engine versions race
 *     over UnrealBuildTool's shared rules assembly, which cost five failed
 *     tasks in a single measured run. The limit remains configurable for
 *     setups where that is not true.
 *
 *     A slot used to hold a single (plugin x version) task, which let one
 *     plugin occupy every slot and start five of its versions within seconds
 *     of each other. Besides not being what anyone means by "build two
 *     plugins at once", it maximised the chance of the UnrealBuildTool
 *     contention described on ITaskRunner::Result::retryable.
 *
 *     Tasks are dequeued by descending priority using a *stable* sort, so
 *     equal priorities keep their insertion order -- which is what makes a
 *     plugin's versions run in the order they were queued. Priority never
 *     preempts a task that has already started: killing a running UAT to
 *     start a more urgent one would waste the work already done.
 *
 *     Cancelling one job never disturbs the others: its pending tasks are
 *     dropped from the queue and its running tasks are asked to stop, while
 *     every other runner keeps going untouched.
 *
 * FR: C'est le moteur de concurrence, et il n'utilise volontairement
 *     **aucun thread**. UAT est un processus externe et QProcess est deja
 *     asynchrone : N builds peuvent donc tourner simultanement depuis le
 *     thread principal. Cela supprime par construction toutes les races que
 *     l'orchestration pourrait connaitre -- aucun etat mutable partage entre
 *     deux taches en vol, et aucun verrou a oublier.
 *
 *     Modele d'ordonnancement : un emplacement tient un **plugin**, pas une
 *     tache. Vu autrement, N agents : chacun prend un plugin, en construit les
 *     versions d'engine l'une apres l'autre, et ne prend le plugin suivant
 *     qu'une fois le sien termine.
 *
 *     N vaut 1 par defaut, car sur un seul compte Windows la concurrence ne
 *     rapporte rien. Deux plugins sur la meme version d'engine sont serialises
 *     par le mutex d'AutomationTool -- mesure a 2 min 15 s d'un emplacement a
 *     ne rien faire -- et deux plugins sur des versions differentes se
 *     disputent l'assembly de regles partagee d'UnrealBuildTool, ce qui a coute
 *     cinq taches en echec sur une seule passe mesuree. La limite reste
 *     reglable pour les configurations ou cela ne se verifie pas.
 *
 *     Un emplacement tenait auparavant une seule tache (plugin x version), ce
 *     qui permettait a un meme plugin d'occuper tous les emplacements et de
 *     lancer cinq de ses versions a quelques secondes d'intervalle. Outre que
 *     ce n'est pas ce qu'on entend par "construire deux plugins a la fois",
 *     cela maximisait le risque de contention UnrealBuildTool decrite sur
 *     ITaskRunner::Result::retryable.
 *
 *     Les taches sont depilees par priorite decroissante via un tri *stable*,
 *     donc a priorite egale l'ordre d'insertion est conserve -- c'est ce qui
 *     fait que les versions d'un plugin s'enchainent dans l'ordre ou elles ont
 *     ete mises en file. La priorite ne preempte jamais une tache deja
 *     demarree : tuer un UAT en cours pour en lancer un plus urgent gacherait
 *     le travail deja effectue.
 *
 *     Annuler un job ne perturbe jamais les autres : ses taches en attente
 *     sont retirees de la file et ses taches actives recoivent une demande
 *     d'arret, tandis que tous les autres runners continuent intacts.
 */
class TaskScheduler : public QObject
{
    Q_OBJECT

public:
    /*!
     * \brief EN: Creates the scheduler around a runner factory.
     *        FR: Cree l'ordonnanceur autour d'une fabrique de runners.
     * \param factory EN: Creates the runners. Not owned; must outlive the scheduler.
     *                FR: Cree les runners. Non possedee ; doit survivre a l'ordonnanceur.
     * \param parent EN: Qt parent, which owns the scheduler. / FR: Parent Qt, qui possede l'ordonnanceur.
     */
    explicit TaskScheduler(ITaskRunnerFactory *factory, QObject *parent = nullptr);

    /*!
     * \brief EN: Detaches from every runner before the scheduler disappears.
     *        FR: Se detache de chaque runner avant la disparition de l'ordonnanceur.
     */
    ~TaskScheduler() override;

    // ── Configuration ─────────────────────────────────────────────────────

    /*!
     * \brief EN: Maximum number of *plugins* building at the same time.
     *        FR: Nombre maximum de *plugins* construits en meme temps.
     *
     * EN: One task runs per plugin, so this is also the maximum number of running
     *     tasks. Clamped to [1, 8]. Raising it takes effect immediately; lowering
     *     it never kills a running task, it only stops new ones from starting
     *     until the count drops back under the limit.
     *
     * FR: Une tache tourne par plugin, donc c'est aussi le nombre maximum de
     *     taches actives. Borne a [1, 8]. L'augmenter prend effet
     *     immediatement ; le baisser ne tue jamais une tache en cours, cela
     *     empeche seulement les nouvelles de demarrer jusqu'a ce que le
     *     compte redescende sous la limite.
     *
     * \param n EN: Requested slot count. / FR: Nombre d'emplacements demande.
     */
    void setMaxParallel(int n);
    /// EN: Current slot count. / FR: Nombre d'emplacements actuel.
    int  maxParallel() const { return m_maxParallel; }

    /*!
     * \brief EN: How many times a task may run before a failure is reported.
     *        FR: Combien de fois une tache peut tourner avant qu'un echec soit rapporte.
     *
     * EN: Only failures flagged ITaskRunner::Result::retryable are replayed: a
     *     build that lost a race over UnrealBuildTool's shared rules directory,
     *     never a build that actually failed to compile. Clamped to [1, 5]; 1
     *     disables retrying.
     *
     * FR: Seuls les echecs marques ITaskRunner::Result::retryable sont rejoues :
     *     un build qui a perdu une course sur le dossier de regles partage
     *     d'UnrealBuildTool, jamais un build qui a reellement echoue a compiler.
     *     Borne a [1, 5] ; 1 desactive le retry.
     *
     * \param n EN: Total attempts allowed per task. / FR: Nombre total de tentatives par tache.
     */
    void setMaxAttempts(int n);
    /// EN: Current attempt limit. / FR: Limite de tentatives actuelle.
    int  maxAttempts() const { return m_maxAttempts; }

    /*!
     * \brief EN: How long to wait before replaying a task, in milliseconds.
     *        FR: Combien de temps attendre avant de rejouer une tache, en millisecondes.
     *
     * EN: Restarting immediately would re-enter the same window the task just
     *     lost. Zero replays synchronously, which is what the tests use.
     *
     * FR: Redemarrer immediatement ferait reentrer la tache dans la fenetre
     *     qu'elle vient de perdre. Zero rejoue de facon synchrone, ce dont se
     *     servent les tests.
     *
     * \param ms EN: Delay in milliseconds; negative values are clamped to 0.
     *           FR: Delai en millisecondes ; les valeurs negatives sont bornees a 0.
     */
    void setRetryDelayMs(int ms);
    /// EN: Current retry delay. / FR: Delai de retry actuel.
    int  retryDelayMs() const { return m_retryDelayMs; }

    /*!
     * \brief EN: Stop starting new tasks without touching the running ones.
     *        FR: Arrete de demarrer de nouvelles taches sans toucher aux taches actives.
     *
     * EN: Resuming immediately refills the free slots.
     *
     * FR: Reprendre remplit immediatement les emplacements libres.
     *
     * \param paused EN: True to pause scheduling. / FR: Vrai pour suspendre l'ordonnancement.
     */
    void setPaused(bool paused);
    /// EN: True when scheduling is paused. / FR: Vrai quand l'ordonnancement est suspendu.
    bool isPaused() const { return m_paused; }

    // ── Queue operations ──────────────────────────────────────────────────

    /*!
     * \brief EN: Adds a task to the priority queue.
     *        FR: Ajoute une tache a la file de priorite.
     *
     * EN: Sorting is stable, so a task of equal priority never jumps ahead of
     *     one queued before it.
     *
     * FR: Le tri est stable, donc une tache de priorite egale ne double jamais
     *     une tache mise en file avant elle.
     *
     * \param task EN: Task to enqueue. / FR: Tache a mettre en file.
     */
    void enqueue(const BuildTask &task);
    /*!
     * \brief EN: Adds a batch of tasks and pumps the queue once.
     *        FR: Ajoute un lot de taches et relance la pompe une seule fois.
     * \param tasks EN: Tasks to enqueue; an empty list is a no-op.
     *              FR: Taches a mettre en file ; une liste vide ne fait rien.
     */
    void enqueue(const QList<BuildTask> &tasks);

    /// EN: Cancel one specific task, pending or running.
    /// FR: Annule une tache precise, en attente ou en cours.
    void cancelTask(const QString &taskId);

    /// EN: Cancel every task of \a jobId. Other jobs are left running.
    /// FR: Annule toutes les taches de \a jobId. Les autres jobs continuent.
    void cancelJob(const QString &jobId);

    /// EN: Cancel everything, pending and running.
    /// FR: Annule tout, en attente et en cours.
    void cancelAll();

    // ── Introspection ─────────────────────────────────────────────────────

    /// EN: Number of running tasks. / FR: Nombre de taches en cours.
    int  activeCount()  const { return int(m_active.size()); }
    /// EN: Number of queued tasks. / FR: Nombre de taches en file.
    int  pendingCount() const { return int(m_pending.size()); }
    /// EN: True when nothing is queued and nothing runs. / FR: Vrai quand rien n'est en file et rien ne tourne.
    bool isIdle()       const { return m_active.isEmpty() && m_pending.isEmpty(); }

    /// EN: Tasks currently executing, in no particular order.
    /// FR: Taches en cours d'execution, sans ordre particulier.
    QList<BuildTask> activeTasks() const;

    /// EN: Number of tasks belonging to \a jobId, pending plus running.
    /// FR: Nombre de taches de \a jobId, en attente plus en cours.
    int taskCountForJob(const QString &jobId) const;

signals:
    /// EN: Emitted just before a runner is started for \a task.
    /// FR: Emis juste avant qu'un runner soit demarre pour \a task.
    void taskStarted (const pb::BuildTask &task);
    /// EN: Progress forwarded from the runner, tagged with its task id.
    /// FR: Avancement transmis par le runner, etiquete avec son identifiant de tache.
    void taskProgress(const QString &taskId, int percent);
    /// EN: One classified output line forwarded from a runner.
    /// FR: Une ligne de sortie classee transmise par un runner.
    void taskLog     (const QString &taskId, pb::LogLevel level, const QString &message);
    /// EN: Terminal result of a task, emitted exactly once per enqueued task.
    /// FR: Resultat terminal d'une tache, emis exactement une fois par tache mise en file.
    void taskFinished(const pb::ITaskRunner::Result &result);

    /// EN: Emitted when the queue drains and nothing is running any more.
    /// FR: Emis quand la file se vide et que plus rien ne tourne.
    void idle();

    /// EN: Number of running tasks changed. / FR: Le nombre de taches actives a change.
    void activeCountChanged();
    /// EN: Number of queued tasks changed. / FR: Le nombre de taches en file a change.
    void pendingCountChanged();

private:
    /*!
     * \brief EN: Fill every free slot with the highest-priority pending tasks.
     *        FR: Remplit chaque emplacement libre avec les taches en attente de plus haute priorite.
     *
     * EN: Re-entrancy guarded: a runner that finishes synchronously (which the
     *     test double can do) would otherwise recurse through finished() -> pump()
     *     -> start() -> finished(). The guard turns that recursion into a loop.
     *
     * FR: Protege contre la reentrance : un runner qui se termine de facon
     *     synchrone (ce que le double de test peut faire) passerait sinon
     *     recursivement par finished() -> pump() -> start() -> finished(). Le
     *     garde transforme cette recursion en boucle.
     */
    void pump();

    /*!
     * \brief EN: Releases the runner's slot and either retries or publishes the result.
     *        FR: Libere l'emplacement du runner puis rejoue la tache ou publie le resultat.
     * \param runner EN: Runner that just finished, still alive at this point.
     *               FR: Runner qui vient de finir, encore vivant a ce stade.
     * \param result EN: Result it reported. / FR: Resultat qu'il a rapporte.
     */
    void onRunnerFinished(ITaskRunner *runner, const ITaskRunner::Result &result);

    /// EN: Sort pending tasks by descending priority, preserving insertion order.
    /// FR: Trie les taches en attente par priorite decroissante, en conservant l'ordre d'insertion.
    void sortPending();

    /*!
     * \brief EN: Index of the highest-priority pending task that can start now.
     *        FR: Indice de la tache en attente de plus haute priorite qui peut demarrer maintenant.
     *
     * EN: A task can start only when its plugin has nothing running: one version
     *     at a time per plugin. A blocked task is skipped rather than stalling
     *     the queue behind it, so the next plugin starts immediately instead of
     *     waiting for this one to finish all its versions.
     *
     * FR: Une tache ne peut demarrer que si son plugin n'a rien en cours : une
     *     version a la fois par plugin. Une tache bloquee est sautee plutot que
     *     de bloquer la file derriere elle, pour que le plugin suivant demarre
     *     tout de suite au lieu d'attendre que celui-ci ait fini toutes ses
     *     versions.
     *
     * \return EN: -1 when every pending task belongs to a plugin already busy.
     *         FR: -1 quand chaque tache en attente appartient a un plugin deja occupe.
     */
    int indexOfNextRunnable() const;

    /// EN: Jobs with a task running right now -- one slot each.
    /// FR: Jobs ayant une tache en cours -- un emplacement chacun.
    QSet<QString> m_activeJobs;

    /// EN: taskId -> how many times it has been run, for retry accounting.
    /// FR: taskId -> nombre d'executions, pour compter les tentatives.
    QHash<QString, int> m_attempts;

    /*!
     * \brief EN: Tasks waiting on a retry timer, keyed by task id.
     *        FR: Taches en attente d'un minuteur de retry, indexees par identifiant de tache.
     *
     * EN: The whole task is kept, not just its id: taskId is a UUID that says
     *     nothing about which plugin it belongs to, and cancelling a job has to
     *     find its tasks here before a timer puts them back in the queue.
     *
     * FR: La tache entiere est conservee, pas seulement son identifiant :
     *     taskId est un UUID qui ne dit rien du plugin auquel il appartient, et
     *     annuler un job doit retrouver ses taches ici avant qu'un minuteur ne
     *     les remette en file.
     */
    QHash<QString, BuildTask> m_retryPending;

    /*!
     * \brief EN: Put \a task back in the queue after a lost race, if it has
     *        tries left.
     *        FR: Remet \a task en file apres une course perdue, s'il reste des tentatives.
     *
     * EN: Without a delay the task is re-queued synchronously; with a delay it
     *     waits in m_retryPending until the timer fires, and a cancellation in
     *     the meantime makes the timer a no-op.
     *
     * FR: Sans delai, la tache est remise en file de facon synchrone ; avec un
     *     delai, elle attend dans m_retryPending jusqu'a l'echeance du minuteur,
     *     et une annulation entre-temps rend le minuteur sans effet.
     *
     * \param task EN: Task to replay. / FR: Tache a rejouer.
     * \param result EN: Failure that triggered the retry decision.
     *                 FR: Echec qui a declenche la decision de retry.
     * \return EN: true when the task was replayed, meaning it is not finished
     *             and no result should be published for it yet.
     *         FR: vrai quand la tache a ete rejouee, donc elle n'est pas finie
     *             et aucun resultat ne doit encore etre publie pour elle.
     */
    bool scheduleRetry(const BuildTask &task, const ITaskRunner::Result &result);

    /// EN: Emit a synthetic Cancelled result for a task removed before starting.
    /// FR: Emet un resultat Cancelled synthetique pour une tache retiree avant demarrage.
    void emitCancelledForPending(const BuildTask &task);

    /// EN: Creates runners; not owned by the scheduler. / FR: Cree les runners ; non possedee par l'ordonnanceur.
    ITaskRunnerFactory *m_factory { nullptr };

    QList<BuildTask>              m_pending;   ///< EN: Priority-ordered wait queue. / FR: File d'attente ordonnee par priorite.
    QHash<QString, ITaskRunner*>  m_active;    ///< EN: taskId -> live runner. / FR: taskId -> runner actif.

    int  m_maxParallel  { 1 };     ///< EN: Concurrent plugin slots. / FR: Emplacements de plugins concurrents.
    int  m_maxAttempts  { 3 };     ///< EN: Attempts allowed per task. / FR: Tentatives autorisees par tache.
    int  m_retryDelayMs { 0 };     ///< EN: Wait before replaying a task. / FR: Attente avant de rejouer une tache.
    bool m_paused       { false }; ///< EN: Stops new starts when true. / FR: Empeche les nouveaux demarrages quand vrai.
    bool m_pumping      { false }; ///< EN: Re-entrancy guard for pump(). / FR: Garde de reentrance pour pump().
};

} // namespace pb
