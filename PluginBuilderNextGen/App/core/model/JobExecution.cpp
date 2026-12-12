// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "JobExecution.h"

namespace pb {
namespace {

/// EN: True for Succeeded, Failed or Cancelled -- the states a task never leaves.
/// FR: Vrai pour Succeeded, Failed ou Cancelled -- les etats que quitte une tache.
bool isTerminal(TaskStatus s)
{
    return s == TaskStatus::Succeeded
        || s == TaskStatus::Failed
        || s == TaskStatus::Cancelled;
}

} // namespace

/*!
 * \brief EN: Seeds the aggregation with the job identifier.
 *        FR: Initialise l'agregation avec l'identifiant du job.
 * \param jobId EN: Identifier to store. / FR: Identifiant a stocker.
 */
JobExecution::JobExecution(QString jobId)
    : m_jobId(std::move(jobId))
{
}

/*!
 * \brief EN: Registers a task, ignoring duplicates and empty ids.
 *        FR: Enregistre une tache, en ignorant les doublons et les ids vides.
 *
 * EN: Idempotent on purpose: the caller may replay a job definition loaded
 *     from disk, and a task registered twice must not inflate totalTasks()
 *     or break the completion arithmetic.
 *
 * FR: Idempotent a dessein : l'appelant peut rejouer une definition de job
 *     chargee depuis le disque, et une tache enregistree deux fois ne doit ni
 *     gonfler totalTasks() ni fausser le calcul de completion.
 *
 * \param taskId EN: Task identifier to add. / FR: Identifiant de tache a ajouter.
 */
void JobExecution::addTask(const QString &taskId)
{
    if (taskId.isEmpty() || m_tasks.contains(taskId))
        return;
    m_tasks.insert(taskId, TaskState{});
    m_order.append(taskId);
}

/*!
 * \brief EN: Updates a task's percentage and marks it Running.
 *        FR: Met a jour le pourcentage d'une tache et la marque Running.
 *
 * EN: Late lines are dropped once the task is terminal. UAT can flush output
 *     after the process exits, and applying a stale percentage then would
 *     drag the overall bar back down after it reached the end.
 *
 * FR: Les lignes tardives sont ignorees une fois la tache terminale. UAT peut
 *     vider ses tampons apres la sortie du processus, et appliquer alors un
 *     pourcentage perime ferait reculer la barre globale apres sa fin.
 *
 * \param taskId EN: Task to update; ignored when unknown. / FR: Tache a mettre a jour ; ignoree si inconnue.
 * \param percent EN: Raw percentage, clamped to 0-100. / FR: Pourcentage brut, borne a 0-100.
 */
void JobExecution::setTaskProgress(const QString &taskId, int percent)
{
    auto it = m_tasks.find(taskId);
    if (it == m_tasks.end())
        return;

    // EN: Ignore updates once the task is done: a late line arriving after the
    //     process exited must not drag the bar back down.
    // FR: Ignorer les mises a jour une fois la tache finie : une ligne tardive
    //     arrivee apres la sortie du processus ne doit pas faire reculer la barre.
    if (isTerminal(it->status))
        return;

    it->started  = true;
    it->status   = TaskStatus::Running;
    it->progress = qBound(0, percent, 100);
}

/*!
 * \brief EN: Records the final state of a task.
 *        FR: Enregistre l'etat final d'une tache.
 *
 * EN: Succeeded is forced to 100 so the aggregate never shows a finished job
 *     at 87%. Failed and Cancelled keep their last percentage, which is the
 *     honest value: the work really did stop there.
 *
 * FR: Succeeded est force a 100 pour que l'agregat n'affiche jamais un job
 *     termine a 87 %. Failed et Cancelled conservent leur dernier pourcentage,
 *     ce qui est la valeur honnete : le travail s'est bien arrete la.
 *
 * \param taskId EN: Task to finish; ignored when unknown. / FR: Tache a terminer ; ignoree si inconnue.
 * \param status EN: Terminal state to record. / FR: Etat terminal a enregistrer.
 */
void JobExecution::setTaskFinished(const QString &taskId, TaskStatus status)
{
    auto it = m_tasks.find(taskId);
    if (it == m_tasks.end())
        return;

    it->started = true;
    it->status  = status;
    if (status == TaskStatus::Succeeded)
        it->progress = 100;
}

/// EN: Counts tasks in any terminal state. / FR: Compte les taches dans un etat terminal.
int JobExecution::finishedTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (isTerminal(t.status)) ++n;
    return n;
}

/// EN: Counts tasks that succeeded. / FR: Compte les taches reussies.
int JobExecution::succeededTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Succeeded) ++n;
    return n;
}

/// EN: Counts tasks that failed. / FR: Compte les taches en echec.
int JobExecution::failedTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Failed) ++n;
    return n;
}

/// EN: Counts tasks that were cancelled. / FR: Compte les taches annulees.
int JobExecution::cancelledTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Cancelled) ++n;
    return n;
}

/*!
 * \brief EN: True when all registered tasks are terminal.
 *        FR: Vrai quand toutes les taches enregistrees sont terminales.
 *
 * EN: An empty job is deliberately *not* complete: a job with no task has
 *     not finished its work, it has not started it.
 *
 * FR: Un job vide n'est volontairement *pas* complet : un job sans tache n'a
 *     pas fini son travail, il ne l'a pas commence.
 *
 * \return EN: True when finishedTasks() == totalTasks() and totalTasks() > 0.
 *         FR: Vrai quand finishedTasks() == totalTasks() et totalTasks() > 0.
 */
bool JobExecution::isComplete() const
{
    if (m_tasks.isEmpty())
        return false;
    return finishedTasks() == totalTasks();
}

/*!
 * \brief EN: Derives the job status from the task states.
 *        FR: Derive le statut du job a partir des etats des taches.
 *
 * EN: The order of the tests encodes the semantics:
 *       1. not complete + something started -> Running;
 *       2. not complete + nothing started   -> Queued;
 *       3. all succeeded                    -> Succeeded;
 *       4. at least one success             -> PartiallyFailed;
 *       5. failures without success         -> Failed;
 *       6. cancellations only               -> Cancelled.
 *     A mixed success/cancel outcome therefore reports PartiallyFailed, not
 *     Cancelled: the user did get some usable packages.
 *
 * FR: L'ordre des tests porte la semantique :
 *       1. incomplet + quelque chose a demarre -> Running ;
 *       2. incomplet + rien n'a demarre         -> Queued ;
 *       3. tout a reussi                        -> Succeeded ;
 *       4. au moins un succes                   -> PartiallyFailed ;
 *       5. des echecs sans succes               -> Failed ;
 *       6. uniquement des annulations           -> Cancelled.
 *     Un resultat mixte succes/annulation rapporte donc PartiallyFailed, pas
 *     Cancelled : l'utilisateur a bien obtenu des packages exploitables.
 *
 * \return EN: Aggregated JobStatus. / FR: JobStatus agrege.
 */
JobStatus JobExecution::status() const
{
    if (m_tasks.isEmpty())
        return JobStatus::Queued;

    if (!isComplete()) {
        // EN: Anything started at all means the job is under way.
        // FR: Des qu'une tache a demarre, le job est en cours.
        for (const TaskState &t : m_tasks) {
            if (t.started)
                return JobStatus::Running;
        }
        return JobStatus::Queued;
    }

    const int ok        = succeededTasks();
    const int failed    = failedTasks();
    const int cancelled = cancelledTasks();

    if (ok == totalTasks())        return JobStatus::Succeeded;
    if (ok > 0)                    return JobStatus::PartiallyFailed;
    if (failed > 0)                return JobStatus::Failed;
    if (cancelled == totalTasks()) return JobStatus::Cancelled;
    return JobStatus::Failed;
}

/*!
 * \brief EN: Averages the per-task progress.
 *        FR: Moyenne l'avancement de chaque tache.
 *
 * EN: Succeeded counts as 100 regardless of the last number it reported, so a
 *     task that exits without emitting its final percentage still completes
 *     the bar. Integer division is intentional: the result is a coarse
 *     percentage for a UI bar, not a precise metric.
 *
 * FR: Une tache Succeeded compte pour 100 quel que soit le dernier nombre
 *     rapporte, pour qu'une tache sortant sans emettre son pourcentage final
 *     acheve quand meme la barre. La division entiere est volontaire : le
 *     resultat est un pourcentage grossier pour une barre d'UI, pas une mesure
 *     precise.
 *
 * \return EN: Mean progress, clamped to 0-100; 0 for an empty job.
 *         FR: Avancement moyen, borne a 0-100 ; 0 pour un job vide.
 */
int JobExecution::progress() const
{
    if (m_tasks.isEmpty())
        return 0;

    int total = 0;
    for (const TaskState &t : m_tasks)
        total += (t.status == TaskStatus::Succeeded) ? 100 : t.progress;

    return qBound(0, total / totalTasks(), 100);
}

} // namespace pb
