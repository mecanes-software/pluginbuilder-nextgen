// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "BuildTypes.h"

#include <QHash>
#include <QString>
#include <QStringList>

namespace pb {

/*!
 * \brief Aggregates the state of every task belonging to one job.
 *
 * EN: A job is not a task. Selecting UE 5.3, 5.4 and 5.5 for one plugin
 *     produces three tasks, and the job is only finished once all three are.
 *     Deriving the job's status here -- instead of writing it from whichever
 *     task callback fires -- is what fixes the defect where a multi-version
 *     job flipped to "done" the moment its first version finished, while the
 *     other two were still compiling.
 *
 *     Deliberately a plain class, not a QObject: no signals, no parenting, no
 *     event loop. It is pure state derivation and can be unit-tested by
 *     feeding it results directly.
 *
 * FR: Un job n'est pas une tache. Selectionner UE 5.3, 5.4 et 5.5 pour un
 *     plugin produit trois taches, et le job n'est termine que lorsque les
 *     trois le sont. Deriver ici le statut du job -- au lieu de l'ecrire
 *     depuis le callback de la tache qui se termine en premier -- corrige le
 *     defaut ou un job multi-versions passait a "done" des la fin de sa
 *     premiere version, alors que les deux autres compilaient encore.
 *
 *     Volontairement une classe simple, pas un QObject : ni signaux, ni
 *     parente, ni boucle d'evenements. C'est de la derivation d'etat pure,
 *     testable en lui fournissant directement des resultats.
 */
class JobExecution
{
public:
    JobExecution() = default;
    explicit JobExecution(QString jobId);

    //! Register a task that belongs to this job. Call before execution starts.
    void addTask(const QString &taskId);

    //! Record live progress (0-100) for one task.
    void setTaskProgress(const QString &taskId, int percent);

    //! Record a task's terminal state.
    void setTaskFinished(const QString &taskId, TaskStatus status);

    // ── Derived state ─────────────────────────────────────────────────────

    QString jobId() const { return m_jobId; }

    int totalTasks()    const { return int(m_tasks.size()); }
    int finishedTasks() const;
    int succeededTasks()const;
    int failedTasks()   const;
    int cancelledTasks()const;

    //! True once every registered task has reached a terminal state.
    bool isComplete() const;

    /*!
     * \brief The job's status, derived from its tasks.
     *
     * Queued          - nothing started yet.
     * Running         - at least one task started, not all finished.
     * Succeeded       - every task succeeded.
     * Failed          - every finished task failed (none succeeded).
     * Cancelled       - every finished task was cancelled.
     * PartiallyFailed - some targets built, others failed or were cancelled.
     */
    JobStatus status() const;

    /*!
     * \brief Overall progress, averaged across the job's tasks.
     *
     * A succeeded task counts as 100; a failed or cancelled task keeps the
     * last percentage it reported, so the bar never jumps backwards.
     */
    int progress() const;

    QStringList taskIds() const { return m_order; }

    //! True when \a taskId belongs to this job.
    bool hasTask(const QString &taskId) const { return m_tasks.contains(taskId); }

private:
    struct TaskState {
        TaskStatus status   { TaskStatus::Pending };
        int        progress { 0 };
        bool       started  { false };
    };

    QString                   m_jobId;
    QHash<QString, TaskState> m_tasks;
    QStringList               m_order;   //!< Insertion order, for stable reporting.
};

} // namespace pb
