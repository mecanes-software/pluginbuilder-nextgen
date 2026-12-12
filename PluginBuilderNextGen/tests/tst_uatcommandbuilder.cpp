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
 * EN: The two regressions guarded here silently broke every build: pointing
 *     at RunUBT instead of RunUAT, and hand-quoting argument values.
 * FR: Les deux regressions gardees ici cassaient silencieusement chaque build :
 *     pointer RunUBT au lieu de RunUAT, et quoter les valeurs a la main.
 */
class tst_UatCommandBuilder : public QObject
{
    Q_OBJECT

private:
    // EN: Build a representative task with two platforms and a spaced engine path.
    // FR: Construit une tache representative avec deux plateformes et un chemin contenant des espaces.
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
    // EN: -- Program resolution ------------------------------------------------
    // FR: -- Resolution du programme --------------------------------------------

    // EN: The program is RunUAT, not RunUBT, which would reject BuildPlugin.
    // FR: Le programme est RunUAT, pas RunUBT, qui rejetterait BuildPlugin.
    void usesRunUatNotRunUbt()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        QVERIFY(cmd.isValid());
        // BuildPlugin is an AutomationTool command; RunUBT.bat would reject it.
        QVERIFY(cmd.program.contains(QLatin1String("RunUAT"), Qt::CaseInsensitive));
        QVERIFY(!cmd.program.contains(QLatin1String("RunUBT"), Qt::CaseInsensitive));
    }

    // EN: RunUAT.bat is resolved under <engine>/Engine/Build/BatchFiles.
    // FR: RunUAT.bat est resolu sous <engine>/Engine/Build/BatchFiles.
    void resolvesRunUatFromEngineRoot()
    {
        const QString p = UatCommandBuilder::runUatPath(
            QStringLiteral("C:/Program Files/Epic Games/UE_5.4"));
        QCOMPARE(p, QStringLiteral(
            "C:/Program Files/Epic Games/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    // EN: A trailing slash on the engine root does not double the separator.
    // FR: Une barre finale sur la racine de l engine ne double pas le separateur.
    void toleratesTrailingSlash()
    {
        QCOMPARE(UatCommandBuilder::runUatPath(QStringLiteral("C:/UE_5.4/")),
                 QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    // EN: A path already pointing at RunUAT.bat is returned unchanged, for legacy settings.
    // FR: Un chemin pointant deja sur RunUAT.bat est renvoye tel quel, pour les reglages legacy.
    void toleratesPathAlreadyPointingAtTheBatchFile()
    {
        // The legacy settings dialog stored the .bat path itself.
        const QString direct =
            QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat");
        QCOMPARE(UatCommandBuilder::runUatPath(direct), direct);
    }

    // EN: A path pointing at BatchFiles gains the RunUAT.bat suffix.
    // FR: Un chemin pointant sur BatchFiles recoit le suffixe RunUAT.bat.
    void toleratesPathPointingAtBatchFilesDirectory()
    {
        QCOMPARE(UatCommandBuilder::runUatPath(
                     QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles")),
                 QStringLiteral("C:/UE_5.4/Engine/Build/BatchFiles/RunUAT.bat"));
    }

    // EN: An empty engine path yields an invalid command instead of a bogus program.
    // FR: Un chemin d engine vide donne une commande invalide au lieu d un programme fantaisiste.
    void emptyEnginePathYieldsInvalidCommand()
    {
        BuildTask t = sampleTask();
        t.enginePath.clear();
        QVERIFY(!UatCommandBuilder::build(t).isValid());
    }

    // EN: -- Argument quoting --------------------------------------------------
    // FR: -- Quoting des arguments ----------------------------------------------

    // EN: Arguments contain no literal quotes: QProcess quotes them, and embedded quotes break the value.
    // FR: Les arguments ne contiennent aucun guillemet litteral : QProcess les ajoute, et des guillemets internes cassent la valeur.
    void argumentsCarryNoLiteralQuotes()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        // QProcess quotes arguments itself; embedding quotes here would make
        // them part of the value and UAT would not find the plugin.
        for (const QString &arg : cmd.arguments)
            QVERIFY2(!arg.contains(QLatin1Char('"')),
                     qPrintable(QStringLiteral("argument carries a literal quote: %1").arg(arg)));
    }

    // EN: -Plugin= carries the raw native path, not a quoted string.
    // FR: -Plugin= porte le chemin natif brut, pas une chaine entre guillemets.
    void pluginArgumentIsTheRawPath()
    {
        const auto cmd = UatCommandBuilder::build(sampleTask());
        const QString expected =
            QStringLiteral("-Plugin=") +
            QDir::toNativeSeparators(QStringLiteral("C:/Projects/EOSAuth/EOSAuth.uplugin"));
        QVERIFY(cmd.arguments.contains(expected));
    }

    // EN: -- Platforms ---------------------------------------------------------
    // FR: -- Plateformes --------------------------------------------------------

    // EN: All platforms share one invocation, so UAT compiles shared modules once for FAB.
    // FR: Toutes les plateformes partagent une invocation : UAT compile les modules partages une fois pour le FAB.
    void allPlatformsGoIntoASingleInvocation()
    {
        // One task builds every platform at once: UAT compiles shared modules
        // once and packages them together, which is what FAB expects.
        const auto cmd = UatCommandBuilder::build(sampleTask());
        QVERIFY(cmd.arguments.contains(QStringLiteral("-TargetPlatforms=Win64+Android")));
    }

    // EN: An empty platform list defaults to Win64.
    // FR: Une liste de plateformes vide retombe sur Win64.
    void emptyPlatformListFallsBackToWin64()
    {
        QCOMPARE(UatCommandBuilder::targetPlatformsValue({}), QStringLiteral("Win64"));
    }

    // EN: Duplicate platforms are collapsed to Win64+Linux.
    // FR: Les plateformes en double sont reduites a Win64+Linux.
    void duplicatePlatformsAreCollapsed()
    {
        QCOMPARE(UatCommandBuilder::targetPlatformsValue(
                     { QStringLiteral("Win64"), QStringLiteral("Win64"),
                       QStringLiteral("Linux") }),
                 QStringLiteral("Win64+Linux"));
    }

    // EN: -- Profile -----------------------------------------------------------
    // FR: -- Profil -------------------------------------------------------------

    // EN: The Production profile adds -Rocket.
    // FR: Le profil Production ajoute -Rocket.
    void productionProfileAddsRocket()
    {
        BuildTask t = sampleTask();
        t.profile = BuildProfile::Production;
        QVERIFY(UatCommandBuilder::build(t).arguments.contains(QStringLiteral("-Rocket")));
    }

    // EN: The Debug profile omits -Rocket.
    // FR: Le profil Debug omet -Rocket.
    void debugProfileOmitsRocket()
    {
        BuildTask t = sampleTask();
        t.profile = BuildProfile::Debug;
        QVERIFY(!UatCommandBuilder::build(t).arguments.contains(QStringLiteral("-Rocket")));
    }

    // EN: -- Naming ------------------------------------------------------------
    // FR: -- Nommage ------------------------------------------------------------

    // EN: packageName() follows the legacy <Name>_UE<Version>_v<Version> convention.
    // FR: packageName() suit la convention legacy <Nom>_UE<Version>_v<Version>.
    void packageNameFollowsLegacyConvention()
    {
        QCOMPARE(sampleTask().packageName(), QStringLiteral("EOSAuth_UE5.4_v1.0"));
    }

    // EN: A version already starting with v is not prefixed twice.
    // FR: Une version commencant deja par v n est pas prefixee deux fois.
    void packageNameDoesNotDoubleThePrefix()
    {
        BuildTask t = sampleTask();
        t.jobVersion = QStringLiteral("v2.1");
        QCOMPARE(t.packageName(), QStringLiteral("EOSAuth_UE5.4_v2.1"));
    }

    // EN: Tasks of one job use distinct staging directories, which makes parallel builds safe without locks.
    // FR: Les taches d un job utilisent des dossiers de staging distincts, ce qui securise le parallelisme sans verrou.
    void concurrentTasksOfSameJobUseDistinctStagingDirs()
    {
        // This is what makes parallel execution safe without any locking.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.ueVersion = QStringLiteral("5.5");
        QVERIFY(a.stagingDir() != b.stagingDir());
    }

    // EN: -WaitForUATMutex is present so a concurrent AutomationTool queues instead of killing the build.
    // FR: -WaitForUATMutex est present pour qu un AutomationTool concurrent patiente au lieu de tuer le build.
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

    // EN: Tasks on one engine share a resource key, which keeps two UAT runs off that engine.
    // FR: Les taches d un meme engine partagent une cle de ressource, qui empeche deux UAT sur cet engine.
    void tasksOnTheSameEngineShareAResourceKey()
    {
        // The scheduler relies on this to keep two UAT runs off one engine.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.jobName = QStringLiteral("Other");
        QCOMPARE(a.resourceKey(), b.resourceKey());
    }

    // EN: Different engines have distinct resource keys, allowing genuine parallelism.
    // FR: Des engines differents ont des cles distinctes, autorisant un vrai parallelisme.
    void tasksOnDifferentEnginesHaveDistinctResourceKeys()
    {
        // This is where genuine parallelism lives.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.enginePath = QStringLiteral("C:/Program Files/Epic Games/UE_5.5");
        QVERIFY(a.resourceKey() != b.resourceKey());
    }

    // EN: Case, backslashes and a trailing slash do not change the resource key.
    // FR: Casse, antislashs et barre finale ne changent pas la cle de ressource.
    void resourceKeyIgnoresPathSpellingDifferences()
    {
        // Backslashes, case and a trailing slash all name the same engine.
        BuildTask a = sampleTask();
        BuildTask b = sampleTask();
        b.enginePath = QString::fromLatin1("c:\\Program Files\\Epic Games\\UE_5.4\\");
        QCOMPARE(a.resourceKey(), b.resourceKey());
    }

    // EN: Extra arguments are appended to the UAT command line.
    // FR: Les arguments supplementaires sont ajoutes a la ligne de commande UAT.
    void extraArgumentsArePassedThrough()
    {
        const auto cmd = UatCommandBuilder::build(
            sampleTask(), { QStringLiteral("-StrictIncludes") });
        QVERIFY(cmd.arguments.contains(QStringLiteral("-StrictIncludes")));
    }
};

QTEST_APPLESS_MAIN(tst_UatCommandBuilder)
#include "tst_uatcommandbuilder.moc"
