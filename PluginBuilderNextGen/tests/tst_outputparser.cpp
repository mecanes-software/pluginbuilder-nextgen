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
    // EN: -- Progress ----------------------------------------------------------
    // FR: -- Progression ---------------------------------------------------------

    // EN: [21/42] yields 50%: the counter is the progress source.
    // FR: [21/42] donne 50 % : le compteur est la source de progression.
    void extractsPercentFromCompilationCounter()
    {
        const auto p = OutputParser::parseProgress(
            QStringLiteral("[21/42] Compiling Module.EOSAuth.cpp"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 50);
    }

    // EN: A counter above its total is clamped to 100%, never 235%.
    // FR: Un compteur superieur au total est borne a 100 %, jamais 235 %.
    void progressIsClampedToOneHundred()
    {
        const auto p = OutputParser::parseProgress(QStringLiteral("[99/42] odd"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 100);
    }

    // EN: Spaces inside the brackets are tolerated: [ 3 / 4 ] yields 75%.
    // FR: Les espaces dans les crochets sont toleres : [ 3 / 4 ] donne 75 %.
    void toleratesSpacesInsideTheCounter()
    {
        const auto p = OutputParser::parseProgress(QStringLiteral("[ 3 / 4 ] Linking"));
        QVERIFY(p.has_value());
        QCOMPARE(*p, 75);
    }

    // EN: A line without a counter returns no progress instead of a made-up value.
    // FR: Une ligne sans compteur ne renvoie aucune progression au lieu d une valeur inventee.
    void lineWithoutCounterHasNoProgress()
    {
        QVERIFY(!OutputParser::parseProgress(
            QStringLiteral("Running AutomationTool...")).has_value());
    }

    // EN: A zero total is rejected rather than dividing by zero.
    // FR: Un total nul est rejete plutot que de diviser par zero.
    void zeroTotalIsRejected()
    {
        // Would divide by zero.
        QVERIFY(!OutputParser::parseProgress(QStringLiteral("[3/0] broken")).has_value());
    }

    // EN: -- Severity ----------------------------------------------------------
    // FR: -- Severite -----------------------------------------------------------

    // EN: MSVC error Cxxxx is classified as Error.
    // FR: Un error Cxxxx MSVC est classe Error.
    void detectsMsvcErrorCode()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("EOSAuth.cpp(12): error C2065: undeclared identifier")),
                 LogLevel::Error);
    }

    // EN: MSVC warning Cxxxx is classified as Warning.
    // FR: Un warning Cxxxx MSVC est classe Warning.
    void detectsMsvcWarningCode()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("EOSAuth.cpp(12): warning C4100: unreferenced parameter")),
                 LogLevel::Warning);
    }

    // EN: A plain ERROR: prefix is classified as Error.
    // FR: Un prefixe ERROR: simple est classe Error.
    void detectsPlainErrorPrefix()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("ERROR: Missing dependency")),
                 LogLevel::Error);
    }

    // EN: BUILD SUCCESSFUL and ExitCode=0 are success markers, not errors.
    // FR: BUILD SUCCESSFUL et ExitCode=0 sont des marqueurs de succes, pas des erreurs.
    void detectsSuccessMarker()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("BUILD SUCCESSFUL")),
                 LogLevel::Success);
        QVERIFY(OutputParser::isSuccessMarker(
            QStringLiteral("AutomationTool exiting with ExitCode=0 (Success)")));
    }

    // EN: An ordinary build line is Info.
    // FR: Une ligne de build ordinaire est Info.
    void ordinaryLineIsInfo()
    {
        QCOMPARE(OutputParser::parseLevel(QStringLiteral("Parsing headers for EOSAuth")),
                 LogLevel::Info);
    }

    // EN: A warning stays a warning; legacy code failed the whole build here.
    // FR: Un avertissement reste un avertissement ; le code legacy faisait echouer tout le build ici.
    void aWarningIsNeverPromotedToAnError()
    {
        // Legacy behaviour flagged the whole build as failed here.
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("Warning: deprecated API used")),
                 LogLevel::Warning);
    }

    // EN: An ExitCode=1 summary is classified as Error.
    // FR: Un resume ExitCode=1 est classe Error.
    void nonZeroExitSummaryIsAnError()
    {
        QCOMPARE(OutputParser::parseLevel(
                     QStringLiteral("AutomationTool exiting with ExitCode=1 (Error)")),
                 LogLevel::Error);
    }

    // EN: -- Structured diagnostics --------------------------------------------
    // FR: -- Diagnostics structures ---------------------------------------------

    // EN: An MSVC diagnostic exposes file, line, level and message.
    // FR: Un diagnostic MSVC expose fichier, ligne, niveau et message.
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

    // EN: The MSVC (line,column) form is parsed with its column.
    // FR: La forme MSVC (ligne,colonne) est analysee avec sa colonne.
    void parsesMsvcDiagnosticWithColumn()
    {
        const auto d = OutputParser::parseDiagnostic(
            QStringLiteral(R"(Auth.cpp(120,7): warning C4100: unused)"));
        QVERIFY(d.has_value());
        QCOMPARE(d->line, 120);
        QCOMPARE(d->column, 7);
        QCOMPARE(d->level, LogLevel::Warning);
    }

    // EN: A Clang file:line:col diagnostic is parsed with its column.
    // FR: Un diagnostic Clang fichier:ligne:col est analyse avec sa colonne.
    void parsesClangDiagnostic()
    {
        const auto d = OutputParser::parseDiagnostic(
            QStringLiteral("/src/Auth.cpp:88:5: error: no member named 'foo'"));
        QVERIFY(d.has_value());
        QCOMPARE(d->line, 88);
        QCOMPARE(d->column, 5);
        QCOMPARE(d->level, LogLevel::Error);
    }

    // EN: A normal build line is not turned into a diagnostic.
    // FR: Une ligne de build normale n est pas transformee en diagnostic.
    void ordinaryLineIsNotADiagnostic()
    {
        QVERIFY(!OutputParser::parseDiagnostic(
            QStringLiteral("Building 42 actions with 16 processes")).has_value());
    }

    // EN: -- Lost races over UnrealBuildTool's shared rules files ---------------
    // FR: -- Courses perdues sur les fichiers de regles partages d'UBT ----------

    // EN: A real BuildRules contention trace is flagged retryable.
    // FR: Une vraie trace de contention BuildRules est marquee rejouable.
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

    // EN: Ordinary output and an empty line are not contention reports.
    // FR: Une sortie ordinaire et une ligne vide ne sont pas des rapports de contention.
    void ordinaryOutputIsNotAContentionReport()
    {
        QVERIFY(!OutputParser::isRetryableContention(
            QStringLiteral("[12/25] Compile [x64] EOSStatsSubsystem.cpp")));
        QVERIFY(!OutputParser::isRetryableContention(QString()));
    }

    // EN: Only the shared rules directory is retryable; a locked output DLL is a real error.
    // FR: Seul le dossier de regles partage est rejouable ; une DLL de sortie verrouillee est une vraie erreur.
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
