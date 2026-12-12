// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "FakeTaskRunner.h"
#include "core/exec/TaskScheduler.h"
#include "TestFormatting.h"

#include <QSignalSpy>
#include <QTest>

using namespace pb;

/*!
 * \brief Concurrency, ordering and cancellation behaviour of the scheduler.
 *
 * EN: These are the tests that matter most. The scheduler is the only place
 *     where several builds exist at the same time, so it is the only place
 *     where ordering or cancellation can go wrong. Every case below runs
 *     against FakeTaskRunner, so it is deterministic and completes in
 *     milliseconds instead of launching real Unreal builds.
 *
 * FR: Ce sont les tests les plus importants. Le scheduler est le seul endroit
 *     ou plusieurs builds coexistent, donc le seul ou l'ordonnancement ou
 *     l'annulation peuvent mal tourner. Chaque cas ci-dessous s'appuie sur
 *     FakeTaskRunner : deterministe, et termine en millisecondes au lieu de
 *     lancer de vrais builds Unreal.
 */
class tst_TaskScheduler : public QObject
{
    Q_OBJECT

private:
    // EN: Build one task for a plugin and engine version, with a default priority.
    // FR: Construit une tache pour un plugin et une version d'engine, avec priorite par defaut.
    static BuildTask makeTask(const QString &jobId,
                              const QString &ueVersion,
                              Priority priority = Priority::Normal)
    {
        BuildTask t;
        t.taskId     = jobId + QLatin1String("-") + ueVersion;
        t.jobId      = jobId;
        t.jobName    = jobId;
        t.jobVersion = QStringLiteral("1.0");
        t.pluginPath = QStringLiteral("C:/p/") + jobId + QLatin1String(".uplugin");
        t.outputRoot = QStringLiteral("C:/out");
        t.ueVersion  = ueVersion;
        t.enginePath = QStringLiteral("C:/UE_") + ueVersion;
        t.platforms  = QStringList{ QStringLiteral("Win64") };
        t.priority   = priority;
        return t;
    }

    // EN: Stable plugin name for the i-th generated job.
    // FR: Nom de plugin stable pour le i-eme job genere.
    static QString jobName(int i)
    {
        return QStringLiteral("job") + QString::number(i);
    }

    //! EN: A distinct engine version per index, so tasks do not contend.
    //! FR: Une version d'engine distincte par index, pour que les taches ne se disputent rien.
    static QString engineVersion(int i)
    {
        return QStringLiteral("5.") + QString::number(i);
    }

    //! EN: Tracks the peak number of simultaneously running tasks.
    //! FR: Suit le pic de taches executees simultanement.
    struct ConcurrencyWatcher {
        int current { 0 };
        int peak    { 0 };

        void attach(TaskScheduler *s) {
            QObject::connect(s, &TaskScheduler::taskStarted, s,
                             [this](const BuildTask &) {
                                 ++current;
                                 peak = qMax(peak, current);
                             });
            QObject::connect(s, &TaskScheduler::taskFinished, s,
                             [this](const ITaskRunner::Result &) { --current; });
        }
    };

private slots:
    // EN: Registers the metatypes used by queued connections, which QSignalSpy needs on some platforms.
    // FR: Enregistre les metatypes des connexions en file, dont QSignalSpy a besoin sur certaines plateformes.
    void initTestCase()
    {
        qRegisterMetaType<pb::ITaskRunner::Result>("pb::ITaskRunner::Result");
        qRegisterMetaType<pb::BuildTask>("pb::BuildTask");
        qRegisterMetaType<pb::LogLevel>("pb::LogLevel");
    }

    // EN: -- Parallelism -------------------------------------------------------
    // FR: -- Parallelisme --------------------------------------------------------

    // EN: Six plugins, two slots: the peak concurrency never exceeds the limit.
    // FR: Six plugins, deux emplacements : le pic de concurrence ne depasse jamais la limite.
    void neverExceedsMaxParallel()
    {
        FakeTaskRunnerFactory factory({ 20, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        ConcurrencyWatcher watcher;
        watcher.attach(&scheduler);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        // Six different plugins, so six slots are wanted and only two given.
        for (int i = 0; i < 6; ++i)
            scheduler.enqueue(makeTask(jobName(i), engineVersion(i)));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 6, 5000);
        QCOMPARE(watcher.peak, 2);
    }

    // EN: Two plugins start together; the freed slot goes to the next queued task, EOS 5.6.
    // FR: Deux plugins demarrent ensemble ; l emplacement libere revient a la tache suivante, EOS 5.6.
    void twoPluginsBuildSideBySideThenTheNextTakesTheFreedSlot()
    {
        // The scenario the whole queue exists for: two plugins advance side by
        // side, and when one finishes, the next queued task takes the slot it
        // freed -- here EOS's own 5.6, since EOS is the plugin that freed it.
        FakeTaskRunnerFactory factory({ 20, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.5")));
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.6")));

        // Only the first two may start immediately.
        QCOMPARE(startOrder.size(), 2);
        QCOMPARE(scheduler.activeCount(), 2);
        QCOMPARE(scheduler.pendingCount(), 1);

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 5000);

        QStringList expected;
        expected << QStringLiteral("EOS-5.4")
                 << QStringLiteral("ASA-5.5")
                 << QStringLiteral("EOS-5.6");
        QCOMPARE(startOrder, expected);
    }

    // EN: Raising the limit starts queued tasks at once, without a new enqueue.
    // FR: Augmenter la limite demarre aussitot les taches en attente, sans nouvel enqueue.
    void raisingMaxParallelStartsQueuedTasksImmediately()
    {
        FakeTaskRunnerFactory factory({ 200, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        for (int i = 0; i < 4; ++i)
            scheduler.enqueue(makeTask(jobName(i), engineVersion(i)));

        QCOMPARE(scheduler.activeCount(), 1);
        scheduler.setMaxParallel(3);
        QCOMPARE(scheduler.activeCount(), 3);
    }

    // EN: Lowering the limit lets in-flight work finish; it never kills a running task.
    // FR: Baisser la limite laisse finir le travail en cours ; aucune tache en cours n est tuee.
    void loweringMaxParallelNeverKillsARunningTask()
    {
        FakeTaskRunnerFactory factory({ 200, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(3);

        for (int i = 0; i < 3; ++i)
            scheduler.enqueue(makeTask(jobName(i), engineVersion(i)));
        QCOMPARE(scheduler.activeCount(), 3);

        scheduler.setMaxParallel(1);
        // Work already in flight is never thrown away.
        QCOMPARE(scheduler.activeCount(), 3);
    }

    // EN: -- Priority ----------------------------------------------------------
    // FR: -- Priorite ------------------------------------------------------------

    // EN: Among queued tasks, Urgent runs before High before Normal.
    // FR: Parmi les taches en attente, Urgent passe avant High puis Normal.
    void higherPriorityIsDequeuedFirst()
    {
        FakeTaskRunnerFactory factory({ 10, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        // The first one starts at once; the rest are ordered by priority.
        scheduler.enqueue(makeTask(QStringLiteral("first"),  QStringLiteral("5.4"), Priority::Normal));
        scheduler.enqueue(makeTask(QStringLiteral("normal"), QStringLiteral("5.4"), Priority::Normal));
        scheduler.enqueue(makeTask(QStringLiteral("urgent"), QStringLiteral("5.4"), Priority::Urgent));
        scheduler.enqueue(makeTask(QStringLiteral("high"),   QStringLiteral("5.4"), Priority::High));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 5000);

        QStringList expected;
        expected << QStringLiteral("first-5.4")
                 << QStringLiteral("urgent-5.4")
                 << QStringLiteral("high-5.4")
                 << QStringLiteral("normal-5.4");
        QCOMPARE(startOrder, expected);
    }

    // EN: Equal priorities are served in FIFO order.
    // FR: A priorite egale, l ordre d insertion est respecte.
    void equalPrioritiesKeepInsertionOrder()
    {
        FakeTaskRunnerFactory factory({ 5, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        for (int i = 0; i < 5; ++i)
            scheduler.enqueue(makeTask(jobName(i), QStringLiteral("5.4")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 5000);

        QStringList expected;
        for (int i = 0; i < 5; ++i)
            expected << (jobName(i) + QLatin1String("-5.4"));
        QCOMPARE(startOrder, expected);
    }

    // EN: An urgent task waits for the running one; killing live UAT would waste its work.
    // FR: Une tache urgente attend celle en cours ; tuer un UAT vivant gaspillerait son travail.
    void priorityDoesNotPreemptARunningTask()
    {
        FakeTaskRunnerFactory factory({ 100, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        scheduler.enqueue(makeTask(QStringLiteral("running"), QStringLiteral("5.4"), Priority::Normal));
        QCOMPARE(scheduler.activeCount(), 1);

        scheduler.enqueue(makeTask(QStringLiteral("urgent"), QStringLiteral("5.4"), Priority::Urgent));
        // The urgent task waits; killing a live UAT would waste its work.
        QCOMPARE(scheduler.activeCount(), 1);
        QCOMPARE(scheduler.pendingCount(), 1);
        QCOMPARE(scheduler.activeTasks().first().jobId, QStringLiteral("running"));
    }

    // EN: -- Cancellation ------------------------------------------------------
    // FR: -- Annulation ----------------------------------------------------------

    // EN: cancelJob() cancels one job while the other keeps running and succeeds.
    // FR: cancelJob() annule un job pendant que l autre continue et reussit.
    void cancellingOneJobLeavesTheOthersRunning()
    {
        FakeTaskRunnerFactory factory({ 60, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        QHash<QString, TaskStatus> outcomes;
        connect(&scheduler, &TaskScheduler::taskFinished, this,
                [&outcomes](const ITaskRunner::Result &r) {
                    outcomes.insert(r.taskId, r.status);
                });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        // Different engines so both really are running when one is cancelled.
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.5")));
        QCOMPARE(scheduler.activeCount(), 2);

        scheduler.cancelJob(QStringLiteral("EOS"));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
        QCOMPARE(outcomes.value(QStringLiteral("EOS-5.4")), TaskStatus::Cancelled);
        // The untouched job still completes normally.
        QCOMPARE(outcomes.value(QStringLiteral("ASA-5.5")), TaskStatus::Succeeded);
    }

    // EN: Cancelling a job drops its pending tasks as Cancelled and leaves other jobs intact.
    // FR: Annuler un job retire ses taches en attente en Cancelled et laisse les autres jobs intacts.
    void cancellingAJobDropsItsPendingTasksOnly()
    {
        FakeTaskRunnerFactory factory({ 80, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QHash<QString, TaskStatus> outcomes;
        connect(&scheduler, &TaskScheduler::taskFinished, this,
                [&outcomes](const ITaskRunner::Result &r) {
                    outcomes.insert(r.taskId, r.status);
                });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.4")));  // runs
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));  // pending
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));  // pending
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.5")));  // pending

        scheduler.cancelJob(QStringLiteral("EOS"));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 5000);
        QCOMPARE(outcomes.value(QStringLiteral("EOS-5.4")), TaskStatus::Cancelled);
        QCOMPARE(outcomes.value(QStringLiteral("EOS-5.5")), TaskStatus::Cancelled);
        QCOMPARE(outcomes.value(QStringLiteral("ASA-5.4")), TaskStatus::Succeeded);
        QCOMPARE(outcomes.value(QStringLiteral("ASA-5.5")), TaskStatus::Succeeded);
    }

    // EN: A cancelled task reports Cancelled, distinct from Failed.
    // FR: Une tache annulee signale Cancelled, distinct de Failed.
    void cancellationIsReportedAsCancelledNotFailed()
    {
        // The legacy path marked a killed build "failed", so the user could
        // not tell an abort from a broken build.
        FakeTaskRunnerFactory factory({ 100, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.cancelTask(QStringLiteral("EOS-5.4"));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        const ITaskRunner::Result r =
            finished.first().first().value<ITaskRunner::Result>();
        QCOMPARE(r.status, TaskStatus::Cancelled);
        QVERIFY(r.status != TaskStatus::Failed);
    }

    // EN: Every enqueued task, including a cancelled one, produces exactly one result, or a job stays building forever.
    // FR: Chaque tache enfilee, y compris annulee, produit exactement un resultat, sinon un job reste bloque en build.
    void everyEnqueuedTaskYieldsExactlyOneResult()
    {
        // The job aggregate counts results; a missing or duplicated one would
        // leave a job stuck "building" forever.
        FakeTaskRunnerFactory factory({ 15, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(3);

        QHash<QString, int> resultCount;
        connect(&scheduler, &TaskScheduler::taskFinished, this,
                [&resultCount](const ITaskRunner::Result &r) { ++resultCount[r.taskId]; });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        for (int i = 0; i < 8; ++i)
            scheduler.enqueue(makeTask(jobName(i), QStringLiteral("5.4")));

        scheduler.cancelJob(jobName(5));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 8, 5000);
        QCOMPARE(resultCount.size(), 8);
        for (auto it = resultCount.cbegin(); it != resultCount.cend(); ++it)
            QCOMPARE(it.value(), 1);
    }

    // EN: cancelAll() finishes every task as cancelled and leaves the scheduler idle.
    // FR: cancelAll() termine toutes les taches en annulation et laisse le scheduler au repos.
    void cancelAllStopsEverything()
    {
        FakeTaskRunnerFactory factory({ 100, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        for (int i = 0; i < 5; ++i)
            scheduler.enqueue(makeTask(jobName(i), QStringLiteral("5.4")));

        scheduler.cancelAll();

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 5000);
        QVERIFY(scheduler.isIdle());
    }

    // EN: -- Pause -------------------------------------------------------------
    // FR: -- Pause ---------------------------------------------------------------

    // EN: Pause blocks new starts while in-flight tasks complete; unpausing resumes the queue.
    // FR: La pause bloque les nouveaux departs mais laisse finir les taches en cours ; la reprise relance la file.
    void pauseStopsNewStartsButLetsRunningTasksFinish()
    {
        FakeTaskRunnerFactory factory({ 30, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        scheduler.enqueue(makeTask(QStringLiteral("running"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("waiting"), QStringLiteral("5.4")));
        scheduler.setPaused(true);

        // The in-flight task still completes.
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(scheduler.activeCount(), 0);
        QCOMPARE(scheduler.pendingCount(), 1);

        scheduler.setPaused(false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    }

    // EN: -- Lifecycle ---------------------------------------------------------
    // FR: -- Cycle de vie --------------------------------------------------------

    // EN: idle is emitted and isIdle() is true once the queue drains.
    // FR: idle est emis et isIdle() vaut vrai une fois la file videe.
    void idleIsEmittedOnceTheQueueDrains()
    {
        FakeTaskRunnerFactory factory({ 10, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);

        QSignalSpy idle(&scheduler, &TaskScheduler::idle);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        QTRY_VERIFY_WITH_TIMEOUT(idle.count() > 0, 5000);
        QVERIFY(scheduler.isIdle());
    }

    // EN: A failed task does not stop the following tasks.
    // FR: Une tache echouee n arrete pas les taches suivantes.
    void failingTaskDoesNotStopTheQueue()
    {
        FakeTaskRunnerFactory factory;
        factory.pushScript({ 10, TaskStatus::Failed, 1 });
        factory.setDefaultScript({ 10, TaskStatus::Succeeded, 0 });

        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        for (int i = 0; i < 3; ++i)
            scheduler.enqueue(makeTask(jobName(i), QStringLiteral("5.4")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 5000);
        QCOMPARE(finished.at(0).first().value<ITaskRunner::Result>().status,
                 TaskStatus::Failed);
        QCOMPARE(finished.at(1).first().value<ITaskRunner::Result>().status,
                 TaskStatus::Succeeded);
    }


    // -- One version at a time per plugin -----------------------------------
    //
    // EN: A slot holds a plugin, not a task. Each concurrent worker takes one
    //     plugin and walks its versions in order; the next plugin waits for a
    //     worker to come free. These cases pin that rule.
    //
    //     The previous rule was per engine installation, on the grounds that
    //     AutomationTool holds a mutex keyed on its own path. That mutex is
    //     real, but -WaitForUATMutex makes the second run queue rather than
    //     die, so it never justified refusing to run two plugins on the same
    //     engine version -- which is precisely the pairing users ask for.
    //
    // FR: Un emplacement tient un plugin, pas une tache. Chaque agent prend un
    //     plugin et en parcourt les versions dans l'ordre ; le plugin suivant
    //     attend qu'un agent se libere. Ces cas figent cette regle.
    //
    //     La regle precedente portait sur l'installation d'engine, au motif
    //     qu'AutomationTool tient un mutex indexe sur son propre chemin. Ce
    //     mutex existe bien, mais -WaitForUATMutex fait patienter le second au
    //     lieu de le tuer : il ne justifiait donc pas de refuser deux plugins
    //     sur la meme version d'engine -- justement l'appariement demande.

    // EN: Four versions of one plugin and four slots still run one at a time: a slot holds a plugin.
    // FR: Quatre versions d un plugin et quatre emplacements n en executent qu une a la fois : un emplacement tient un plugin.
    void neverRunsTwoVersionsOfTheSamePlugin()
    {
        FakeTaskRunnerFactory factory({ 40, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(4);

        int concurrent = 0;
        int peak       = 0;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&](const BuildTask &) { peak = qMax(peak, ++concurrent); });
        connect(&scheduler, &TaskScheduler::taskFinished, this,
                [&](const ITaskRunner::Result &) { --concurrent; });

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        // One plugin, four engine versions.
        for (const QString &version : { QStringLiteral("5.4"), QStringLiteral("5.5"),
                                        QStringLiteral("5.6"), QStringLiteral("5.7") })
            scheduler.enqueue(makeTask(QStringLiteral("EOS"), version));

        // Four slots free, and still only one: they all belong to EOS.
        QCOMPARE(scheduler.activeCount(), 1);

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 10000);
        QCOMPARE(peak, 1);
    }

    // EN: A plugin s versions run in the order they were queued.
    // FR: Les versions d un plugin s executent dans l ordre d insertion.
    void aPluginsVersionsRunInTheOrderTheyWereQueued()
    {
        FakeTaskRunnerFactory factory({ 10, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        for (const QString &version : { QStringLiteral("5.4"), QStringLiteral("5.5"),
                                        QStringLiteral("5.6") })
            scheduler.enqueue(makeTask(QStringLiteral("EOS"), version));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 10000);

        QStringList expected;
        expected << QStringLiteral("EOS-5.4")
                 << QStringLiteral("EOS-5.5")
                 << QStringLiteral("EOS-5.6");
        QCOMPARE(startOrder, expected);
    }

    // EN: Different plugins run in parallel even on the same engine version.
    // FR: Des plugins differents s executent en parallele, meme sur la meme version d engine.
    void differentPluginsRunInParallel()
    {
        FakeTaskRunnerFactory factory({ 40, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(3);

        scheduler.enqueue(makeTask(QStringLiteral("EOS"),   QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"),   QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("Board"), QStringLiteral("5.4")));

        // EN: Same engine version for all three: that is allowed, and wanted.
        // FR: Meme version d'engine pour les trois : c'est autorise, et souhaite.
        QCOMPARE(scheduler.activeCount(), 3);
    }

    // EN: A blocked version is stepped over so another plugin can use the free slot.
    // FR: Une version bloquee est contournee pour qu un autre plugin prenne l emplacement libre.
    void aBusyPluginDoesNotStallTheQueueBehindIt()
    {
        // A blocked task must be stepped over, not block everything after it.
        FakeTaskRunnerFactory factory({ 60, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(2);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.4")));

        // EOS 5.5 waits for EOS 5.4, so ASA takes the second slot right away.
        QCOMPARE(scheduler.activeCount(), 2);
        QStringList expected;
        expected << QStringLiteral("EOS-5.4") << QStringLiteral("ASA-5.4");
        QCOMPARE(startOrder, expected);
    }

    // EN: The plugin slot is released when a version finishes, letting the next plugin start.
    // FR: L emplacement du plugin est libere a la fin d une version, permettant au suivant de demarrer.
    void theSlotIsReleasedWhenAVersionFinishes()
    {
        FakeTaskRunnerFactory factory({ 20, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.4")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 10000);
        QStringList expected;
        expected << QStringLiteral("EOS-5.4") << QStringLiteral("ASA-5.4");
        QCOMPARE(startOrder, expected);
    }

    // EN: Cancelling a job frees its slot for the next plugin.
    // FR: Annuler un job libere son emplacement pour le plugin suivant.
    void cancellingAJobFreesItsSlotForTheNextPlugin()
    {
        FakeTaskRunnerFactory factory({ 200, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        QStringList startOrder;
        connect(&scheduler, &TaskScheduler::taskStarted, this,
                [&startOrder](const BuildTask &t) { startOrder << t.taskId; });

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.4")));
        QCOMPARE(scheduler.activeCount(), 1);

        scheduler.cancelJob(QStringLiteral("EOS"));
        QTRY_VERIFY_WITH_TIMEOUT(startOrder.contains(QStringLiteral("ASA-5.4")), 5000);
    }

    // -- Replaying a lost race ----------------------------------------------
    //
    // EN: For an installed engine, UnrealBuildTool compiles its rules assembly
    //     into one per-user directory that names neither the engine version
    //     nor the build. Two builds entering that window together fight over
    //     it and the loser dies with ExitCode 6 seconds in. Three of five
    //     versions of a real plugin failed that way in one run, with nothing
    //     wrong in the plugin.
    //
    //     Such a failure is replayed rather than reported. A failure that is
    //     not flagged must never be replayed: hiding a genuine compile error
    //     behind a retry would waste minutes and confuse the diagnosis.
    //
    // FR: Pour un engine installe, UnrealBuildTool compile son assembly de
    //     regles dans un unique dossier utilisateur qui ne nomme ni la version
    //     de l'engine ni le build. Deux builds qui entrent ensemble dans cette
    //     fenetre se le disputent et le perdant meurt en ExitCode 6 au bout de
    //     quelques secondes. Trois versions sur cinq d'un vrai plugin ont
    //     echoue ainsi en une seule passe, sans rien d'anormal dans le plugin.
    //
    //     Un tel echec est rejoue plutot que rapporte. Un echec non marque ne
    //     doit jamais l'etre : masquer une vraie erreur de compilation
    //     derriere un retry gacherait des minutes et brouillerait le
    //     diagnostic.

    // EN: A retryable lost race is replayed once and only the successful result reaches the user.
    // FR: Une course perdue rejouable est rejouee une fois et seul le resultat reussi parvient a l utilisateur.
    void aLostRaceIsReplayedInsteadOfReported()
    {
        FakeTaskRunnerFactory factory({ 0, TaskStatus::Succeeded, 0, false });
        factory.pushScript({ 0, TaskStatus::Failed, 6, true });   // 1st attempt

        TaskScheduler scheduler(&factory);
        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(finished.at(0).first().value<ITaskRunner::Result>().status,
                 TaskStatus::Succeeded);
        // Exactly one result reached the user, from two runs.
        QCOMPARE(factory.createdCount(), 2);
    }

    // EN: Replay stops at setMaxAttempts(3) and reports Failed after three runners.
    // FR: Le rejeu s arrete a setMaxAttempts(3) et signale Failed apres trois runners.
    void replayingGivesUpAfterTheAttemptLimit()
    {
        FakeTaskRunnerFactory factory({ 0, TaskStatus::Failed, 6, true });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxAttempts(3);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(finished.at(0).first().value<ITaskRunner::Result>().status,
                 TaskStatus::Failed);
        QCOMPARE(factory.createdCount(), 3);
    }

    // EN: A non-retryable compile error is reported at once, never replayed.
    // FR: Une erreur de compilation non rejouable est signalee aussitot, jamais rejouee.
    void anOrdinaryFailureIsNeverReplayed()
    {
        // A compile error is a result, not bad luck.
        FakeTaskRunnerFactory factory({ 0, TaskStatus::Failed, 1, false });
        TaskScheduler scheduler(&factory);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(factory.createdCount(), 1);
    }

    // EN: setMaxAttempts(1) disables replay entirely.
    // FR: setMaxAttempts(1) desactive completement le rejeu.
    void replayingCanBeTurnedOff()
    {
        FakeTaskRunnerFactory factory({ 0, TaskStatus::Failed, 6, true });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxAttempts(1);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(factory.createdCount(), 1);
    }

    // EN: Cancelling during the retry delay wins; the pending replay cannot resurrect the job.
    // FR: Annuler pendant le delai de rejeu l emporte ; le rejeu en attente ne ressuscite pas le job.
    void aCancelledJobIsNotBroughtBackByAPendingReplay()
    {
        // The retry waits on a timer. Cancelling in between must win, or the
        // queue would resurrect a job the user stopped.
        FakeTaskRunnerFactory factory({ 0, TaskStatus::Failed, 6, true });
        TaskScheduler scheduler(&factory);
        scheduler.setRetryDelayMs(400);

        QSignalSpy finished(&scheduler, &TaskScheduler::taskFinished);
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));

        // Wait for the first attempt to fail and the replay to be armed.
        QTRY_VERIFY_WITH_TIMEOUT(factory.createdCount() == 1
                                 && scheduler.activeCount() == 0, 5000);

        scheduler.cancelJob(QStringLiteral("EOS"));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QCOMPARE(finished.at(0).first().value<ITaskRunner::Result>().status,
                 TaskStatus::Cancelled);

        // Give the timer time to fire into the void.
        QTest::qWait(600);
        QCOMPARE(factory.createdCount(), 1);
        QCOMPARE(finished.count(), 1);
    }

    // EN: taskCountForJob() counts both pending and running tasks.
    // FR: taskCountForJob() compte les taches en attente et en cours.
    void taskCountForJobCountsPendingAndRunning()
    {
        FakeTaskRunnerFactory factory({ 200, TaskStatus::Succeeded, 0 });
        TaskScheduler scheduler(&factory);
        scheduler.setMaxParallel(1);

        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.4")));
        scheduler.enqueue(makeTask(QStringLiteral("EOS"), QStringLiteral("5.5")));
        scheduler.enqueue(makeTask(QStringLiteral("ASA"), QStringLiteral("5.4")));

        QCOMPARE(scheduler.taskCountForJob(QStringLiteral("EOS")), 2);
        QCOMPARE(scheduler.taskCountForJob(QStringLiteral("ASA")), 1);
    }
};

QTEST_MAIN(tst_TaskScheduler)
#include "tst_taskscheduler.moc"
