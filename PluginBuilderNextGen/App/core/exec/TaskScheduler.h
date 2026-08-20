// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "ITaskRunner.h"

#include <QHash>
#include <QList>
#include <QObject>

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
 *     Scheduling model, matching how plugins are actually shipped: two
 *     different plugins build side by side (EOS_5.4 and ASA_5.4), and as soon
 *     as one slot frees up the next pending task takes it (EOS_5.5). Tasks
 *     are dequeued by descending priority using a *stable* sort, so equal
 *     priorities keep their insertion order. Priority never preempts a task
 *     that has already started -- killing a running UAT to start a more
 *     urgent one would waste the work already done.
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
 *     Modele d'ordonnancement, calque sur la facon dont les plugins sont
 *     reellement publies : deux plugins differents se construisent cote a
 *     cote (EOS_5.4 et ASA_5.4), et des qu'un emplacement se libere la tache
 *     suivante le prend (EOS_5.5). Les taches sont depilees par priorite
 *     decroissante via un tri *stable*, donc a priorite egale l'ordre
 *     d'insertion est conserve. La priorite ne preempte jamais une tache
 *     deja demarree -- tuer un UAT en cours pour en lancer un plus urgent
 *     gacherait le travail deja effectue.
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
     * \brief Maximum number of tasks executing at the same time.
     *
     * Clamped to [1, 8]. Raising it takes effect immediately; lowering it
     * never kills a running task, it only stops new ones from starting until
     * the count drops back under the limit.
     */
    void setMaxParallel(int n);
    int  maxParallel() const { return m_maxParallel; }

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
     * rief Index of the highest-priority pending task that can start now.
     *
     * A task can start only when no running task holds its resource key --
     * the engine installation, which AutomationTool guards with a mutex. A
     * blocked task is skipped rather than blocking the queue behind it, so a
     * job on another engine version starts immediately instead of waiting.
     *
     * eturn -1 when every pending task is blocked.
     */
    int indexOfNextRunnable() const;

    //! Resource keys held by the tasks currently running.
    QHash<QString, int> m_activeKeys;

    //! Emit a synthetic Cancelled result for a task removed before starting.
    void emitCancelledForPending(const BuildTask &task);

    ITaskRunnerFactory *m_factory { nullptr };

    QList<BuildTask>              m_pending;   //!< Priority-ordered wait queue.
    QHash<QString, ITaskRunner*>  m_active;    //!< taskId -> live runner.

    int  m_maxParallel { 2 };
    bool m_paused      { false };
    bool m_pumping     { false };   //!< Re-entrancy guard for pump().
};

} // namespace pb
