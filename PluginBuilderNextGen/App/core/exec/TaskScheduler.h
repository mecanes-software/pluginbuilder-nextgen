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
     * \param factory Creates the runners. Not owned; must outlive the scheduler.
     */
    explicit TaskScheduler(ITaskRunnerFactory *factory, QObject *parent = nullptr);
    ~TaskScheduler() override;

    // ── Configuration ─────────────────────────────────────────────────────

    /*!
     * \brief Maximum number of *plugins* building at the same time.
     *
     * One task runs per plugin, so this is also the maximum number of running
     * tasks. Clamped to [1, 8]. Raising it takes effect immediately; lowering
     * it never kills a running task, it only stops new ones from starting
     * until the count drops back under the limit.
     */
    void setMaxParallel(int n);
    int  maxParallel() const { return m_maxParallel; }

    /*!
     * \brief How many times a task may run before a failure is reported.
     *
     * Only failures flagged ITaskRunner::Result::retryable are replayed: a
     * build that lost a race over UnrealBuildTool's shared rules directory,
     * never a build that actually failed to compile. Clamped to [1, 5]; 1
     * disables retrying.
     */
    void setMaxAttempts(int n);
    int  maxAttempts() const { return m_maxAttempts; }

    /*!
     * \brief How long to wait before replaying a task, in milliseconds.
     *
     * Restarting immediately would re-enter the same window the task just
     * lost. Zero replays synchronously, which is what the tests use.
     */
    void setRetryDelayMs(int ms);
    int  retryDelayMs() const { return m_retryDelayMs; }

    /*!
     * \brief Stop starting new tasks without touching the running ones.
     *
     * Resuming immediately refills the free slots.
     */
    void setPaused(bool paused);
    bool isPaused() const { return m_paused; }

    // ── Queue operations ──────────────────────────────────────────────────

    void enqueue(const BuildTask &task);
    void enqueue(const QList<BuildTask> &tasks);

    //! Cancel one specific task, pending or running.
    void cancelTask(const QString &taskId);

    //! Cancel every task of \a jobId. Other jobs are left running.
    void cancelJob(const QString &jobId);

    //! Cancel everything, pending and running.
    void cancelAll();

    // ── Introspection ─────────────────────────────────────────────────────

    int  activeCount()  const { return int(m_active.size()); }
    int  pendingCount() const { return int(m_pending.size()); }
    bool isIdle()       const { return m_active.isEmpty() && m_pending.isEmpty(); }

    //! Tasks currently executing, in no particular order.
    QList<BuildTask> activeTasks() const;

    //! Number of tasks belonging to \a jobId, pending plus running.
    int taskCountForJob(const QString &jobId) const;

signals:
    void taskStarted (const pb::BuildTask &task);
    void taskProgress(const QString &taskId, int percent);
    void taskLog     (const QString &taskId, pb::LogLevel level, const QString &message);
    void taskFinished(const pb::ITaskRunner::Result &result);

    //! Emitted when the queue drains and nothing is running any more.
    void idle();

    void activeCountChanged();
    void pendingCountChanged();

private:
    /*!
     * \brief Fill every free slot with the highest-priority pending tasks.
     *
     * Re-entrancy guarded: a runner that finishes synchronously (which the
     * test double can do) would otherwise recurse through finished() -> pump()
     * -> start() -> finished(). The guard turns that recursion into a loop.
     */
    void pump();

    void onRunnerFinished(ITaskRunner *runner, const ITaskRunner::Result &result);

    //! Sort pending tasks by descending priority, preserving insertion order.
    void sortPending();

    /*!
     * \brief Index of the highest-priority pending task that can start now.
     *
     * A task can start only when its plugin has nothing running: one version
     * at a time per plugin. A blocked task is skipped rather than stalling
     * the queue behind it, so the next plugin starts immediately instead of
     * waiting for this one to finish all its versions.
     *
     * \return -1 when every pending task belongs to a plugin already busy.
     */
    int indexOfNextRunnable() const;

    //! Jobs with a task running right now -- one slot each.
    QSet<QString> m_activeJobs;

    //! taskId -> how many times it has been run, for retry accounting.
    QHash<QString, int> m_attempts;

    /*!
     * rief Tasks waiting on a retry timer, keyed by task id.
     *
     * The whole task is kept, not just its id: taskId is a UUID that says
     * nothing about which plugin it belongs to, and cancelling a job has to
     * find its tasks here before a timer puts them back in the queue.
     */
    QHash<QString, BuildTask> m_retryPending;

    /*!
     * \brief Put \a task back in the queue after a lost race, if it has
     *        tries left.
     *
     * \return true when the task was replayed, meaning it is not finished
     *         and no result should be published for it yet.
     */
    bool scheduleRetry(const BuildTask &task, const ITaskRunner::Result &result);

    //! Emit a synthetic Cancelled result for a task removed before starting.
    void emitCancelledForPending(const BuildTask &task);

    ITaskRunnerFactory *m_factory { nullptr };

    QList<BuildTask>              m_pending;   //!< Priority-ordered wait queue.
    QHash<QString, ITaskRunner*>  m_active;    //!< taskId -> live runner.

    int  m_maxParallel  { 1 };
    int  m_maxAttempts  { 3 };
    int  m_retryDelayMs { 0 };
    bool m_paused       { false };
    bool m_pumping      { false };   //!< Re-entrancy guard for pump().
};

} // namespace pb
