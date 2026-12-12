// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "TaskScheduler.h"

#include <QTimer>

#include <algorithm>

namespace pb {

/*!
 * \brief EN: Stores the factory; nothing is scheduled until enqueue() is called.
 *        FR: Stocke la fabrique ; rien n'est ordonnance avant l'appel a enqueue().
 * \param factory EN: Runner factory, borrowed. / FR: Fabrique de runners, empruntee.
 * \param parent EN: Qt parent, which owns the scheduler. / FR: Parent Qt, qui possede l'ordonnanceur.
 */
TaskScheduler::TaskScheduler(ITaskRunnerFactory *factory, QObject *parent)
    : QObject(parent)
    , m_factory(factory)
{
}

/*!
 * \brief EN: Cancels and detaches every runner during teardown.
 *        FR: Annule et detache chaque runner pendant la destruction.
 */
TaskScheduler::~TaskScheduler()
{
    // EN: Detach from the runners first: their finished() must not re-enter a
    //     half-destroyed scheduler.
    // FR: Se detacher d'abord des runners : leur finished() ne doit pas
    //     reentrer dans un ordonnanceur a moitie detruit.
    for (ITaskRunner *runner : std::as_const(m_active)) {
        if (runner) {
            runner->disconnect(this);
            runner->requestCancel();
        }
    }
    m_active.clear();
    m_activeJobs.clear();
    m_retryPending.clear();
    m_attempts.clear();
    m_pending.clear();
}

// ── Configuration ─────────────────────────────────────────────────────────

/*!
 * \brief EN: Sets the number of concurrent plugin slots.
 *        FR: Fixe le nombre d'emplacements de plugins concurrents.
 * \param n EN: Requested count, clamped to [1, 8]. / FR: Nombre demande, borne a [1, 8].
 */
void TaskScheduler::setMaxParallel(int n)
{
    const int clamped = qBound(1, n, 8);
    if (clamped == m_maxParallel)
        return;
    m_maxParallel = clamped;
    // EN: Raising the limit should take effect right away; lowering it merely
    //     stops new starts, it never kills a task already in flight.
    // FR: Augmenter la limite doit prendre effet tout de suite ; la baisser
    //     empeche seulement les nouveaux demarrages, sans jamais tuer une tache
    //     deja en vol.
    pump();
}

/*!
 * \brief EN: Sets the total attempts allowed per task.
 *        FR: Fixe le nombre total de tentatives autorisees par tache.
 * \param n EN: Attempts, clamped to [1, 5]; 1 disables retries.
 *          FR: Tentatives, bornees a [1, 5] ; 1 desactive les retries.
 */
void TaskScheduler::setMaxAttempts(int n)
{
    m_maxAttempts = qBound(1, n, 5);
}

/*!
 * \brief EN: Sets the wait applied before a retry.
 *        FR: Fixe l'attente appliquee avant un retry.
 * \param ms EN: Delay in milliseconds; negative values become 0.
 *           FR: Delai en millisecondes ; les valeurs negatives deviennent 0.
 */
void TaskScheduler::setRetryDelayMs(int ms)
{
    m_retryDelayMs = qMax(0, ms);
}

/*!
 * \brief EN: Pauses or resumes starting new tasks.
 *        FR: Suspend ou reprend le demarrage de nouvelles taches.
 * \param paused EN: True to pause. / FR: Vrai pour suspendre.
 */
void TaskScheduler::setPaused(bool paused)
{
    if (m_paused == paused)
        return;
    m_paused = paused;
    if (!m_paused)
        pump();
}

// ── Queue operations ──────────────────────────────────────────────────────

/*!
 * \brief EN: Queues one task and immediately tries to start work.
 *        FR: Met une tache en file et tente immediatement de demarrer du travail.
 * \param task EN: Task to queue. / FR: Tache a mettre en file.
 */
void TaskScheduler::enqueue(const BuildTask &task)
{
    m_pending.append(task);
    sortPending();
    emit pendingCountChanged();
    pump();
}

/*!
 * \brief EN: Queues a batch, sorting and pumping once for the whole batch.
 *        FR: Met un lot en file, trie et pompe une seule fois pour tout le lot.
 * \param tasks EN: Tasks to queue; an empty list returns immediately.
 *              FR: Taches a mettre en file ; une liste vide retourne immediatement.
 */
void TaskScheduler::enqueue(const QList<BuildTask> &tasks)
{
    if (tasks.isEmpty())
        return;
    m_pending.append(tasks);
    sortPending();
    emit pendingCountChanged();
    pump();
}

/*!
 * \brief EN: Orders the pending queue by descending priority.
 *        FR: Ordonne la file d'attente par priorite decroissante.
 */
void TaskScheduler::sortPending()
{
    // EN: stable_sort keeps FIFO order among tasks of equal priority.
    // FR: stable_sort conserve l'ordre FIFO entre taches de meme priorite.
    std::stable_sort(m_pending.begin(), m_pending.end(),
                     [](const BuildTask &a, const BuildTask &b) {
                         return static_cast<int>(a.priority) > static_cast<int>(b.priority);
                     });
}

/*!
 * \brief EN: Cancels a single task wherever it currently lives.
 *        FR: Annule une tache unique ou qu'elle se trouve.
 *
 * EN: Three cases, each producing exactly one result: pending (removed and
 *     reported as Cancelled), waiting on a retry timer (removed and reported),
 *     or running (the runner is asked to stop and will report itself).
 *
 * FR: Trois cas, chacun produisant exactement un resultat : en attente
 *     (retiree et rapportee Cancelled), en attente de retry (retiree et
 *     rapportee), ou en cours (le runner est invite a s'arreter et rapportera
 *     lui-meme).
 *
 * \param taskId EN: Identifier of the task to cancel. / FR: Identifiant de la tache a annuler.
 */
void TaskScheduler::cancelTask(const QString &taskId)
{
    // EN: Pending: drop it and report the cancellation ourselves, so the caller
    //     still receives exactly one result per enqueued task.
    // FR: En attente : la retirer et rapporter l'annulation nous-memes, pour
    //     que l'appelant recoive toujours exactement un resultat par tache mise
    //     en file.
    for (int i = 0; i < m_pending.size(); ++i) {
        if (m_pending.at(i).taskId == taskId) {
            const BuildTask task = m_pending.takeAt(i);
            emit pendingCountChanged();
            emitCancelledForPending(task);
            pump();
            return;
        }
    }

    // EN: Waiting on a retry timer: drop it from the set so the timer becomes a
    //     no-op, and report the cancellation now.
    // FR: En attente d'un minuteur de retry : la retirer de l'ensemble pour que
    //     le minuteur devienne sans effet, et rapporter l'annulation maintenant.
    if (m_retryPending.contains(taskId)) {
        const BuildTask waiting = m_retryPending.take(taskId);
        m_attempts.remove(taskId);
        ITaskRunner::Result result;
        result.taskId       = taskId;
        result.jobId        = waiting.jobId;
        result.status       = TaskStatus::Cancelled;
        result.errorMessage = QStringLiteral("Cancelled");
        emit taskFinished(result);
        pump();
        return;
    }

    // EN: Running: ask it to stop. Its own finished() will report Cancelled.
    // FR: En cours : lui demander de s'arreter. Son propre finished() rapportera
    //     Cancelled.
    if (ITaskRunner *runner = m_active.value(taskId, nullptr))
        runner->requestCancel();
}

/*!
 * \brief EN: Cancels every task of one job, leaving other jobs untouched.
 *        FR: Annule toutes les taches d'un job, sans toucher aux autres jobs.
 *
 * EN: The retry queue is swept too, otherwise a timer would resurrect a task
 *     the user just cancelled.
 *
 * FR: La file de retry est aussi balayee, sinon un minuteur ressusciterait une
 *     tache que l'utilisateur vient d'annuler.
 *
 * \param jobId EN: Identifier of the job to cancel. / FR: Identifiant du job a annuler.
 */
void TaskScheduler::cancelJob(const QString &jobId)
{
    // EN: Remove this job's pending tasks, leaving every other job's queue intact.
    // FR: Retirer les taches en attente de ce job, en laissant intacte la file
    //     de chaque autre job.
    QList<BuildTask> cancelled;
    for (int i = m_pending.size() - 1; i >= 0; --i) {
        if (m_pending.at(i).jobId == jobId)
            cancelled.prepend(m_pending.takeAt(i));
    }
    if (!cancelled.isEmpty())
        emit pendingCountChanged();

    // EN: Anything of this job waiting on a retry timer is dropped too, otherwise
    //     the timer would put a cancelled task back in the queue.
    // FR: Ce qui attend un minuteur de retry pour ce job est aussi supprime,
    //     sinon le minuteur remettrait une tache annulee dans la file.
    const QList<BuildTask> waiting = m_retryPending.values();
    for (const BuildTask &task : waiting) {
        if (task.jobId != jobId)
            continue;
        m_retryPending.remove(task.taskId);
        m_attempts.remove(task.taskId);
        ITaskRunner::Result result;
        result.taskId       = task.taskId;
        result.jobId        = jobId;
        result.status       = TaskStatus::Cancelled;
        result.errorMessage = QStringLiteral("Cancelled");
        emit taskFinished(result);
    }

    // EN: Ask only this job's runners to stop; the others keep going untouched.
    // FR: Demander l'arret uniquement aux runners de ce job ; les autres
    //     continuent sans etre touches.
    const QList<ITaskRunner*> runners = m_active.values();
    for (ITaskRunner *runner : runners) {
        if (runner && runner->task().jobId == jobId)
            runner->requestCancel();
    }

    for (const BuildTask &task : std::as_const(cancelled))
        emitCancelledForPending(task);

    pump();
}

/*!
 * \brief EN: Cancels everything and reports every queued task.
 *        FR: Annule tout et rapporte chaque tache mise en file.
 *
 * EN: The idle() emission here covers the case where the scheduler was
 *     already empty; otherwise the last runner to finish will emit it.
 *
 * FR: L'emission de idle() ici couvre le cas ou l'ordonnanceur etait deja
 *     vide ; sinon c'est le dernier runner a finir qui l'emettra.
 */
void TaskScheduler::cancelAll()
{
    const QList<BuildTask> cancelled = m_pending;
    m_pending.clear();
    if (!cancelled.isEmpty())
        emit pendingCountChanged();

    const QList<ITaskRunner*> runners = m_active.values();
    for (ITaskRunner *runner : runners) {
        if (runner)
            runner->requestCancel();
    }

    for (const BuildTask &task : cancelled)
        emitCancelledForPending(task);

    if (isIdle())
        emit idle();
}

/*!
 * \brief EN: Synthesises the result of a task that never ran.
 *        FR: Synthetise le resultat d'une tache qui n'a jamais tourne.
 *
 * EN: No runner was ever created for it, so nobody else will report it; the
 *     caller still needs one result to decrement its own pending counter.
 *
 * FR: Aucun runner n'a jamais ete cree pour elle, donc personne d'autre ne la
 *     rapportera ; l'appelant a tout de meme besoin d'un resultat pour
 *     decrementer son propre compteur de taches en attente.
 *
 * \param task EN: Pending task that was removed. / FR: Tache en attente qui a ete retiree.
 */
void TaskScheduler::emitCancelledForPending(const BuildTask &task)
{
    ITaskRunner::Result result;
    result.taskId       = task.taskId;
    result.jobId        = task.jobId;
    result.status       = TaskStatus::Cancelled;
    result.exitCode     = -1;
    result.errorMessage = QStringLiteral("Cancelled before it started");
    emit taskFinished(result);
}

// ── Scheduling ────────────────────────────────────────────────────────────

/*!
 * \brief EN: Finds the first pending task whose plugin is not already building.
 *        FR: Trouve la premiere tache en attente dont le plugin ne construit pas deja.
 * \return EN: Index in m_pending, or -1 when every task is blocked.
 *         FR: Indice dans m_pending, ou -1 quand chaque tache est bloquee.
 */
int TaskScheduler::indexOfNextRunnable() const
{
    for (int i = 0; i < m_pending.size(); ++i) {
        // EN: One version at a time per plugin. Skipping rather than stopping
        //     lets the next plugin start now instead of queueing behind this one.
        // FR: Une version a la fois par plugin. Sauter plutot que s'arreter
        //     permet au plugin suivant de demarrer maintenant au lieu de faire
        //     la queue derriere celui-ci.
        if (!m_activeJobs.contains(m_pending.at(i).jobId))
            return i;
    }
    return -1;
}

/*!
 * \brief EN: Starts as many runnable pending tasks as the limit allows.
 *        FR: Demarre autant de taches en attente executables que la limite le permet.
 *
 * EN: Iterative rather than recursive on purpose. A runner may finish inside
 *     start(), which would re-enter pump() through finished() -- with a naive
 *     implementation that recursion is unbounded. Here the nested call is a
 *     no-op and the outer loop simply continues with the newly freed slot.
 *
 * FR: Iteratif plutot que recursif a dessein. Un runner peut se terminer dans
 *     start(), ce qui reentrerait dans pump() via finished() -- avec une
 *     implementation naive, cette recursion serait non bornee. Ici, l'appel
 *     imbrique ne fait rien et la boucle externe continue simplement avec
 *     l'emplacement libere.
 */
void TaskScheduler::pump()
{
    if (m_pumping)
        return;                 // EN: A nested call: the running loop will pick it up. / FR: Appel imbrique : la boucle en cours le prendra en charge.

    m_pumping = true;

    bool startedAny = false;

    // EN: Loop rather than recurse: a runner may finish synchronously, which
    //     would otherwise nest pump() calls arbitrarily deep.
    // FR: Boucler plutot que d'entrer recursivement : un runner peut se terminer de facon
    //     synchrone, ce qui imbriquerait sinon les appels a pump() sans limite.
    while (!m_paused
           && !m_pending.isEmpty()
           && int(m_active.size()) < m_maxParallel)
    {
        // EN: Skip past tasks whose engine is busy instead of stalling the whole
        //     queue behind them: another version can start right now.
        // FR: Sauter les taches dont l'engine est occupe au lieu de bloquer
        //     toute la file derriere elles : une autre version peut demarrer
        //     tout de suite.
        const int index = indexOfNextRunnable();
        if (index < 0)
            break;

        const BuildTask task = m_pending.takeAt(index);
        emit pendingCountChanged();

        if (!m_factory) {
            ITaskRunner::Result result;
            result.taskId       = task.taskId;
            result.jobId        = task.jobId;
            result.status       = TaskStatus::Failed;
            result.errorMessage = QStringLiteral("No runner factory configured");
            emit taskFinished(result);
            continue;
        }

        ITaskRunner *runner = m_factory->createRunner(this);
        if (!runner) {
            ITaskRunner::Result result;
            result.taskId       = task.taskId;
            result.jobId        = task.jobId;
            result.status       = TaskStatus::Failed;
            result.errorMessage = QStringLiteral("Runner could not be created");
            emit taskFinished(result);
            continue;
        }

        m_active.insert(task.taskId, runner);
        m_activeJobs.insert(task.jobId);   // EN: The slot now belongs to this plugin. / FR: L'emplacement appartient desormais a ce plugin.
        m_attempts[task.taskId] += 1;
        startedAny = true;

        connect(runner, &ITaskRunner::progress, this, &TaskScheduler::taskProgress);
        connect(runner, &ITaskRunner::logLine,  this, &TaskScheduler::taskLog);
        connect(runner, &ITaskRunner::finished, this,
                [this, runner](const ITaskRunner::Result &result) {
                    onRunnerFinished(runner, result);
                });

        emit taskStarted(task);
        runner->start(task);
    }

    m_pumping = false;

    if (startedAny)
        emit activeCountChanged();

    if (isIdle())
        emit idle();
}

/*!
 * \brief EN: Decides whether a failed task deserves another attempt.
 *        FR: Decide si une tache en echec merite une nouvelle tentative.
 *
 * EN: Two gates: the failure must be flagged retryable (BuildRules contention
 *     only), and the attempt counter must still be below the limit. A delayed
 *     retry parks the task in m_retryPending so it can be cancelled while the
 *     timer runs.
 *
 * FR: Deux conditions : l'echec doit etre marque retryable (contention
 *     BuildRules uniquement), et le compteur de tentatives doit rester sous la
 *     limite. Un retry differe gare la tache dans m_retryPending pour qu'elle
 *     puisse etre annulee pendant que le minuteur court.
 *
 * \param task EN: Task that failed. / FR: Tache qui a echoue.
 * \param result EN: Its failure result. / FR: Son resultat d'echec.
 * \return EN: True when the task was replayed. / FR: Vrai quand la tache a ete rejouee.
 */
bool TaskScheduler::scheduleRetry(const BuildTask &task,
                                 const ITaskRunner::Result &result)
{
    if (!result.retryable || m_maxAttempts <= 1)
        return false;
    if (m_attempts.value(task.taskId) >= m_maxAttempts)
        return false;

    emit taskLog(task.taskId, LogLevel::Warning,
                 QStringLiteral("Another build was holding UnrealBuildTool's "
                                "shared rules files. Retrying (attempt %1 of %2).")
                     .arg(m_attempts.value(task.taskId) + 1)
                     .arg(m_maxAttempts));

    // EN: Going straight back in would re-enter the window this task just lost.
    // FR: Reentrer immediatement ferait revenir la tache dans la fenetre qu'elle
    //     vient de perdre.
    if (m_retryDelayMs <= 0) {
        m_pending.append(task);
        sortPending();
        emit pendingCountChanged();
        return true;
    }

    m_retryPending.insert(task.taskId, task);
    QTimer::singleShot(m_retryDelayMs, this, [this, task] {
        // EN: A cancellation while the timer was pending wins: the task was
        //     already reported as Cancelled, so it must not come back to life.
        // FR: Une annulation pendant l'attente du minuteur prime : la tache a
        //     deja ete rapportee Cancelled, elle ne doit pas revenir a la vie.
        if (m_retryPending.remove(task.taskId) == 0)
            return;
        enqueue(task);
    });
    return true;
}

/*!
 * \brief EN: Handles a runner's finished() signal.
 *        FR: Traite le signal finished() d'un runner.
 *
 * EN: Order matters: the plugin slot and the active entry are released
 *     *before* pumping, so the freed capacity is visible to the same pass and
 *     a sibling version can start without waiting for another event.
 *
 * FR: L'ordre compte : l'emplacement du plugin et l'entree active sont liberes
 *     *avant* de pomper, pour que la capacite liberee soit visible dans la
 *     meme passe et qu'une version voisine puisse demarrer sans attendre un
 *     autre evenement.
 *
 * \param runner EN: Runner that emitted finished(). / FR: Runner qui a emis finished().
 * \param result EN: Result it reported. / FR: Resultat qu'il a rapporte.
 */
void TaskScheduler::onRunnerFinished(ITaskRunner *runner, const ITaskRunner::Result &result)
{
    // EN: The task is needed after the runner is gone, for a possible retry.
    // FR: La tache est necessaire apres la disparition du runner, pour un
    //     eventuel retry.
    const BuildTask task = runner ? runner->task() : BuildTask{};

    // EN: Free the plugin's slot before re-pumping, so its next version -- or the
    //     next plugin waiting -- can start in the very same pass.
    // FR: Liberer l'emplacement du plugin avant de relancer la pompe, pour que
    //     sa version suivante -- ou le plugin suivant en attente -- puisse
    //     demarrer dans la meme passe.
    m_activeJobs.remove(result.jobId);

    // EN: Remove before re-pumping so the freed slot is visible to the loop.
    // FR: Retirer avant de relancer la pompe pour que l'emplacement libere soit
    //     visible par la boucle.
    m_active.remove(result.taskId);

    if (runner) {
        runner->disconnect(this);
        runner->deleteLater();
    }

    emit activeCountChanged();

    // EN: A lost race is not a result: replay the task instead of telling the
    //     user their plugin failed to build when it never got to try.
    // FR: Une course perdue n'est pas un resultat : rejouer la tache au lieu de
    //     dire a l'utilisateur que son plugin a echoue alors qu'il n'a jamais
    //     pu essayer.
    if (runner && scheduleRetry(task, result)) {
        pump();
        return;
    }

    m_attempts.remove(result.taskId);
    emit taskFinished(result);

    pump();
}

// ── Introspection ─────────────────────────────────────────────────────────

/*!
 * \brief EN: Returns a snapshot of the running tasks.
 *        FR: Renvoie un instantane des taches en cours.
 * \return EN: One BuildTask per live runner. / FR: Un BuildTask par runner actif.
 */
QList<BuildTask> TaskScheduler::activeTasks() const
{
    QList<BuildTask> out;
    out.reserve(int(m_active.size()));
    for (ITaskRunner *runner : m_active) {
        if (runner)
            out.append(runner->task());
    }
    return out;
}

/*!
 * \brief EN: Counts queued plus running tasks of one job.
 *        FR: Compte les taches en attente et en cours d'un job.
 *
 * EN: Used by the UI to decide whether a job is still active. Tasks parked on
 *     a retry timer are intentionally not counted: the job has no live work.
 *
 * FR: Utilise par l'UI pour savoir si un job est encore actif. Les taches
 *     garees sur un minuteur de retry ne sont volontairement pas comptees : le
 *     job n'a pas de travail vivant.
 *
 * \param jobId EN: Job to inspect. / FR: Job a inspecter.
 * \return EN: Number of matching tasks. / FR: Nombre de taches correspondantes.
 */
int TaskScheduler::taskCountForJob(const QString &jobId) const
{
    int n = 0;
    for (const BuildTask &t : m_pending)
        if (t.jobId == jobId) ++n;
    for (ITaskRunner *runner : m_active)
        if (runner && runner->task().jobId == jobId) ++n;
    return n;
}

} // namespace pb
