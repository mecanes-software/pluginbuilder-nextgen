// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/exec/ITaskRunner.h"

#include <QQueue>
#include <QTimer>

/*!
 * \file FakeTaskRunner.h
 * \brief Test double replacing the real UAT process.
 *
 * EN: This is the seam that makes the scheduler testable. It behaves like a
 *     runner -- it starts, reports progress, and finishes exactly once -- but
 *     never spawns anything. The outcome and the delay of each task are
 *     scripted by the test, so concurrency limits, priority ordering and
 *     cancellation can be asserted deterministically in milliseconds instead
 *     of by launching real Unreal builds that take minutes.
 *
 * FR: C'est la couture qui rend le scheduler testable. Il se comporte comme un
 *     runner -- il demarre, remonte de la progression et se termine
 *     exactement une fois -- mais ne lance jamais rien. Le resultat et le
 *     delai de chaque tache sont scriptes par le test, ce qui permet de
 *     verifier de facon deterministe, en millisecondes, les limites de
 *     parallelisme, l'ordre de priorite et l'annulation, plutot qu'en lancant
 *     de vrais builds Unreal de plusieurs minutes.
 */
class FakeTaskRunner : public pb::ITaskRunner
{
    Q_OBJECT

public:
    /*!
     * \brief What a fake run should do.
     */
    struct Script {
        int             durationMs { 0 };  //!< 0 = finish on the next event-loop turn.
        pb::TaskStatus  outcome    { pb::TaskStatus::Succeeded };
        int             exitCode   { 0 };
        //! Report the failure as a lost race the scheduler may replay.
        bool            retryable  { false };
    };

    explicit FakeTaskRunner(Script script, QObject *parent = nullptr)
        : pb::ITaskRunner(parent)
        , m_script(script)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &FakeTaskRunner::complete);
    }

    void start(const pb::BuildTask &task) override
    {
        m_task    = task;
        m_running = true;
        emit progress(m_task.taskId, 0);
        m_timer.start(m_script.durationMs);
    }

    void requestCancel() override
    {
        if (!m_running)
            return;
        m_cancelRequested = true;
        m_timer.stop();
        // Mirror the real runner: cancellation resolves on the next turn,
        // never synchronously inside the caller's stack frame.
        QTimer::singleShot(0, this, &FakeTaskRunner::complete);
    }

    bool           isRunning() const override { return m_running; }
    pb::BuildTask  task()      const override { return m_task; }

    //! Number of runners created so far, across all instances.
    static int liveCount() { return s_liveCount; }

private slots:
    void complete()
    {
        if (!m_running)
            return;               // finished() must be emitted exactly once.
        m_running = false;

        pb::ITaskRunner::Result result;
        result.taskId   = m_task.taskId;
        result.jobId    = m_task.jobId;
        result.status   = m_cancelRequested ? pb::TaskStatus::Cancelled
                                            : m_script.outcome;
        result.exitCode = m_cancelRequested ? -1 : m_script.exitCode;
        result.retryable = !m_cancelRequested
                        && m_script.retryable
                        && m_script.outcome == pb::TaskStatus::Failed;
        if (m_cancelRequested)
            result.errorMessage = QStringLiteral("Cancelled by user");

        emit finished(result);
    }

private:
    static inline int s_liveCount = 0;

    Script        m_script;
    pb::BuildTask m_task;
    QTimer        m_timer;
    bool          m_running         { false };
    bool          m_cancelRequested { false };
};

/*!
 * \brief Hands out FakeTaskRunners, optionally scripting each one differently.
 */
class FakeTaskRunnerFactory : public pb::ITaskRunnerFactory
{
public:
    explicit FakeTaskRunnerFactory(FakeTaskRunner::Script defaultScript = {})
        : m_default(defaultScript) {}

    //! Queue a script consumed by the next createRunner() call.
    void pushScript(const FakeTaskRunner::Script &s) { m_scripts.enqueue(s); }

    //! Force every runner created from now on to use \a s.
    void setDefaultScript(const FakeTaskRunner::Script &s) { m_default = s; }

    int createdCount() const { return m_created; }

    pb::ITaskRunner *createRunner(QObject *parent) override
    {
        ++m_created;
        const FakeTaskRunner::Script s =
            m_scripts.isEmpty() ? m_default : m_scripts.dequeue();
        return new FakeTaskRunner(s, parent);
    }

private:
    FakeTaskRunner::Script            m_default;
    QQueue<FakeTaskRunner::Script>    m_scripts;
    int                               m_created { 0 };
};
