// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "JobExecution.h"

namespace pb {
namespace {

bool isTerminal(TaskStatus s)
{
    return s == TaskStatus::Succeeded
        || s == TaskStatus::Failed
        || s == TaskStatus::Cancelled;
}

} // namespace

JobExecution::JobExecution(QString jobId)
    : m_jobId(std::move(jobId))
{
}

void JobExecution::addTask(const QString &taskId)
{
    if (taskId.isEmpty() || m_tasks.contains(taskId))
        return;
    m_tasks.insert(taskId, TaskState{});
    m_order.append(taskId);
}

void JobExecution::setTaskProgress(const QString &taskId, int percent)
{
    auto it = m_tasks.find(taskId);
    if (it == m_tasks.end())
        return;

    // Ignore updates once the task is done: a late line arriving after the
    // process exited must not drag the bar back down.
    if (isTerminal(it->status))
        return;

    it->started  = true;
    it->status   = TaskStatus::Running;
    it->progress = qBound(0, percent, 100);
}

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

int JobExecution::finishedTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (isTerminal(t.status)) ++n;
    return n;
}

int JobExecution::succeededTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Succeeded) ++n;
    return n;
}

int JobExecution::failedTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Failed) ++n;
    return n;
}

int JobExecution::cancelledTasks() const
{
    int n = 0;
    for (const TaskState &t : m_tasks)
        if (t.status == TaskStatus::Cancelled) ++n;
    return n;
}

bool JobExecution::isComplete() const
{
    if (m_tasks.isEmpty())
        return false;
    return finishedTasks() == totalTasks();
}

JobStatus JobExecution::status() const
{
    if (m_tasks.isEmpty())
        return JobStatus::Queued;

    if (!isComplete()) {
        // Anything started at all means the job is under way.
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
