// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTask.h"

#include <QObject>

namespace pb {

/*!
 * \brief Abstract executor for exactly one BuildTask.
 *
 * EN: A runner owns its task and its process. It never shares mutable state
 *     with another runner, which is precisely what allows several of them to
 *     execute at the same time without any locking. Every signal carries the
 *     `taskId`, so a listener can always tell which of the concurrent builds
 *     a line of output belongs to.
 *
 *     The interface exists so the scheduler can be tested. `ProcessTaskRunner`
 *     spawns UAT for real; `FakeTaskRunner` (in tests/) completes on a timer.
 *     Without that seam, concurrency, cancellation and ordering behaviour
 *     could only be verified by launching real Unreal builds.
 *
 * FR: Un runner possede sa tache et son processus. Il ne partage aucun etat
 *     mutable avec un autre runner, ce qui est exactement ce qui permet d'en
 *     executer plusieurs simultanement sans verrou. Chaque signal transporte
 *     le `taskId`, de sorte qu'un auditeur sait toujours a quel build
 *     concurrent appartient une ligne de sortie.
 *
 *     L'interface existe pour rendre le scheduler testable.
 *     `ProcessTaskRunner` lance reellement UAT ; `FakeTaskRunner` (dans
 *     tests/) se termine sur un timer. Sans cette couture, le parallelisme,
 *     l'annulation et l'ordonnancement ne seraient verifiables qu'en lancant
 *     de vrais builds Unreal.
 */
class ITaskRunner : public QObject
{
    Q_OBJECT

public:
    /*!
     * \brief Outcome of a finished task.
     */
    struct Result {
        QString    taskId;
        QString    jobId;
        TaskStatus status { TaskStatus::Failed };
        int        exitCode { -1 };
        QString    errorMessage;   //!< Filled for Failed / Cancelled outcomes.
        QString    producedPath;   //!< Package directory or archive, when successful.

        /*!
         * \brief The build lost a race, rather than being broken.
         *
         * EN: For an installed engine, UnrealBuildTool compiles its rules
         *     assembly into %LOCALAPPDATA%\UnrealEngine\Intermediate\Build\
         *     BuildRules -- a path carrying neither the engine version nor a
         *     build id, so every concurrent build on the machine shares it.
         *     Two builds entering that window together fight over the file and
         *     the loser dies with ExitCode 6 within seconds.
         *
         *     Nothing is wrong with the plugin, so the scheduler runs the task
         *     again instead of reporting a failure the user cannot act on.
         *
         * FR: Pour un engine installe, UnrealBuildTool compile son assembly de
         *     regles dans %LOCALAPPDATA%\UnrealEngine\Intermediate\Build\
         *     BuildRules -- un chemin qui ne porte ni la version de l engine ni
         *     d identifiant de build : tous les builds simultanes de la machine
         *     le partagent. Deux builds qui entrent ensemble dans cette fenetre
         *     se disputent le fichier et le perdant meurt en ExitCode 6 au bout
         *     de quelques secondes.
         *
         *     Le plugin n y est pour rien : l ordonnanceur rejoue la tache au
         *     lieu de rapporter un echec sur lequel l utilisateur ne peut rien.
         */
        bool retryable { false };

        bool succeeded() const { return status == TaskStatus::Succeeded; }
    };

    explicit ITaskRunner(QObject *parent = nullptr) : QObject(parent) {}
    ~ITaskRunner() override = default;

    //! Begin executing \a task. Must emit finished() exactly once, eventually.
    virtual void start(const BuildTask &task) = 0;

    /*!
     * \brief Ask the task to stop.
     *
     * Implementations must distinguish a cancellation from a failure: a
     * killed process exits with a non-zero code, but the resulting Result
     * must carry TaskStatus::Cancelled, never TaskStatus::Failed.
     */
    virtual void requestCancel() = 0;

    virtual bool      isRunning() const = 0;
    virtual BuildTask task()      const = 0;

signals:
    //! Progress in percent, 0-100.
    void progress(const QString &taskId, int percent);

    //! One line of output, already classified.
    void logLine(const QString &taskId, pb::LogLevel level, const QString &message);

    //! Emitted exactly once per task, whatever the outcome.
    void finished(const pb::ITaskRunner::Result &result);
};

/*!
 * \brief Creates runners for the scheduler.
 *
 * Injected at construction so tests can swap in fake runners.
 */
class ITaskRunnerFactory
{
public:
    virtual ~ITaskRunnerFactory() = default;

    //! Create a runner. Ownership is transferred to the caller.
    virtual ITaskRunner *createRunner(QObject *parent) = 0;
};

} // namespace pb

Q_DECLARE_METATYPE(pb::ITaskRunner::Result)
