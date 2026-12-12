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
     *
     * EN: Scripts the outcome and timing of one fake build.
     * FR: Scripte le resultat et la duree d'un build factice.
     */
    struct Script {
        //! EN: 0 = finish on the next event-loop turn.
        //! FR: 0 = se termine au prochain tour de boucle d'evenements.
        int             durationMs { 0 };
        pb::TaskStatus  outcome    { pb::TaskStatus::Succeeded };
        int             exitCode   { 0 };
        //! EN: Report the failure as a lost race the scheduler may replay.
        //! FR: Signale l'echec comme une course perdue que le scheduler peut rejouer.
        bool            retryable  { false };
    };

    explicit FakeTaskRunner(Script script, QObject *parent = nullptr)
        : pb::ITaskRunner(parent)
        , m_script(script)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &FakeTaskRunner::complete);
    }

    // EN: Start the scripted run: report 0% and arm the timer.
    // FR: Demarre la passe scriptee : signale 0 % et arme la minuterie.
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
        // EN: Mirror the real runner: cancellation resolves on the next turn,
        // EN: never synchronously inside the caller's stack frame.
        // FR: Imite le vrai runner : l'annulation se resout au tour suivant,
        // FR: jamais de facon synchrone dans la pile de l'appelant.
        QTimer::singleShot(0, this, &FakeTaskRunner::complete);
    }

    // EN: isRunning() and task() mirror the real runner's observable state.
    // FR: isRunning() et task() refletent l'etat observable du vrai runner.
    bool           isRunning() const override { return m_running; }
    pb::BuildTask  task()      const override { return m_task; }

    //! EN: Number of runners created so far, across all instances.
    //! FR: Nombre de runners crees jusqu'ici, toutes instances confondues.
    static int liveCount() { return s_liveCount; }

private slots:
    // EN: Resolve the scripted run exactly once, as Cancelled when asked.
    // FR: Resout la passe scriptee exactement une fois, en Cancelled si demande.
    void complete()
    {
        if (!m_running)
            // EN: finished() must be emitted exactly once.
            // FR: finished() doit etre emis exactement une fois.
            return;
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
 *
 * EN: Stands in for the real runner factory, so the scheduler never spawns UAT.
 * FR: Remplace la fabrique de runners reelle : le scheduler ne lance jamais UAT.
 */
class FakeTaskRunnerFactory : public pb::ITaskRunnerFactory
{
public:
    explicit FakeTaskRunnerFactory(FakeTaskRunner::Script defaultScript = {})
        : m_default(defaultScript) {}

    //! EN: Queue a script consumed by the next createRunner() call.
    //! FR: Met en file un script consomme par le prochain createRunner().
    void pushScript(const FakeTaskRunner::Script &s) { m_scripts.enqueue(s); }

    //! EN: Force every runner created from now on to use \a s.
    //! FR: Force chaque runner cree desormais a utiliser \a s.
    void setDefaultScript(const FakeTaskRunner::Script &s) { m_default = s; }

    //! EN: Number of runners handed out, used to assert replays.
    //! FR: Nombre de runners distribues, utilise pour verifier les rejeux.
    int createdCount() const { return m_created; }

    // EN: Create a runner, consuming a queued script before falling back to the default.
    // FR: Cree un runner en consommant un script en file, puis le script par defaut.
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
