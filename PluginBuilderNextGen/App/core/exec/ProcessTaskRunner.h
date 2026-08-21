// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "ITaskRunner.h"

#include <QProcess>
#include <QTimer>

namespace pb {

class IArchiver;
class PostBuildPipeline;

/*!
 * \brief Runs one build task for real: UAT, then the packaging pipeline.
 *
 * EN: Each instance owns its own QProcess, its own archiver and its own
 *     pipeline. Nothing is shared with a sibling runner, which is what lets
 *     several of them execute at the same time with no locking and no risk
 *     of one task's output being attributed to another. The previous design
 *     kept a single QProcess and a single "current task" member on the
 *     runner, which made real parallelism impossible.
 *
 *     Cancellation is a first-class outcome, not a failure. A cancelled UAT
 *     exits with a non-zero code exactly like a broken build, so the request
 *     flag is what tells them apart: the result carries TaskStatus::Cancelled
 *     and the user can see the difference between "I stopped this" and
 *     "this is broken".
 *
 *     Termination is graceful first: terminate(), then kill() after a grace
 *     period, so UAT gets a chance to clean up its own child compilers
 *     instead of leaving orphaned processes behind.
 *
 * FR: Chaque instance possede son propre QProcess, son propre archiveur et
 *     son propre pipeline. Rien n est partage avec un runner voisin, ce qui
 *     permet d en executer plusieurs simultanement sans verrou et sans risque
 *     qu une sortie soit attribuee a la mauvaise tache. La conception
 *     precedente gardait un unique QProcess et un unique membre "tache
 *     courante", ce qui rendait le parallelisme reel impossible.
 *
 *     L annulation est un resultat a part entiere, pas un echec. Un UAT
 *     annule sort avec un code non nul exactement comme un build casse : le
 *     drapeau de demande est ce qui les distingue. Le resultat porte
 *     TaskStatus::Cancelled et l utilisateur voit la difference entre "je
 *     l ai arrete" et "c est casse".
 *
 *     L arret est d abord courtois : terminate(), puis kill() apres un delai
 *     de grace, pour qu UAT ait l occasion de nettoyer ses propres
 *     compilateurs enfants au lieu de laisser des processus orphelins.
 */
class ProcessTaskRunner : public ITaskRunner
{
    Q_OBJECT

public:
    explicit ProcessTaskRunner(QObject *parent = nullptr);
    ~ProcessTaskRunner() override;

    void start(const BuildTask &task) override;
    void requestCancel() override;

    bool      isRunning() const override;
    BuildTask task()      const override { return m_task; }

    //! Extra arguments appended to every UAT invocation of this runner.
    void setExtraArguments(const QStringList &args) { m_extraArguments = args; }

    //! Milliseconds between terminate() and the forceful kill(). Default 5000.
    void setGracePeriodMs(int ms) { m_gracePeriodMs = ms; }

private slots:
    void onReadyRead();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);

private:
    void startPostBuild();
    void emitResult(TaskStatus status, int exitCode,
                    const QString &error, const QString &producedPath = {});

    /*!
     * rief Map a raw UBT percentage into the 0-85 band reserved for building.
     *
     * EN: UAT restarts its [X/Y] counter for every platform it compiles, so
     *     feeding the raw value straight through made the bar climb to the
     *     top, drop back to zero and climb again -- once per platform. Useless
     *     as an indication of how far along the build is.
     *
     *     Each restart is counted as a completed cycle and the fraction is
     *     spread over the number of target platforms. The result is also
     *     clamped so it can never move backwards: a progress bar that
     *     retreats is worse than one that pauses.
     *
     * FR: UAT redemarre son compteur [X/Y] pour chaque plateforme compilee, si
     *     bien que transmettre la valeur brute faisait monter la barre jusqu
     *     en haut, retomber a zero et remonter -- une fois par plateforme.
     *     Inutilisable pour savoir ou en est le build.
     *
     *     Chaque redemarrage est compte comme un cycle acheve et la fraction
     *     est repartie sur le nombre de plateformes visees. Le resultat est en
     *     outre borne pour ne jamais reculer : une barre qui recule est pire
     *     qu une barre qui marque une pause.
     */
    void reportBuildProgress(int percent);

    //! Set when UAT reported a lost race over the shared BuildRules files.
    bool m_sawContention   { false };

    int m_lastRawPercent   { -1 };
    int m_completedCycles  { 0 };
    int m_highestProgress  { 0 };

    QProcess          *m_process  { nullptr };
    IArchiver         *m_archiver { nullptr };
    PostBuildPipeline *m_pipeline { nullptr };

    BuildTask   m_task;
    QStringList m_extraArguments;
    QTimer      m_killTimer;

    int  m_gracePeriodMs   { 5000 };
    bool m_cancelRequested { false };
    bool m_resultEmitted   { false };
    bool m_sawErrorLine    { false };
};

/*!
 * \brief Produces ProcessTaskRunners for the scheduler.
 */
class ProcessTaskRunnerFactory : public ITaskRunnerFactory
{
public:
    ITaskRunner *createRunner(QObject *parent) override;

    //! Applied to every runner created afterwards.
    void setExtraArguments(const QStringList &args) { m_extraArguments = args; }

private:
    QStringList m_extraArguments;
};

} // namespace pb
