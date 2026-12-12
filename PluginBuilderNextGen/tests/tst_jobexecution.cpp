// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/model/JobExecution.h"
#include "TestFormatting.h"

#include <QTest>

using namespace pb;

/*!
 * \brief Aggregation of task outcomes into a single job status.
 *
 * EN: The defect these tests guard against: a job selecting UE 5.3, 5.4 and
 *     5.5 used to flip to "done" as soon as its first version finished, while
 *     the other two were still compiling. Status is now derived from all
 *     tasks, never written by whichever callback fires first.
 *
 * FR: Le defaut couvert par ces tests : un job selectionnant UE 5.3, 5.4 et
 *     5.5 basculait a "done" des la fin de sa premiere version, alors que les
 *     deux autres compilaient encore. Le statut est desormais derive de
 *     l'ensemble des taches, jamais ecrit par le premier callback venu.
 */
class tst_JobExecution : public QObject
{
    Q_OBJECT

private:
    static JobExecution threeTaskJob()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-5.3"));
        job.addTask(QStringLiteral("t-5.4"));
        job.addTask(QStringLiteral("t-5.5"));
        return job;
    }

private slots:
    // -- Completion --------------------------------------------------------

    void freshJobIsQueued()
    {
        const JobExecution job = threeTaskJob();
        QCOMPARE(job.status(), JobStatus::Queued);
        QCOMPARE(job.totalTasks(), 3);
        QVERIFY(!job.isComplete());
    }

    void oneFinishedTaskDoesNotCompleteAMultiTargetJob()
    {
        // The exact regression: 1 of 3 done must not read as "done".
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);

        QVERIFY(!job.isComplete());
        QCOMPARE(job.status(), JobStatus::Running);
        QCOMPARE(job.finishedTasks(), 1);
    }

    void jobSucceedsOnlyWhenEveryTaskSucceeded()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskFinished(QStringLiteral("t-5.4"), TaskStatus::Succeeded);
        QCOMPARE(job.status(), JobStatus::Running);

        job.setTaskFinished(QStringLiteral("t-5.5"), TaskStatus::Succeeded);
        QVERIFY(job.isComplete());
        QCOMPARE(job.status(), JobStatus::Succeeded);
        QCOMPARE(job.progress(), 100);
    }

    // -- Mixed outcomes ----------------------------------------------------

    void mixedOutcomeIsReportedAsPartiallyFailed()
    {
        // UE 5.4 builds, UE 5.5 does not: neither "done" nor "failed" is honest.
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskFinished(QStringLiteral("t-5.4"), TaskStatus::Succeeded);
        job.setTaskFinished(QStringLiteral("t-5.5"), TaskStatus::Failed);

        QCOMPARE(job.status(), JobStatus::PartiallyFailed);
        QCOMPARE(job.succeededTasks(), 2);
        QCOMPARE(job.failedTasks(), 1);
    }

    void everyTaskFailingIsAFailedJob()
    {
        JobExecution job = threeTaskJob();
        for (const QString &id : job.taskIds())
            job.setTaskFinished(id, TaskStatus::Failed);
        QCOMPARE(job.status(), JobStatus::Failed);
    }

    void everyTaskCancelledIsACancelledJob()
    {
        // Distinct from Failed: the user aborted, nothing is broken.
        JobExecution job = threeTaskJob();
        for (const QString &id : job.taskIds())
            job.setTaskFinished(id, TaskStatus::Cancelled);
        QCOMPARE(job.status(), JobStatus::Cancelled);
    }

    void partialSuccessWithCancellationIsPartiallyFailed()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskFinished(QStringLiteral("t-5.4"), TaskStatus::Cancelled);
        job.setTaskFinished(QStringLiteral("t-5.5"), TaskStatus::Cancelled);
        QCOMPARE(job.status(), JobStatus::PartiallyFailed);
    }

    // -- Progress ----------------------------------------------------------

    void progressIsAveragedAcrossTasks()
    {
        JobExecution job = threeTaskJob();
        job.setTaskProgress(QStringLiteral("t-5.3"), 60);
        job.setTaskProgress(QStringLiteral("t-5.4"), 30);
        job.setTaskProgress(QStringLiteral("t-5.5"), 0);
        QCOMPARE(job.progress(), 30);   // (60 + 30 + 0) / 3
    }

    void succeededTaskCountsAsFullProgress()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("t-5.4"), 50);
        QCOMPARE(job.progress(), 50);   // (100 + 50 + 0) / 3
    }

    void progressNeverGoesBackwardsAfterATaskFinished()
    {
        // A stray output line arriving after the process exited must not
        // drag the bar back down.
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("t-5.3"), 12);
        QCOMPARE(job.progress(), 33);   // the succeeded task still counts 100
    }

    void progressStaysWithinBounds()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-1"));
        job.setTaskProgress(QStringLiteral("t-1"), 500);
        QCOMPARE(job.progress(), 100);
        job.setTaskProgress(QStringLiteral("t-1"), -20);
        QCOMPARE(job.progress(), 0);
    }

    // -- Robustness --------------------------------------------------------

    void unknownTaskIdsAreIgnored()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("not-mine"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("not-mine"), 90);
        QCOMPARE(job.finishedTasks(), 0);
        QCOMPARE(job.progress(), 0);
    }

    void duplicateTaskRegistrationIsIgnored()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-1"));
        job.addTask(QStringLiteral("t-1"));
        QCOMPARE(job.totalTasks(), 1);
    }

    void jobWithNoTasksIsNeverComplete()
    {
        const JobExecution job(QStringLiteral("job-empty"));
        QVERIFY(!job.isComplete());
        QCOMPARE(job.status(), JobStatus::Queued);
        QCOMPARE(job.progress(), 0);
    }

    void taskIdsKeepInsertionOrder()
    {
        const JobExecution job = threeTaskJob();
        QStringList expected;
        expected << QStringLiteral("t-5.3")
                 << QStringLiteral("t-5.4")
                 << QStringLiteral("t-5.5");
        QCOMPARE(job.taskIds(), expected);
    }
};

QTEST_APPLESS_MAIN(tst_JobExecution)
#include "tst_jobexecution.moc"
