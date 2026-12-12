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
     * \brief EN: Outcome of a finished task.
     *        FR: Resultat d'une tache terminee.
     */
    struct Result {
        QString    taskId;          ///< EN: Task that produced this result. / FR: Tache qui a produit ce resultat.
        QString    jobId;           ///< EN: Owning job, used to free its schedule slot. / FR: Job proprietaire, utilise pour liberer son emplacement.
        TaskStatus status { TaskStatus::Failed };  ///< EN: Terminal status of the task. / FR: Statut terminal de la tache.
        int        exitCode { -1 };                ///< EN: Process exit code; -1 when no process ran. / FR: Code de sortie du processus ; -1 si aucun processus n'a tourne.
        QString    errorMessage;   ///< EN: Filled for Failed / Cancelled outcomes. / FR: Renseigne pour les resultats Failed / Cancelled.
        QString    producedPath;   ///< EN: Package directory or archive, when successful. / FR: Dossier du package ou archive, en cas de succes.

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

        /// EN: Convenience predicate: true only for TaskStatus::Succeeded.
        /// FR: Predicat de commodite : vrai seulement pour TaskStatus::Succeeded.
        bool succeeded() const { return status == TaskStatus::Succeeded; }
    };

    /// EN: Constructs a runner with no task attached. / FR: Construit un runner sans tache attachee.
    explicit ITaskRunner(QObject *parent = nullptr) : QObject(parent) {}
    /// EN: Virtual destructor: runners are deleted through this interface.
    /// FR: Destructeur virtuel : les runners sont supprimes via cette interface.
    ~ITaskRunner() override = default;

    /// EN: Begin executing \a task. Must emit finished() exactly once, eventually.
    /// FR: Demarre l'execution de \a task. Doit emettre finished() exactement une fois, a terme.
    virtual void start(const BuildTask &task) = 0;

    /*!
     * \brief EN: Ask the task to stop.
     *        FR: Demande a la tache de s'arreter.
     *
     * EN: Implementations must distinguish a cancellation from a failure: a
     *     killed process exits with a non-zero code, but the resulting Result
     *     must carry TaskStatus::Cancelled, never TaskStatus::Failed.
     *
     * FR: Les implementations doivent distinguer une annulation d'un echec :
     *     un processus tue sort avec un code non nul, mais le Result produit
     *     doit porter TaskStatus::Cancelled, jamais TaskStatus::Failed.
     *
     * EN: Safe to call when nothing is running; it must still produce exactly
     *     one finished() with Cancelled.
     * FR: Appelable sans execution en cours ; cela doit tout de meme produire
     *     exactement un finished() avec Cancelled.
     */
    virtual void requestCancel() = 0;

    /// EN: True while a process or post-build step is still active.
    /// FR: Vrai tant qu'un processus ou une etape post-build est actif.
    virtual bool      isRunning() const = 0;
    /// EN: Copy of the task this runner currently owns.
    /// FR: Copie de la tache que ce runner possede actuellement.
    virtual BuildTask task()      const = 0;

signals:
    /// EN: Progress in percent, 0-100.
    /// FR: Avancement en pourcentage, 0-100.
    void progress(const QString &taskId, int percent);

    /// EN: One line of output, already classified.
    /// FR: Une ligne de sortie, deja classee.
    void logLine(const QString &taskId, pb::LogLevel level, const QString &message);

    /// EN: Emitted exactly once per task, whatever the outcome.
    /// FR: Emis exactement une fois par tache, quel que soit le resultat.
    void finished(const pb::ITaskRunner::Result &result);
};

/*!
 * \brief EN: Creates runners for the scheduler.
 *        FR: Cree les runners pour l'ordonnanceur.
 *
 * EN: Injected at construction so tests can swap in fake runners.
 *
 * FR: Injectee a la construction pour que les tests puissent fournir de faux
 *     runners.
 */
class ITaskRunnerFactory
{
public:
    /// EN: Virtual destructor for polymorphic deletion. / FR: Destructeur virtuel pour suppression polymorphe.
    virtual ~ITaskRunnerFactory() = default;

    /// EN: Create a runner. Ownership is transferred to the caller.
    /// FR: Cree un runner. La propriete est transferee a l'appelant.
    virtual ITaskRunner *createRunner(QObject *parent) = 0;
};

} // namespace pb

/// EN: Lets Result travel through queued signals and QVariant-based storage.
/// FR: Permet a Result de circuler dans des signaux en file et un stockage QVariant.
Q_DECLARE_METATYPE(pb::ITaskRunner::Result)
