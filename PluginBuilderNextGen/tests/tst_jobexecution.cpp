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
    // EN: Three tasks modelling UE 5.3, 5.4 and 5.5 for one job.
    // FR: Trois taches modelisant UE 5.3, 5.4 et 5.5 pour un meme job.
    static JobExecution threeTaskJob()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-5.3"));
        job.addTask(QStringLiteral("t-5.4"));
        job.addTask(QStringLiteral("t-5.5"));
        return job;
    }

private slots:
    // EN: -- Completion --------------------------------------------------------
    // FR: -- Achevement ---------------------------------------------------------

    // EN: A newly created job is Queued, counts its tasks and is not complete.
    // FR: Un job neuf est Queued, compte ses taches et n est pas termine.
    void freshJobIsQueued()
    {
        const JobExecution job = threeTaskJob();
        QCOMPARE(job.status(), JobStatus::Queued);
        QCOMPARE(job.totalTasks(), 3);
        QVERIFY(!job.isComplete());
    }

    // EN: The regression: one of three tasks finishing must not mark the whole job done.
    // FR: La regression : une tache terminee sur trois ne doit pas marquer le job comme fini.
    void oneFinishedTaskDoesNotCompleteAMultiTargetJob()
    {
        // The exact regression: 1 of 3 done must not read as "done".
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);

        QVERIFY(!job.isComplete());
        QCOMPARE(job.status(), JobStatus::Running);
        QCOMPARE(job.finishedTasks(), 1);
    }

    // EN: The job succeeds only after all tasks succeed, and then reaches 100%.
    // FR: Le job ne reussit qu apres la reussite de toutes les taches, et atteint alors 100 %.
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

    // EN: -- Mixed outcomes ----------------------------------------------------
    // FR: -- Resultats mixtes ---------------------------------------------------

    // EN: Some versions succeeding and one failing yields PartiallyFailed, the honest status.
    // FR: Des versions reussies et une echouee donnent PartiallyFailed, le statut honnete.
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

    // EN: All tasks failing makes the job Failed.
    // FR: L echec de toutes les taches rend le job Failed.
    void everyTaskFailingIsAFailedJob()
    {
        JobExecution job = threeTaskJob();
        for (const QString &id : job.taskIds())
            job.setTaskFinished(id, TaskStatus::Failed);
        QCOMPARE(job.status(), JobStatus::Failed);
    }

    // EN: All tasks cancelled makes the job Cancelled, distinct from Failed because nothing is broken.
    // FR: L annulation de toutes les taches rend le job Cancelled, distinct de Failed car rien n est casse.
    void everyTaskCancelledIsACancelledJob()
    {
        // Distinct from Failed: the user aborted, nothing is broken.
        JobExecution job = threeTaskJob();
        for (const QString &id : job.taskIds())
            job.setTaskFinished(id, TaskStatus::Cancelled);
        QCOMPARE(job.status(), JobStatus::Cancelled);
    }

    // EN: Success mixed with cancellation is PartiallyFailed, not a clean success.
    // FR: Un succes mele a une annulation donne PartiallyFailed, pas un succes net.
    void partialSuccessWithCancellationIsPartiallyFailed()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskFinished(QStringLiteral("t-5.4"), TaskStatus::Cancelled);
        job.setTaskFinished(QStringLiteral("t-5.5"), TaskStatus::Cancelled);
        QCOMPARE(job.status(), JobStatus::PartiallyFailed);
    }

    // EN: -- Progress ----------------------------------------------------------
    // FR: -- Progression ---------------------------------------------------------

    // EN: Job progress is the mean of task progress, so a multi-version job does not jump at each finish.
    // FR: La progression du job est la moyenne des taches : un job multi-versions ne saute pas a chaque fin.
    void progressIsAveragedAcrossTasks()
    {
        JobExecution job = threeTaskJob();
        job.setTaskProgress(QStringLiteral("t-5.3"), 60);
        job.setTaskProgress(QStringLiteral("t-5.4"), 30);
        job.setTaskProgress(QStringLiteral("t-5.5"), 0);
        QCOMPARE(job.progress(), 30);   // (60 + 30 + 0) / 3
    }

    // EN: A succeeded task contributes 100%, even if its last reported progress was lower.
    // FR: Une tache reussie compte pour 100 %, meme si sa derniere progression signalee etait plus basse.
    void succeededTaskCountsAsFullProgress()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("t-5.4"), 50);
        QCOMPARE(job.progress(), 50);   // (100 + 50 + 0) / 3
    }

    // EN: Late output from a finished task cannot drag the progress bar back down.
    // FR: Une sortie tardive d une tache finie ne peut pas faire reculer la barre de progression.
    void progressNeverGoesBackwardsAfterATaskFinished()
    {
        // A stray output line arriving after the process exited must not
        // drag the bar back down.
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("t-5.3"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("t-5.3"), 12);
        QCOMPARE(job.progress(), 33);   // the succeeded task still counts 100
    }

    // EN: Progress is clamped to 0..100 even when a task reports 500 or -20.
    // FR: La progression est bornee a 0..100 meme si une tache signale 500 ou -20.
    void progressStaysWithinBounds()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-1"));
        job.setTaskProgress(QStringLiteral("t-1"), 500);
        QCOMPARE(job.progress(), 100);
        job.setTaskProgress(QStringLiteral("t-1"), -20);
        QCOMPARE(job.progress(), 0);
    }

    // EN: -- Robustness --------------------------------------------------------
    // FR: -- Robustesse ---------------------------------------------------------

    // EN: Updates for task ids the job does not own are ignored.
    // FR: Les mises a jour pour des identifiants de tache inconnus sont ignorees.
    void unknownTaskIdsAreIgnored()
    {
        JobExecution job = threeTaskJob();
        job.setTaskFinished(QStringLiteral("not-mine"), TaskStatus::Succeeded);
        job.setTaskProgress(QStringLiteral("not-mine"), 90);
        QCOMPARE(job.finishedTasks(), 0);
        QCOMPARE(job.progress(), 0);
    }

    // EN: Registering the same task id twice keeps a single task.
    // FR: Enregistrer deux fois le meme identifiant de tache ne garde qu une tache.
    void duplicateTaskRegistrationIsIgnored()
    {
        JobExecution job(QStringLiteral("job-1"));
        job.addTask(QStringLiteral("t-1"));
        job.addTask(QStringLiteral("t-1"));
        QCOMPARE(job.totalTasks(), 1);
    }

    // EN: A job without tasks stays Queued at 0% and never completes.
    // FR: Un job sans tache reste Queued a 0 % et ne se termine jamais.
    void jobWithNoTasksIsNeverComplete()
    {
        const JobExecution job(QStringLiteral("job-empty"));
        QVERIFY(!job.isComplete());
        QCOMPARE(job.status(), JobStatus::Queued);
        QCOMPARE(job.progress(), 0);
    }

    // EN: taskIds() preserves insertion order, which the scheduler and UI rely on.
    // FR: taskIds() conserve l ordre d insertion, dont dependent le scheduler et l interface.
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
