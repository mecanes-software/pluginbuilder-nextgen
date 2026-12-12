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
    /// EN: Creates an empty aggregation; jobId() stays empty until assigned.
    /// FR: Cree une agregation vide ; jobId() reste vide jusqu'a affectation.
    JobExecution() = default;

    /*!
     * \brief EN: Creates the aggregation for an existing job.
     *        FR: Cree l'agregation d'un job existant.
     * \param jobId EN: Identifier of the owning job. / FR: Identifiant du job proprietaire.
     */
    explicit JobExecution(QString jobId);

    /// EN: Register a task that belongs to this job. Call before execution starts.
    /// FR: Enregistre une tache appartenant a ce job. A appeler avant le debut de l'execution.
    void addTask(const QString &taskId);

    /// EN: Record live progress (0-100) for one task.
    /// FR: Enregistre l'avancement (0-100) d'une tache.
    void setTaskProgress(const QString &taskId, int percent);

    /// EN: Record a task's terminal state.
    /// FR: Enregistre l'etat terminal d'une tache.
    void setTaskFinished(const QString &taskId, TaskStatus status);

    // ── Derived state ─────────────────────────────────────────────────────

    /// EN: Identifier of the job this aggregation describes. / FR: Identifiant du job decrit par cette agregation.
    QString jobId() const { return m_jobId; }

    /// EN: Number of registered tasks. / FR: Nombre de taches enregistrees.
    int totalTasks()    const { return int(m_tasks.size()); }
    /// EN: Tasks that reached Succeeded, Failed or Cancelled. / FR: Taches arrivees a Succeeded, Failed ou Cancelled.
    int finishedTasks() const;
    /// EN: Tasks that ended in Succeeded. / FR: Taches terminees en Succeeded.
    int succeededTasks()const;
    /// EN: Tasks that ended in Failed. / FR: Taches terminees en Failed.
    int failedTasks()   const;
    /// EN: Tasks that ended in Cancelled. / FR: Taches terminees en Cancelled.
    int cancelledTasks()const;

    /// EN: True once every registered task has reached a terminal state.
    /// FR: Vrai une fois que chaque tache enregistree a atteint un etat terminal.
    bool isComplete() const;

    /*!
     * \brief EN: The job's status, derived from its tasks.
     *        FR: Le statut du job, derive de ses taches.
     *
     * EN: Queued          - nothing started yet.
     *     Running         - at least one task started, not all finished.
     *     Succeeded       - every task succeeded.
     *     Failed          - every finished task failed (none succeeded).
     *     Cancelled       - every finished task was cancelled.
     *     PartiallyFailed - some targets built, others failed or were cancelled.
     *
     * FR: Queued          - rien n'a demarre.
     *     Running         - au moins une tache a demarre, toutes ne sont pas finies.
     *     Succeeded       - toutes les taches ont reussi.
     *     Failed          - toutes les taches finies ont echoue (aucune reussie).
     *     Cancelled       - toutes les taches finies ont ete annulees.
     *     PartiallyFailed - certaines cibles construites, d'autres en echec ou annulees.
     *
     * \return EN: The aggregated status. / FR: Le statut agrege.
     */
    JobStatus status() const;

    /*!
     * \brief EN: Overall progress, averaged across the job's tasks.
     *        FR: Avancement global, moyenne sur les taches du job.
     *
     * EN: A succeeded task counts as 100; a failed or cancelled task keeps the
     *     last percentage it reported, so the bar never jumps backwards.
     *
     * FR: Une tache reussie compte pour 100 ; une tache en echec ou annulee
     *     conserve le dernier pourcentage rapporte, pour que la barre ne
     *     recule jamais.
     *
     * \return EN: Clamped average in the 0-100 range. / FR: Moyenne bornee dans la plage 0-100.
     */
    int progress() const;

    /// EN: Task identifiers in registration order. / FR: Identifiants des taches dans l'ordre d'enregistrement.
    QStringList taskIds() const { return m_order; }

    /// EN: True when \a taskId belongs to this job.
    /// FR: Vrai quand \a taskId appartient a ce job.
    bool hasTask(const QString &taskId) const { return m_tasks.contains(taskId); }

private:
    /*!
     * \brief EN: Per-task bookkeeping.
     *        FR: Comptabilite interne par tache.
     */
    struct TaskState {
        TaskStatus status   { TaskStatus::Pending };  ///< EN: Current lifecycle state. / FR: Etat courant dans le cycle de vie.
        int        progress { 0 };                    ///< EN: Last reported percentage. / FR: Dernier pourcentage rapporte.
        bool       started  { false };                ///< EN: True once the task reported any activity. / FR: Vrai des que la tache a signale une activite.
    };

    QString                   m_jobId;   ///< EN: Owning job identifier. / FR: Identifiant du job proprietaire.
    QHash<QString, TaskState> m_tasks;   ///< EN: taskId -> state map. / FR: Table taskId -> etat.
    QStringList               m_order;   ///< EN: Insertion order, for stable reporting. / FR: Ordre d'insertion, pour un reporting stable.
};

} // namespace pb
