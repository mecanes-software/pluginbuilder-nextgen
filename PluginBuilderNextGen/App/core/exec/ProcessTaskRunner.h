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
    /*!
     * \brief EN: Creates the runner and its private QProcess/pipeline.
     *        FR: Cree le runner ainsi que son QProcess et son pipeline prives.
     * \param parent EN: Qt parent, which owns the runner. / FR: Parent Qt, qui possede le runner.
     */
    explicit ProcessTaskRunner(QObject *parent = nullptr);

    /*!
     * \brief EN: Kills a still-running UAT so no orphan survives the runner.
     *        FR: Tue un UAT encore actif pour qu'aucun orphelin ne survive au runner.
     */
    ~ProcessTaskRunner() override;

    /*!
     * \brief EN: Validates the task, builds the UAT command and starts it.
     *        FR: Valide la tache, construit la commande UAT et la lance.
     * \param task EN: Task to execute. / FR: Tache a executer.
     */
    void start(const BuildTask &task) override;

    /*!
     * \brief EN: Requests a graceful stop, escalating to kill() after the grace period.
     *        FR: Demande un arret courtois, puis force kill() apres le delai de grace.
     */
    void requestCancel() override;

    /// EN: True while UAT runs or the post-build pipeline is active.
    /// FR: Vrai tant qu'UAT tourne ou que le pipeline post-build est actif.
    bool      isRunning() const override;
    /// EN: Copy of the task owned by this runner. / FR: Copie de la tache possedee par ce runner.
    BuildTask task()      const override { return m_task; }

    /// EN: Extra arguments appended to every UAT invocation of this runner.
    /// FR: Arguments supplementaires ajoutes a chaque invocation UAT de ce runner.
    void setExtraArguments(const QStringList &args) { m_extraArguments = args; }

    /// EN: Milliseconds between terminate() and the forceful kill(). Default 5000.
    /// FR: Millisecondes entre terminate() et le kill() force. Defaut 5000.
    void setGracePeriodMs(int ms) { m_gracePeriodMs = ms; }

private slots:
    /*!
     * \brief EN: Reads and classifies every complete line UAT has buffered.
     *        FR: Lit et classe chaque ligne complete mise en tampon par UAT.
     */
    void onReadyRead();

    /*!
     * \brief EN: Handles process exit and decides between cancel, crash, failure and post-build.
     *        FR: Traite la sortie du processus et choisit entre annulation, crash, echec et post-build.
     * \param exitCode EN: Process exit code. / FR: Code de sortie du processus.
     * \param status EN: Normal or crash exit. / FR: Sortie normale ou crash.
     */
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

    /*!
     * \brief EN: Reports the only terminal QProcess error, FailedToStart.
     *        FR: Rapporte la seule erreur QProcess terminale, FailedToStart.
     * \param error EN: Error notified by QProcess. / FR: Erreur notifiee par QProcess.
     */
    void onProcessError(QProcess::ProcessError error);

private:
    /*!
     * \brief EN: Hands the validated package over to the post-build pipeline.
     *        FR: Confie le package valide au pipeline post-build.
     */
    void startPostBuild();

    /*!
     * \brief EN: Publishes the single result of this task.
     *        FR: Publie l'unique resultat de cette tache.
     *
     * EN: Idempotent: every early-return path and every asynchronous callback
     *     funnels here, and the caller relies on finished() firing exactly
     *     once per start().
     *
     * FR: Idempotent : chaque sortie anticipee et chaque callback asynchrone
     *     passe ici, et l'appelant compte sur finished() emis exactement une
     *     fois par start().
     *
     * \param status EN: Terminal status to report. / FR: Statut terminal a rapporter.
     * \param exitCode EN: Exit code, or -1 when no process ran. / FR: Code de sortie, ou -1 si aucun processus n'a tourne.
     * \param error EN: Message for Failed / Cancelled. / FR: Message pour Failed / Cancelled.
     * \param producedPath EN: Package path when one was produced. / FR: Chemin du package quand il y en a un.
     */
    void emitResult(TaskStatus status, int exitCode,
                    const QString &error, const QString &producedPath = {});

    /*!
     * \brief Map a raw UBT percentage into the 0-85 band reserved for building.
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

    /// EN: Set when UAT reported a lost race over the shared BuildRules files.
    /// FR: Positionne quand UAT a signale une course perdue sur les fichiers BuildRules partages.
    bool m_sawContention   { false };

    /// EN: Last raw UBT percentage, used to detect a counter restart. / FR: Dernier pourcentage UBT brut, sert a detecter un redemarrage du compteur.
    int m_lastRawPercent   { -1 };
    /// EN: Number of platform cycles detected so far. / FR: Nombre de cycles de plateforme detectes jusqu'ici.
    int m_completedCycles  { 0 };
    /// EN: High-water mark emitted to the UI; progress never retreats. / FR: Plus haut point emis vers l'UI ; l'avancement ne recule jamais.
    int m_highestProgress  { 0 };

    QProcess          *m_process  { nullptr };  ///< EN: One UAT process, owned by this runner. / FR: Un processus UAT, possede par ce runner.
    IArchiver         *m_archiver { nullptr };  ///< EN: Archive backend, also owned here. / FR: Backend d'archivage, egalement possede ici.
    PostBuildPipeline *m_pipeline { nullptr };  ///< EN: Cleanup/zip/validate pipeline for this task. / FR: Pipeline nettoyage/zip/validation de cette tache.

    BuildTask   m_task;            ///< EN: Task currently owned by the runner. / FR: Tache actuellement possedee par le runner.
    QStringList m_extraArguments;  ///< EN: User-supplied UAT switches. / FR: Options UAT fournies par l'utilisateur.
    QTimer      m_killTimer;       ///< EN: Single-shot escalation timer for cancel. / FR: Minuteur d'escalade a un coup pour l'annulation.

    int  m_gracePeriodMs   { 5000 };  ///< EN: Delay before terminate() becomes kill(). / FR: Delai avant que terminate() devienne kill().
    bool m_cancelRequested { false }; ///< EN: True between requestCancel() and the result. / FR: Vrai entre requestCancel() et le resultat.
    bool m_resultEmitted   { false }; ///< EN: finished() must fire exactly once. / FR: finished() doit etre emis exactement une fois.
    bool m_sawErrorLine    { false }; ///< EN: Reserved: an Error-level line was seen. / FR: Reserve : une ligne de niveau Error a ete vue.
};

/*!
 * \brief EN: Produces ProcessTaskRunners for the scheduler.
 *        FR: Produit des ProcessTaskRunner pour l'ordonnanceur.
 */
class ProcessTaskRunnerFactory : public ITaskRunnerFactory
{
public:
    /// EN: Creates a fully wired ProcessTaskRunner owned by \a parent.
    /// FR: Cree un ProcessTaskRunner complet, possede par \a parent.
    ITaskRunner *createRunner(QObject *parent) override;

    /// EN: Applied to every runner created afterwards.
    /// FR: Applique a chaque runner cree par la suite.
    void setExtraArguments(const QStringList &args) { m_extraArguments = args; }

private:
    /// EN: Arguments copied into each new runner. / FR: Arguments copies dans chaque nouveau runner.
    QStringList m_extraArguments;
};

} // namespace pb
