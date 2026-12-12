// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "TaskScheduler.h"

#include <QTimer>

#include <algorithm>

namespace pb {

TaskScheduler::TaskScheduler(ITaskRunnerFactory *factory, QObject *parent)
    : QObject(parent)
    , m_factory(factory)
{
}

TaskScheduler::~TaskScheduler()
{
    // Detach from the runners first: their finished() must not re-enter a
    // half-destroyed scheduler.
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

void TaskScheduler::setMaxParallel(int n)
{
    const int clamped = qBound(1, n, 8);
    if (clamped == m_maxParallel)
        return;
    m_maxParallel = clamped;
    // Raising the limit should take effect right away; lowering it merely
    // stops new starts, it never kills a task already in flight.
    pump();
}

void TaskScheduler::setMaxAttempts(int n)
{
    m_maxAttempts = qBound(1, n, 5);
}

void TaskScheduler::setRetryDelayMs(int ms)
{
    m_retryDelayMs = qMax(0, ms);
}

void TaskScheduler::setPaused(bool paused)
{
    if (m_paused == paused)
        return;
    m_paused = paused;
    if (!m_paused)
        pump();
}

// ── Queue operations ──────────────────────────────────────────────────────

void TaskScheduler::enqueue(const BuildTask &task)
{
    m_pending.append(task);
    sortPending();
    emit pendingCountChanged();
    pump();
}

void TaskScheduler::enqueue(const QList<BuildTask> &tasks)
{
    if (tasks.isEmpty())
        return;
    m_pending.append(tasks);
    sortPending();
    emit pendingCountChanged();
    pump();
}

void TaskScheduler::sortPending()
{
    // stable_sort keeps FIFO order among tasks of equal priority.
    std::stable_sort(m_pending.begin(), m_pending.end(),
                     [](const BuildTask &a, const BuildTask &b) {
                         return static_cast<int>(a.priority) > static_cast<int>(b.priority);
                     });
}

void TaskScheduler::cancelTask(const QString &taskId)
{
    // Pending: drop it and report the cancellation ourselves, so the caller
    // still receives exactly one result per enqueued task.
    for (int i = 0; i < m_pending.size(); ++i) {
        if (m_pending.at(i).taskId == taskId) {
            const BuildTask task = m_pending.takeAt(i);
            emit pendingCountChanged();
            emitCancelledForPending(task);
            pump();
            return;
        }
    }

    // Waiting on a retry timer: drop it from the set so the timer becomes a
    // no-op, and report the cancellation now.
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

    // Running: ask it to stop. Its own finished() will report Cancelled.
    if (ITaskRunner *runner = m_active.value(taskId, nullptr))
        runner->requestCancel();
}

void TaskScheduler::cancelJob(const QString &jobId)
{
    // Remove this job's pending tasks, leaving every other job's queue intact.
    QList<BuildTask> cancelled;
    for (int i = m_pending.size() - 1; i >= 0; --i) {
        if (m_pending.at(i).jobId == jobId)
            cancelled.prepend(m_pending.takeAt(i));
    }
    if (!cancelled.isEmpty())
        emit pendingCountChanged();

    // Anything of this job waiting on a retry timer is dropped too, otherwise
    // the timer would put a cancelled task back in the queue.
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

    // Ask only this job's runners to stop; the others keep going untouched.
    const QList<ITaskRunner*> runners = m_active.values();
    for (ITaskRunner *runner : runners) {
        if (runner && runner->task().jobId == jobId)
            runner->requestCancel();
    }

    for (const BuildTask &task : std::as_const(cancelled))
        emitCancelledForPending(task);

    pump();
}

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

int TaskScheduler::indexOfNextRunnable() const
{
    for (int i = 0; i < m_pending.size(); ++i) {
        // One version at a time per plugin. Skipping rather than stopping
        // lets the next plugin start now instead of queueing behind this one.
        if (!m_activeJobs.contains(m_pending.at(i).jobId))
            return i;
    }
    return -1;
}

void TaskScheduler::pump()
{
    if (m_pumping)
        return;                 // A nested call: the running loop will pick it up.

    m_pumping = true;

    bool startedAny = false;

    // Loop rather than recurse: a runner may finish synchronously, which
    // would otherwise nest pump() calls arbitrarily deep.
    while (!m_paused
           && !m_pending.isEmpty()
           && int(m_active.size()) < m_maxParallel)
    {
        // Skip past tasks whose engine is busy instead of stalling the whole
        // queue behind them: another version can start right now.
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
        m_activeJobs.insert(task.jobId);   // The slot now belongs to this plugin.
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

    // Going straight back in would re-enter the window this task just lost.
    if (m_retryDelayMs <= 0) {
        m_pending.append(task);
        sortPending();
        emit pendingCountChanged();
        return true;
    }

    m_retryPending.insert(task.taskId, task);
    QTimer::singleShot(m_retryDelayMs, this, [this, task] {
        // A cancellation while the timer was pending wins: the task was
        // already reported as Cancelled, so it must not come back to life.
        if (m_retryPending.remove(task.taskId) == 0)
            return;
        enqueue(task);
    });
    return true;
}

void TaskScheduler::onRunnerFinished(ITaskRunner *runner, const ITaskRunner::Result &result)
{
    // The task is needed after the runner is gone, for a possible retry.
    const BuildTask task = runner ? runner->task() : BuildTask{};

    // Free the plugin's slot before re-pumping, so its next version -- or the
    // next plugin waiting -- can start in the very same pass.
    m_activeJobs.remove(result.jobId);

    // Remove before re-pumping so the freed slot is visible to the loop.
    m_active.remove(result.taskId);

    if (runner) {
        runner->disconnect(this);
        runner->deleteLater();
    }

    emit activeCountChanged();

    // A lost race is not a result: replay the task instead of telling the
    // user their plugin failed to build when it never got to try.
    if (runner && scheduleRetry(task, result)) {
        pump();
        return;
    }

    m_attempts.remove(result.taskId);
    emit taskFinished(result);

    pump();
}

// ── Introspection ─────────────────────────────────────────────────────────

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
