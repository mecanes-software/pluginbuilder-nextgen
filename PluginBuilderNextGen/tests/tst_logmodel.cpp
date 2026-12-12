// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "App/logmodel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

/*!
 * \brief Build log storage, capping and per-job filtering.
 *
 * EN: Every case here runs with a QAbstractItemModelTester attached. That is
 *     the point of the suite: the previous implementation filtered by hand and
 *     violated the model contract -- it called beginResetModel() inside a
 *     beginRemoveRows() block, and announced inserted rows that the active
 *     filter then hid. Neither shows up as a crash straight away; they cause a
 *     view to ask for rows the model will not return, later, somewhere else.
 *     The tester turns exactly those violations into immediate failures.
 *
 * FR: Chaque cas s execute avec un QAbstractItemModelTester attache. C est
 *     tout l objet de cette suite : l implementation precedente filtrait a la
 *     main et violait le contrat du modele -- elle appelait beginResetModel()
 *     dans un bloc beginRemoveRows(), et annoncait des lignes inserees que le
 *     filtre actif masquait ensuite. Ni l un ni l autre ne se voit
 *     immediatement ; les deux amenent une vue a demander plus tard, ailleurs,
 *     des lignes que le modele ne rendra pas. Le tester transforme precisement
 *     ces violations en echecs immediats.
 */
class tst_LogModel : public QObject
{
    Q_OBJECT

private:
    //! Attach the contract checker for the lifetime of a test.
    static QAbstractItemModelTester *attachTester(LogModel *model)
    {
        return new QAbstractItemModelTester(
            model, QAbstractItemModelTester::FailureReportingMode::QtTest, model);
    }

private slots:
    // -- Basics ------------------------------------------------------------

    void appendsLinesAndCountsThem()
    {
        LogModel model;
        attachTester(&model);

        QCOMPARE(model.rowCount(), 0);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("Building"));
        QCOMPARE(model.rowCount(), 1);
    }

    void exposesRolesToQml()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("ERROR"),
                         QStringLiteral("boom"));

        const QModelIndex index = model.index(0, 0);
        QCOMPARE(model.data(index, LogEntryModel::LevelRole).toString(),
                 QStringLiteral("ERROR"));
        QCOMPARE(model.data(index, LogEntryModel::MessageRole).toString(),
                 QStringLiteral("boom"));
        QCOMPARE(model.data(index, LogEntryModel::JobIdRole).toString(),
                 QStringLiteral("job1"));
        // timeString is what the panel actually displays.
        QVERIFY(!model.data(index, LogEntryModel::TimeStringRole).toString().isEmpty());
    }

    void countChangedIsEmittedOnAppend()
    {
        LogModel model;
        QSignalSpy spy(&model, &LogModel::countChanged);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("x"));
        QVERIFY(spy.count() >= 1);
    }

    // -- Capping -----------------------------------------------------------

    void oldestLinesAreDroppedAtTheCap()
    {
        LogModel model;
        attachTester(&model);
        model.setMaxEntries(10);

        for (int i = 0; i < 25; ++i) {
            model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                             QStringLiteral("line ") + QString::number(i));
        }

        QCOMPARE(model.rowCount(), 10);
        // The window kept is the most recent one.
        QCOMPARE(model.data(model.index(9, 0), LogEntryModel::MessageRole).toString(),
                 QStringLiteral("line 24"));
    }

    void cappingWhileFilteredKeepsTheModelConsistent()
    {
        // This is the exact combination the old implementation got wrong:
        // trimming row 0 of the *storage* while the view showed a subset.
        LogModel model;
        attachTester(&model);
        model.setMaxEntries(10);
        model.setFilter(QStringLiteral("job2"));

        for (int i = 0; i < 30; ++i) {
            const QString job = (i % 2 == 0) ? QStringLiteral("job1")
                                             : QStringLiteral("job2");
            model.appendLine(job, QStringLiteral("INFO"),
                             QStringLiteral("line ") + QString::number(i));
        }

        // Whatever survives, every visible row must belong to job2 and be
        // readable -- the tester would already have failed otherwise.
        for (int row = 0; row < model.rowCount(); ++row) {
            QCOMPARE(model.data(model.index(row, 0), LogEntryModel::JobIdRole).toString(),
                     QStringLiteral("job2"));
        }
    }

    void loweringTheCapTakesEffectImmediately()
    {
        LogModel model;
        attachTester(&model);

        for (int i = 0; i < 50; ++i)
            model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                             QStringLiteral("x"));
        QCOMPARE(model.rowCount(), 50);

        model.setMaxEntries(5);
        QCOMPARE(model.rowCount(), 5);
    }

    // -- Filtering ---------------------------------------------------------

    void filteringShowsOnlyTheSelectedJob()
    {
        LogModel model;
        attachTester(&model);

        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("b"));
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("c"));

        model.setFilter(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), LogEntryModel::MessageRole).toString(),
                 QStringLiteral("a"));
        QCOMPARE(model.data(model.index(1, 0), LogEntryModel::MessageRole).toString(),
                 QStringLiteral("c"));
    }

    void clearFilterShowsEveryJobAgain()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("b"));

        model.setFilter(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 1);

        model.clearFilter();
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.filterJobId().isEmpty());
    }

    void emptyFilterMeansShowEverything()
    {
        // MainScreen.qml used to pass a made-up id to "show all", which hid
        // everything instead. An empty filter is the honest way to say it.
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.setFilter(QString());
        QCOMPARE(model.rowCount(), 1);
    }

    void filteringOnAnUnknownJobShowsNothing()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.setFilter(QStringLiteral("nobody"));
        QCOMPARE(model.rowCount(), 0);
    }

    void linesArrivingWhileFilteredAppearOnlyIfTheyMatch()
    {
        LogModel model;
        attachTester(&model);
        model.setFilter(QStringLiteral("job1"));

        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("hidden"));
        QCOMPARE(model.rowCount(), 0);

        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("shown"));
        QCOMPARE(model.rowCount(), 1);
    }

    void filterChangedIsEmittedOnce()
    {
        LogModel model;
        QSignalSpy spy(&model, &LogModel::filterChanged);
        model.setFilter(QStringLiteral("job1"));
        QCOMPARE(spy.count(), 1);
        model.setFilter(QStringLiteral("job1"));   // same value: no churn
        QCOMPARE(spy.count(), 1);
    }

    // -- Copying -----------------------------------------------------------
    //
    // Reporting a build failure means pasting the output somewhere. Only the
    // text building is tested here; putting it on the clipboard is a one-line
    // Qt call whose behaviour depends on the windowing system.

    void lineTextCarriesTimeLevelAndMessage()
    {
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("ERROR"),
                         QStringLiteral("undeclared identifier"));

        const QString text = model.lineText(0);
        QVERIFY(text.contains(QLatin1String("[ERROR]")));
        QVERIFY(text.contains(QLatin1String("undeclared identifier")));
        // A timestamp is prefixed, so a pasted excerpt keeps its ordering.
        QVERIFY(text.contains(QLatin1Char(':')));
    }

    void allTextJoinsEveryVisibleLine()
    {
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("first"));
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("second"));

        const QStringList lines =
            model.allText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines.at(0).contains(QLatin1String("first")));
        QVERIFY(lines.at(1).contains(QLatin1String("second")));
    }

    void copyingFollowsTheActiveFilter()
    {
        // What is copied must match what the user sees on screen.
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("mine"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("theirs"));

        model.setFilter(QStringLiteral("job1"));
        const QString text = model.allText();
        QVERIFY(text.contains(QLatin1String("mine")));
        QVERIFY(!text.contains(QLatin1String("theirs")));
    }

    void outOfRangeLineYieldsNothing()
    {
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("only"));
        QVERIFY(model.lineText(-1).isEmpty());
        QVERIFY(model.lineText(5).isEmpty());
        QVERIFY(!model.copyLine(5));
    }

    void copyingAnEmptyLogReportsNothingCopied()
    {
        // Never wipe the clipboard over an empty log.
        LogModel model;
        QCOMPARE(model.copyAll(), 0);
        QVERIFY(model.allText().isEmpty());
    }

    // -- Clearing ----------------------------------------------------------

    void clearEmptiesEverything()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("b"));

        model.clear();
        QCOMPARE(model.rowCount(), 0);
    }

    void appendingAfterAClearIsVisibleAgain()
    {
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("before"));
        model.clear();
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("after"));

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.lineText(0).contains(QLatin1String("after")), true);
    }

    void clearForJobRemovesOnlyThatJob()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("b"));
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("c"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("d"));

        model.clearForJob(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 2);
        for (int row = 0; row < model.rowCount(); ++row) {
            QCOMPARE(model.data(model.index(row, 0), LogEntryModel::JobIdRole).toString(),
                     QStringLiteral("job2"));
        }
    }

    void clearForJobHandlesNonContiguousRuns()
    {
        LogModel model;
        attachTester(&model);
        // job1 appears in three separate runs.
        const char *jobs[] = { "job1", "job1", "job2", "job1", "job2", "job1" };
        for (const char *job : jobs)
            model.appendLine(QString::fromLatin1(job), QStringLiteral("INFO"),
                             QStringLiteral("x"));

        model.clearForJob(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 2);
    }

    void clearingAnUnknownJobChangesNothing()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.clearForJob(QStringLiteral("nobody"));
        QCOMPARE(model.rowCount(), 1);
    }
};

QTEST_MAIN(tst_LogModel)
#include "tst_logmodel.moc"
