// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/exec/UatCommandBuilder.h"
#include "TestFormatting.h"

#include <QDir>

#include <QTest>

using namespace pb;

/*!
 * \brief Golden tests locking down the UAT command line.
 *
 * The two regressions guarded here silently broke every build:
 * pointing at RunUBT instead of RunUAT, and hand-quoting argument values.
 */
class tst_UatCommandBuilder : public QObject
{
    Q_OBJECT

private:
    static BuildTask sampleTask()
    {
        BuildTask t;
        t.taskId     = QStringLiteral("task-1");
        t.jobId      = QStringLiteral("job-1");
        t.jobName    = QStringLiteral("EOSAuth");
        t.jobVersion = QStringLiteral("1.0");
        t.pluginPath = QStringLiteral("C:/Projects/EOSAuth/EOSAuth.uplugin");
        t.outputRoot = QStringLiteral("C:/Builds/Output");
        t.ueVersion  = QStringLiteral("5.4");
        t.enginePath = QStringLiteral("C:/Program Files/Epic Games/UE_5.4");
        t.platforms  = { QStringLiteral("Win64"), QStringLiteral("Android") };
        return t;
    }

private slots:
    // ── Program resolution ────────────────────────────────────────────────

    void usesRunUatNotRunUbt()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        QVERIFY(cmd.isValid());
        // BuildPlugin is an AutomationTool command; RunUBT.bat would reject it.
        QVERIFY(cmd.program.contains(QLatin1String("RunUAT"), Qt::CaseInsensitive));
        QVERIFY(!cmd.program.contains(QLatin1String("RunUBT"), Qt::CaseInsensitive));
    }

    void resolvesRunUatFromEngineRoot()
    {
        const QString p = UatCommandBuilder::runUatPath(
            QStringLiteral("C:/Program Files/Epic Games/UE_5.4"));
        QCOMPARE(p, QStringLiteral(
            "C:/Program Files/Epic Games/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    void toleratesTrailingSlash()
    {
        QCOMPARE(UatCommandBuilder::runUatPath(QStringLiteral("C:/UE_5.4/")),
                 QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    void toleratesPathAlreadyPointingAtTheBatchFile()
    {
        // The legacy settings dialog stored the .bat path itself.
        const QString direct =
            QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat");
        QCOMPARE(UatCommandBuilder::runUatPath(direct), direct);
    }

    void toleratesPathPointingAtBatchFilesDirectory()
    {
        QCOMPARE(UatCommandBuilder::runUatPath(
                     QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles")),
                 QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    void emptyEnginePathYieldsInvalidCommand()
    {
        BuildTask t = sampleTask();
        t.enginePath.clear();
        QVERIFY(!UatCommandBuilder::build(t).isValid());
    }

    // ── Argument quoting ──────────────────────────────────────────────────

    void argumentsCarryNoLiteralQuotes()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        // QProcess quotes arguments itself; embedding quotes here would make
        // them part of the value and UAT would not find the plugin.
        for (const QString &arg : cmd.arguments)
            QVERIFY2(!arg.contains(QLatin1Char('"')),
                     qPrintable(QStringLiteral("argument carries a literal quote: %1").arg(arg)));
    }

    void pluginArgumentIsTheRawPath()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        const QString expected =
            QStringLiteral("-Plugin=") +
            QDir::toNativeSeparators(QStringLiteral("C:/Projects/EOSAuth/EOSAuth.uplugin"));
        QVERIFY(cmd.arguments.contains(expected));
    }

    // ── Platforms ─────────────────────────────────────────────────────────

    void allPlatformsGoIntoASingleInvocation()
    {
        // One task builds every platform at once: UAT compiles shared modules
        // once and packages them together, which is what FAB expects.
        const auto cmd = UatCommandBuilder::build(sampleTask());
        QVERIFY(cmd.arguments.contains(QStringLiteral("-TargetPlatforms=Win64+Android")));
    }

    void emptyPlatformListFallsBackToWin64()
    {
        QCOMPARE(UatCommandBuilder::targetPlatformsValue({}), QStringLiteral("Win64"));
    }

    void duplicatePlatformsAreCollapsed()
    {
        QCOMPARE(UatCommandBuilder::targetPlatformsValue(
                     { QStringLiteral("Win64"), QStringLiteral("Win64"),
                       QStringLiteral("Linux") }),
                 QStringLiteral("Win64+Linux"));
    }

    // ── Profile ───────────────────────────────────────────────────────────

    void productionProfileAddsRocket()
    {
        BuildTask t = sampleTask();
        t.profile = BuildProfile::Production;
        QVERIFY(UatCommandBuilder::build(t).arguments.contains(QStringLiteral("-Rocket")));
    }

    void debugProfileOmitsRocket()
    {
        BuildTask t = sampleTask();
        t.profile = BuildProfile::Debug;
        QVERIFY(!UatCommandBuilder::build(t).arguments.contains(QStringLiteral("-Rocket")));
    }

    // ── Naming ────────────────────────────────────────────────────────────

    void packageNameFollowsLegacyConvention()
    {
        QCOMPARE(sampleTask().packageName(), QStringLiteral("EOSAuth_UE5.4_v1.0"));
    }

    void packageNameDoesNotDoubleThePrefix()
    {
        BuildTask t = sampleTask();
        t.jobVersion = QStringLiteral("v2.1");
        QCOMPARE(t.packageName(), QStringLiteral("EOSAuth_UE5.4_v2.1"));
    }

    void concurrentTasksOfSameJobUseDistinctStagingDirs()
    {
        // This is what makes parallel execution safe without any locking.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.ueVersion = QStringLiteral("5.5");
        QVERIFY(a.stagingDir() != b.stagingDir());
    }

    void waitsForTheUatMutexRatherThanDying()
    {
        // AutomationTool holds a mutex per engine installation. One started
        // outside this application -- from the editor, or a script -- would
        // otherwise kill ours instantly with "A conflicting instance of
        // AutomationTool is already running". A real build failed on exactly
        // that before the flag was added.
        QVERIFY(UatCommandBuilder::build(sampleTask()).arguments
                    .contains(QStringLiteral("-WaitForUATMutex")));
    }

    void tasksOnTheSameEngineShareAResourceKey()
    {
        // The scheduler relies on this to keep two UAT runs off one engine.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.jobName = QStringLiteral("Other");
        QCOMPARE(a.resourceKey(), b.resourceKey());
    }

    void tasksOnDifferentEnginesHaveDistinctResourceKeys()
    {
        // This is where genuine parallelism lives.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.enginePath = QStringLiteral("C:/Program Files/Epic Games/UE_5.5");
        QVERIFY(a.resourceKey() != b.resourceKey());
    }

    void resourceKeyIgnoresPathSpellingDifferences()
    {
        // Backslashes, case and a trailing slash all name the same engine.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.enginePath = QString::fromLatin1("c:\\Program Files\\Epic Games\\UE_5.4\\");
        QCOMPARE(a.resourceKey(), b.resourceKey());
    }

    void extraArgumentsArePassedThrough()
    {
        const auto cmd = UatCommandBuilder::build(
            sampleTask(), { QStringLiteral("-StrictIncludes") });
        QVERIFY(cmd.arguments.contains(QStringLiteral("-StrictIncludes")));
    }
};

QTEST_APPLESS_MAIN(tst_UatCommandBuilder)
#include "tst_uatcommandbuilder.moc"
