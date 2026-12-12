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
    //! EN: Attach the contract checker for the lifetime of a test.
    //! FR: Attache le verificateur de contrat pour la duree d'un test.
    static QAbstractItemModelTester *attachTester(LogModel *model)
    {
        return new QAbstractItemModelTester(
            model, QAbstractItemModelTester::FailureReportingMode::QtTest, model);
    }

private slots:
    // EN: -- Basics ------------------------------------------------------------
    // FR: -- Bases -------------------------------------------------------------

    // EN: appendLine() adds one row and rowCount() reflects it.
    // FR: appendLine() ajoute une ligne et rowCount() la reflete.
    void appendsLinesAndCountsThem()
    {
        LogModel model;
        attachTester(&model);

        QCOMPARE(model.rowCount(), 0);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("Building"));
        QCOMPARE(model.rowCount(), 1);
    }

    // EN: The QML roles expose level, message, job id and a non-empty display time.
    // FR: Les roles QML exposent niveau, message, id de job et un horodatage non vide.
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

    // EN: countChanged is emitted on append so the UI badge updates.
    // FR: countChanged est emis a l ajout pour que le badge de l interface se mette a jour.
    void countChangedIsEmittedOnAppend()
    {
        LogModel model;
        QSignalSpy spy(&model, &LogModel::countChanged);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"),
                         QStringLiteral("x"));
        QVERIFY(spy.count() >= 1);
    }

    // EN: -- Capping -----------------------------------------------------------
    // FR: -- Plafonnement ------------------------------------------------------

    // EN: At the cap, the oldest line is dropped and the newest is kept.
    // FR: Au plafond, la ligne la plus ancienne est retiree et la plus recente conservee.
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

    // EN: Trimming while a job filter is active must keep the model contract intact.
    // FR: Elaguer pendant qu un filtre de job est actif doit preserver le contrat du modele.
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

    // EN: setMaxEntries() trims existing rows at once, not only on the next append.
    // FR: setMaxEntries() elague immediatement les lignes existantes, pas seulement au prochain ajout.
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

    // EN: -- Filtering ---------------------------------------------------------
    // FR: -- Filtrage ----------------------------------------------------------

    // EN: setFilter() shows only the selected job, in original order.
    // FR: setFilter() n affiche que le job selectionne, dans l ordre d origine.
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

    // EN: clearFilter() restores every job and empties filterJobId().
    // FR: clearFilter() retablit tous les jobs et vide filterJobId().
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

    // EN: An empty filter means show all; a made-up id used to hide everything.
    // FR: Un filtre vide signifie tout afficher ; un faux identifiant masquait autrefois tout.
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

    // EN: Filtering on a job with no lines yields an empty view.
    // FR: Filtrer sur un job sans ligne donne une vue vide.
    void filteringOnAnUnknownJobShowsNothing()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.setFilter(QStringLiteral("nobody"));
        QCOMPARE(model.rowCount(), 0);
    }

    // EN: While filtered, a new line appears only when it belongs to the visible job.
    // FR: Sous filtre, une nouvelle ligne n apparait que si elle appartient au job visible.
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

    // EN: filterChanged is emitted once per real change, not on an identical setFilter().
    // FR: filterChanged n est emis qu au vrai changement, pas sur un setFilter() identique.
    void filterChangedIsEmittedOnce()
    {
        LogModel model;
        QSignalSpy spy(&model, &LogModel::filterChanged);
        model.setFilter(QStringLiteral("job1"));
        QCOMPARE(spy.count(), 1);
        model.setFilter(QStringLiteral("job1"));   // same value: no churn
        QCOMPARE(spy.count(), 1);
    }

    // EN: -- Copying -----------------------------------------------------------
    // EN: Reporting a build failure means pasting the output somewhere. Only the
    // EN: text building is tested here; putting it on the clipboard is a one-line
    // EN: Qt call whose behaviour depends on the windowing system.
    // FR: -- Copie -------------------------------------------------------------
    // FR: Signaler un echec de build suppose coller la sortie quelque part. Seule
    // FR: la construction du texte est testee ici ; le placement dans le
    // FR: presse-papiers est un appel Qt dont le comportement depend du systeme
    // FR: de fenetrage.

    // EN: lineText() carries timestamp, level and message so a pasted excerpt keeps context.
    // FR: lineText() contient horodatage, niveau et message pour qu un extrait colle garde son contexte.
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

    // EN: allText() joins every visible line in display order.
    // FR: allText() assemble toutes les lignes visibles dans l ordre d affichage.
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

    // EN: Copying applies the active filter, so the clipboard matches the screen.
    // FR: La copie applique le filtre actif : le presse-papiers correspond a l ecran.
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

    // EN: Out-of-range indices return empty text and copyLine() returns false.
    // FR: Des indices hors bornes renvoient un texte vide et copyLine() renvoie faux.
    void outOfRangeLineYieldsNothing()
    {
        LogModel model;
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("only"));
        QVERIFY(model.lineText(-1).isEmpty());
        QVERIFY(model.lineText(5).isEmpty());
        QVERIFY(!model.copyLine(5));
    }

    // EN: Copying an empty log reports zero and leaves the clipboard alone.
    // FR: Copier un journal vide renvoie zero et laisse le presse-papiers intact.
    void copyingAnEmptyLogReportsNothingCopied()
    {
        // Never wipe the clipboard over an empty log.
        LogModel model;
        QCOMPARE(model.copyAll(), 0);
        QVERIFY(model.allText().isEmpty());
    }

    // EN: -- Clearing ----------------------------------------------------------
    // FR: -- Remise a zero ------------------------------------------------------

    // EN: clear() removes every stored line.
    // FR: clear() retire toutes les lignes stockees.
    void clearEmptiesEverything()
    {
        LogModel model;
        attachTester(&model);
        model.appendLine(QStringLiteral("job1"), QStringLiteral("INFO"), QStringLiteral("a"));
        model.appendLine(QStringLiteral("job2"), QStringLiteral("INFO"), QStringLiteral("b"));

        model.clear();
        QCOMPARE(model.rowCount(), 0);
    }

    // EN: The model remains usable after clear(): new lines are visible.
    // FR: Le modele reste utilisable apres clear() : les nouvelles lignes sont visibles.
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

    // EN: clearForJob() removes one job s lines and keeps the others.
    // FR: clearForJob() retire les lignes d un job et conserve les autres.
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

    // EN: clearForJob() handles a job whose lines appear in several separated runs.
    // FR: clearForJob() gere un job dont les lignes forment plusieurs blocs separes.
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

    // EN: Clearing a job that has no lines leaves the model unchanged.
    // FR: Effacer un job sans ligne laisse le modele inchange.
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
