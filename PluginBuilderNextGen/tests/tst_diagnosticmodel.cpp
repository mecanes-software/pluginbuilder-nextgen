// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "App/diagnosticmodel.h"

#include <QAbstractItemModelTester>
#include <QTest>

/*!
 * \brief Compiler diagnostics pulled out of the raw build output.
 *
 * EN: A UAT run prints thousands of lines and a handful of them matter. This
 *     model keeps only the ones the parser recognised as a diagnostic, so the
 *     panel can answer the single question that follows a failed build: which
 *     file, which line. As with the log, a QAbstractItemModelTester is
 *     attached so a filtering mistake fails here rather than in a view.
 *
 * FR: Un passage d UAT imprime des milliers de lignes dont une poignee compte.
 *     Ce modele ne retient que celles reconnues comme diagnostic, pour que le
 *     panneau reponde a la seule question qui suit un echec : quel fichier,
 *     quelle ligne. Comme pour le journal, un QAbstractItemModelTester est
 *     attache afin qu une erreur de filtrage echoue ici plutot que dans une
 *     vue.
 */
class tst_DiagnosticModel : public QObject
{
    Q_OBJECT

private:
    static QAbstractItemModelTester *attachTester(DiagnosticModel *model)
    {
        return new QAbstractItemModelTester(
            model, QAbstractItemModelTester::FailureReportingMode::QtTest, model);
    }

    static QString valueAt(DiagnosticModel *model, int row, int role)
    {
        return model->data(model->index(row, 0), role).toString();
    }

private slots:
    // -- Ingestion ---------------------------------------------------------

    void keepsOnlyLinesThatAreDiagnostics()
    {
        DiagnosticModel model;
        attachTester(&model);

        QVERIFY(!model.ingest(QStringLiteral("job1"),
                              QStringLiteral("[12/42] Compiling Module.cpp")));
        QVERIFY(!model.ingest(QStringLiteral("job1"),
                              QStringLiteral("Running AutomationTool...")));
        QCOMPARE(model.rowCount(), 0);

        QVERIFY(model.ingest(QStringLiteral("job1"),
                             QStringLiteral("C:/p/Auth.cpp(120): error C2065: undeclared")));
        QCOMPARE(model.rowCount(), 1);
    }

    void exposesFileLineAndMessage()
    {
        DiagnosticModel model;
        attachTester(&model);
        model.ingest(QStringLiteral("job1"),
                     QStringLiteral("C:/p/Source/Auth.cpp(120): error C2065: undeclared identifier"));

        QCOMPARE(valueAt(&model, 0, DiagnosticEntryModel::FileNameRole),
                 QStringLiteral("Auth.cpp"));
        QCOMPARE(model.data(model.index(0, 0), DiagnosticEntryModel::LineRole).toInt(), 120);
        QCOMPARE(valueAt(&model, 0, DiagnosticEntryModel::LevelRole), QStringLiteral("ERROR"));
        QVERIFY(valueAt(&model, 0, DiagnosticEntryModel::MessageRole)
                    .contains(QLatin1String("undeclared")));
    }

    void buildsACompactLocationForDisplay()
    {
        DiagnosticModel model;
        model.ingest(QStringLiteral("job1"),
                     QStringLiteral("C:/p/Auth.cpp(88): warning C4100: unused"));
        QCOMPARE(valueAt(&model, 0, DiagnosticEntryModel::LocationRole),
                 QStringLiteral("Auth.cpp:88"));
    }

    void recognisesClangDiagnostics()
    {
        DiagnosticModel model;
        attachTester(&model);
        QVERIFY(model.ingest(QStringLiteral("job1"),
                             QStringLiteral("/src/Auth.cpp:88:5: error: no member named 'foo'")));
        QCOMPARE(model.data(model.index(0, 0), DiagnosticEntryModel::ColumnRole).toInt(), 5);
    }

    void countsErrorsSeparatelyFromWarnings()
    {
        DiagnosticModel model;
        attachTester(&model);
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(1): error C1: boom"));
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(2): warning C2: meh"));
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(3): error C3: bang"));

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.errorCount(), 2);
    }

    // -- Filtering ---------------------------------------------------------

    void filtersByJob()
    {
        DiagnosticModel model;
        attachTester(&model);
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(1): error C1: a"));
        model.ingest(QStringLiteral("job2"), QStringLiteral("B.cpp(2): error C2: b"));

        model.setFilter(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(valueAt(&model, 0, DiagnosticEntryModel::FileNameRole),
                 QStringLiteral("A.cpp"));

        model.clearFilter();
        QCOMPARE(model.rowCount(), 2);
    }

    void clearForJobLeavesOtherJobsAlone()
    {
        DiagnosticModel model;
        attachTester(&model);
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(1): error C1: a"));
        model.ingest(QStringLiteral("job2"), QStringLiteral("B.cpp(2): error C2: b"));
        model.ingest(QStringLiteral("job1"), QStringLiteral("C.cpp(3): error C3: c"));

        model.clearForJob(QStringLiteral("job1"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(valueAt(&model, 0, DiagnosticEntryModel::JobIdRole), QStringLiteral("job2"));
    }

    void clearEmptiesEverything()
    {
        DiagnosticModel model;
        attachTester(&model);
        model.ingest(QStringLiteral("job1"), QStringLiteral("A.cpp(1): error C1: a"));
        model.clear();
        QCOMPARE(model.rowCount(), 0);
    }

    // -- Capping -----------------------------------------------------------

    void capsTheNumberOfKeptDiagnostics()
    {
        // A build with hundreds of distinct errors has one real problem;
        // keeping every one of them helps nobody.
        DiagnosticModel model;
        attachTester(&model);
        for (int i = 0; i < 700; ++i) {
            model.ingest(QStringLiteral("job1"),
                         QStringLiteral("A.cpp(%1): error C1: boom").arg(i));
        }
        QVERIFY(model.rowCount() <= 500);
        QVERIFY(model.rowCount() > 0);
    }

    void revealingAnOutOfRangeRowIsHarmless()
    {
        DiagnosticModel model;
        model.revealFile(-1);
        model.revealFile(99);   // must not crash
        QCOMPARE(model.rowCount(), 0);
    }
};

QTEST_MAIN(tst_DiagnosticModel)
#include "tst_diagnosticmodel.moc"
