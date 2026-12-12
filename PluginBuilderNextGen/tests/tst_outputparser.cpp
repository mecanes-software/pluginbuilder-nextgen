// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/exec/OutputParser.h"
#include "TestFormatting.h"

#include <QTest>

using namespace pb;

/*!
 * \brief Classification and progress extraction from UAT output lines.
 *
 * EN: The legacy application treated any line arriving on stderr as a
 *     failure, so one harmless warning was enough to show "Build failed"
 *     while the build went on to succeed. These tests pin the new rule:
 *     severity comes from the line's content, success comes from the exit
 *     code alone.
 *
 * FR: Le logiciel legacy considerait toute ligne arrivant sur stderr comme un
 *     echec : un simple avertissement suffisait a afficher "Build failed"
 *     alors que le build allait reussir. Ces tests figent la nouvelle regle :
 *     la severite vient du contenu de la ligne, le succes du seul code de
 *     sortie.
 */
class tst_OutputParser : public QObject
{
    Q_OBJECT

private slots:
    // -- Progress ----------------------------------------------------------

    void extractsPercentFromCompilationCounter()
    {
        const auto p = OutputParser::parseProgress(
            QStringLiteral("[21/42] Compiling Module.EOSAuth.cpp"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 50);
    }

    void progressIsClampedToOneHundred()
    {
        const auto p = OutputParser::parseProgress(QStringLiteral("[99/42] odd"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 100);
    }

    void toleratesSpacesInsideTheCounter()
    {
        const auto p = OutputParser::parseProgress(QStringLiteral("[ 3 / 4 ] Linking"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 75);
    }

    void lineWithoutCounterHasNoProgress()
    {
        QVERIFY(!OutputParser::parseProgress(
            QStringLiteral("Running AutomationTool...")).has_value());
    }

    void zeroTotalIsRejected()
    {
        // Would divide by zero.
        QVERIFY(!OutputParser::parseProgress(QStringLiteral("[3/0] broken")).has_value());
    }

    // -- Severity ----------------------------------------------------------

    void detectsMsvcErrorCode()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("EOSAuth.cpp(12): error C2065: undeclared identifier")),
                 LogLevel::Error);
    }

    void detectsMsvcWarningCode()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("EOSAuth.cpp(12): warning C4100: unreferenced parameter")),
                 LogLevel::Warning);
    }

    void detectsPlainErrorPrefix()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("ERROR: Missing dependency")),
                 LogLevel::Error);
    }

    void detectsSuccessMarker()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("BUILD SUCCESSFUL")),
                 LogLevel::Success);
        QVERIFY(OutputParser::isSuccessMarker(
            QStringLiteral("AutomationTool exiting with ExitCode=0 (Success)")));
    }

    void ordinaryLineIsInfo()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("Parsing headers for EOSAuth")),
                 LogLevel::Info);
    }

    void aWarningIsNeverPromotedToAnError()
    {
        // Legacy behaviour flagged the whole build as failed here.
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("Warning: deprecated API used")),
                 LogLevel::Warning);
    }

    void nonZeroExitSummaryIsAnError()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("AutomationTool exiting with ExitCode=1 (Error)")),
                 LogLevel::Error);
    }

    // -- Structured diagnostics --------------------------------------------

    void parsesMsvcDiagnostic()
    {
        const auto d = OutputParser::parseDiagnostic(
            QStringLiteral(R"(C:\Plugins\EOSAuth\Source\Auth.cpp(120): error C2065: 'x': undeclared)"));
        QVERIFY(d.has_value());
        QCOMPARE(d->line, 120);
        QCOMPARE(d->level, LogLevel::Error);
        QVERIFY(d->file.endsWith(QLatin1String("Auth.cpp")));
        QVERIFY(d->message.contains(QLatin1String("undeclared")));
    }

    void parsesMsvcDiagnosticWithColumn()
    {
        const auto d = OutputParser::parseDiagnostic(
            QStringLiteral(R"(Auth.cpp(120,7): warning C4100: unused)"));
        QVERIFY(d.has_value());
        QCOMPARE(d->line, 120);
        QCOMPARE(d->column, 7);
        QCOMPARE(d->level, LogLevel::Warning);
    }

    void parsesClangDiagnostic()
    {
        const auto d = OutputParser::parseDiagnostic(
            QStringLiteral("/src/Auth.cpp:88:5: error: no member named 'foo'"));
        QVERIFY(d.has_value());
        QCOMPARE(d->line, 88);
        QCOMPARE(d->column, 5);
        QCOMPARE(d->level, LogLevel::Error);
    }

    void ordinaryLineIsNotADiagnostic()
    {
        QVERIFY(!OutputParser::parseDiagnostic(
            QStringLiteral("Building 42 actions with 16 processes")).has_value());
    }

    // -- Lost races over UnrealBuildTool's shared rules files ---------------

    void recognisesTheSharedBuildRulesLock()
    {
        // Copied from a real run: three of five engine versions of one plugin
        // died this way, seconds in, with nothing wrong in the plugin.
        const QString line = QStringLiteral(
            "Unhandled exception: IOException: The process cannot access the "
            "file 'C:\\Users\\dev\\AppData\\Local\\UnrealEngine\\Intermediate"
            "\\Build\\BuildRules\\MarketplaceRules.dll' because it is being "
            "used by another process.");
        QVERIFY(OutputParser::isRetryableContention(line));
    }

    void ordinaryOutputIsNotAContentionReport()
    {
        QVERIFY(!OutputParser::isRetryableContention(
            QStringLiteral("[12/25] Compile [x64] EOSStatsSubsystem.cpp")));
        QVERIFY(!OutputParser::isRetryableContention(QString()));
    }

    void aLockedFileElsewhereIsNotRetried()
    {
        // A locked output binary is a real problem -- the editor is open, or a
        // virus scanner is holding it. Retrying would only make it slower to
        // find out. Only the shared rules directory counts.
        QVERIFY(!OutputParser::isRetryableContention(QStringLiteral(
            "The process cannot access the file "
            "'D:\\Plugins\\EOS\\Binaries\\Win64\\UnrealEditor-EOS.dll' "
            "because it is being used by another process.")));
    }
};

QTEST_APPLESS_MAIN(tst_OutputParser)
#include "tst_outputparser.moc"
