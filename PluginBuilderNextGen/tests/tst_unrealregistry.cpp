// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/config/UnrealInstallRegistry.h"
#include "TestFormatting.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace pb;

/*!
 * \brief Dynamic registry of Unreal Engine installations.
 *
 * EN: These tests pin the fix for the sharpest regression against the legacy
 *     application: engine versions had become five hard-coded properties, so
 *     UE 5.6 could not be added without recompiling. Identity by version
 *     string, natural ordering, and the merge rule that a detected
 *     installation never overwrites a hand-set path are all covered here.
 *
 * FR: Ces tests figent la correction de la regression la plus nette face au
 *     logiciel legacy : les versions d engine etaient devenues cinq
 *     proprietes codees en dur, si bien qu UE 5.6 ne pouvait pas etre ajoute
 *     sans recompiler. L identite par chaine de version, l ordre naturel, et
 *     la regle de fusion selon laquelle une installation detectee n ecrase
 *     jamais un chemin saisi a la main sont tous couverts ici.
 */
class tst_UnrealRegistry : public QObject
{
    Q_OBJECT

private:
    //! Build a directory tree that looks like a real engine install.
    static QString makeEngineTree(const QString &root, const QString &folder)
    {
        const QString engine = root + QLatin1Char('/') + folder;
        QDir().mkpath(engine + QStringLiteral("/Engine/Build/BatchFiles"));

        QFile bat(engine + QStringLiteral("/Engine/Build/BatchFiles/RunUAT.bat"));
        bat.open(QIODevice::WriteOnly);
        bat.write("@echo off\n");
        bat.close();
        return engine;
    }

    static UnrealInstall install(const QString &version, const QString &path)
    {
        UnrealInstall v;
        v.version    = version;
        v.enginePath = path;
        return v;
    }

private slots:
    // -- Version parsing ---------------------------------------------------

    void derivesVersionFromCommonPathLayouts()
    {
        QCOMPARE(UnrealDetector::versionFromPath(
                     QStringLiteral("C:/Program Files/Epic Games/UE_5.4")),
                 QStringLiteral("5.4"));
        QCOMPARE(UnrealDetector::versionFromPath(QStringLiteral("D:/Engines/UE 5.6")),
                 QStringLiteral("5.6"));
        QCOMPARE(UnrealDetector::versionFromPath(QStringLiteral("D:/Engines/5.7/")),
                 QStringLiteral("5.7"));
    }

    void collapsesPatchVersionsToTheEngineLabel()
    {
        // Epic ships "UE_5.4.0"; everything else in the app says "5.4".
        QCOMPARE(UnrealDetector::versionFromPath(QStringLiteral("C:/UE_5.4.0")),
                 QStringLiteral("5.4"));
    }

    void unrecognisablePathYieldsNoVersion()
    {
        QVERIFY(UnrealDetector::versionFromPath(
            QStringLiteral("C:/Program Files/SomethingElse")).isEmpty());
    }

    // -- Registry basics ---------------------------------------------------

    void addsAnArbitraryVersionWithoutRecompiling()
    {
        // The whole point: a version the code has never heard of.
        UnrealInstallRegistry registry;
        QVERIFY(registry.addOrUpdate(install(QStringLiteral("5.9"),
                                             QStringLiteral("C:/UE_5.9"))));
        QVERIFY(registry.contains(QStringLiteral("5.9")));
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.9")),
                 QStringLiteral("C:/UE_5.9"));
    }

    void addingTheSameVersionTwiceUpdatesInsteadOfDuplicating()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/old")));
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/new")));

        QCOMPARE(registry.count(), 1);
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.4")), QStringLiteral("C:/new"));
    }

    void identicalUpdateReportsNoChange()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QVERIFY(!registry.addOrUpdate(install(QStringLiteral("5.4"),
                                              QStringLiteral("C:/UE_5.4"))));
    }

    void trailingSlashesAndSeparatorsAreNormalised()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"),
                                     QStringLiteral(R"(C:\UE_5.4\)")));
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.4")), QStringLiteral("C:/UE_5.4"));
    }

    void emptyVersionIsRejected()
    {
        UnrealInstallRegistry registry;
        QVERIFY(!registry.addOrUpdate(install(QString(), QStringLiteral("C:/UE"))));
        QCOMPARE(registry.count(), 0);
    }

    void removeDropsTheEntry()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QVERIFY(registry.remove(QStringLiteral("5.4")));
        QVERIFY(!registry.remove(QStringLiteral("5.4")));
        QCOMPARE(registry.count(), 0);
    }

    void versionsAreOrderedNaturally()
    {
        // "5.10" is newer than "5.9"; a plain string sort gets this wrong.
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.10"), QStringLiteral("C:/a")));
        registry.addOrUpdate(install(QStringLiteral("5.9"),  QStringLiteral("C:/b")));
        registry.addOrUpdate(install(QStringLiteral("5.4"),  QStringLiteral("C:/c")));

        QStringList order;
        for (const UnrealInstall &v : registry.installs())
            order << v.version;

        QStringList expected;
        expected << QStringLiteral("5.4") << QStringLiteral("5.9") << QStringLiteral("5.10");
        QCOMPARE(order, expected);
    }

    void changedIsEmittedOnMutation()
    {
        UnrealInstallRegistry registry;
        QSignalSpy spy(&registry, &UnrealInstallRegistry::changed);
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QCOMPARE(spy.count(), 1);
    }

    // -- Obsolete flag -----------------------------------------------------

    void obsoleteInstallsAreExcludedFromSelection()
    {
        QTemporaryDir tmp;
        const QString engine = makeEngineTree(tmp.path(), QStringLiteral("UE_5.4"));

        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), engine));
        QCOMPARE(registry.selectableInstalls().size(), 1);

        QVERIFY(registry.setObsolete(QStringLiteral("5.4"), true));
        QCOMPARE(registry.selectableInstalls().size(), 0);
        // Still known, so existing jobs referencing it keep resolving.
        QVERIFY(registry.contains(QStringLiteral("5.4")));
    }

    void obsoleteFlagSurvivesSerialisation()
    {
        // In the legacy app isObsolete styled the UI but was never written to
        // JSON, so it was always false on reload.
        UnrealInstallRegistry a;
        a.addOrUpdate(install(QStringLiteral("5.1"), QStringLiteral("C:/UE_5.1")));
        a.setObsolete(QStringLiteral("5.1"), true);

        UnrealInstallRegistry b;
        b.loadFromJson(a.toJson());
        QCOMPARE(b.count(), 1);
        QVERIFY(b.installs().first().obsolete);
    }

    // -- Usability ---------------------------------------------------------

    void installWithoutRunUatIsNotSelectable()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"),
                                     QStringLiteral("C:/definitely/not/an/engine")));
        QCOMPARE(registry.count(), 1);
        QCOMPARE(registry.selectableInstalls().size(), 0);
    }

    void installWithRunUatIsUsable()
    {
        QTemporaryDir tmp;
        const QString engine = makeEngineTree(tmp.path(), QStringLiteral("UE_5.5"));

        UnrealInstall v = install(QStringLiteral("5.5"), engine);
        QVERIFY(v.isUsable());
        QCOMPARE(v.effectiveDisplayName(), QStringLiteral("UE 5.5"));
    }

    // -- Persistence -------------------------------------------------------

    void jsonRoundTripPreservesEverything()
    {
        UnrealInstallRegistry a;
        UnrealInstall v = install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4"));
        v.displayName = QStringLiteral("Prod 5.4");
        a.addOrUpdate(v);

        UnrealInstallRegistry b;
        b.loadFromJson(a.toJson());

        QCOMPARE(b.count(), 1);
        QCOMPARE(b.installs().first().version,     QStringLiteral("5.4"));
        QCOMPARE(b.installs().first().displayName, QStringLiteral("Prod 5.4"));
        QCOMPARE(b.installs().first().enginePath,  QStringLiteral("C:/UE_5.4"));
    }

    void loadingGarbageLeavesAnEmptyRegistry()
    {
        UnrealInstallRegistry registry;
        registry.loadFromJson(QJsonObject{ { QStringLiteral("nonsense"), 42 } });
        QCOMPARE(registry.count(), 0);
    }

    // -- Detection merge ---------------------------------------------------

    void detectedInstallsNeverOverwriteAHandSetPath()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"),
                                     QStringLiteral("D:/MyCustomBuild")));

        QList<UnrealInstall> detected;
        detected << install(QStringLiteral("5.4"), QStringLiteral("C:/Epic/UE_5.4"))
                 << install(QStringLiteral("5.5"), QStringLiteral("C:/Epic/UE_5.5"));

        QCOMPARE(registry.mergeDetected(detected), 1);   // only 5.5 was new
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.4")),
                 QStringLiteral("D:/MyCustomBuild"));
        QVERIFY(registry.contains(QStringLiteral("5.5")));
    }

    void mergingNothingChangesNothing()
    {
        UnrealInstallRegistry registry;
        QSignalSpy spy(&registry, &UnrealInstallRegistry::changed);
        QCOMPARE(registry.mergeDetected({}), 0);
        QCOMPARE(spy.count(), 0);
    }

    void parsesAnEpicLauncherManifest()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        const QString engine54 = makeEngineTree(tmp.path(), QStringLiteral("UE_5.4"));
        const QString engine55 = makeEngineTree(tmp.path(), QStringLiteral("UE_5.5"));

        const QString json = QStringLiteral(R"({
            "InstallationList": [
                { "InstallLocation": "%1", "AppName": "UE_5.4" },
                { "InstallLocation": "%2", "AppName": "UE_5.5" },
                { "InstallLocation": "C:/Games/Fortnite", "AppName": "Fortnite" }
            ]
        })").arg(engine54, engine55);

        const QString datPath = tmp.path() + QStringLiteral("/LauncherInstalled.dat");
        QFile f(datPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(json.toUtf8());
        f.close();

        const QList<UnrealInstall> found = UnrealDetector::parseLauncherManifest(datPath);
        // The non-engine entry carries no version and is skipped.
        QCOMPARE(found.size(), 2);
        QCOMPARE(found.at(0).version, QStringLiteral("5.4"));
        QCOMPARE(found.at(1).version, QStringLiteral("5.5"));
    }

    void missingManifestIsNotAnError()
    {
        QVERIFY(UnrealDetector::parseLauncherManifest(
            QStringLiteral("C:/nope/LauncherInstalled.dat")).isEmpty());
    }
};

QTEST_MAIN(tst_UnrealRegistry)
#include "tst_unrealregistry.moc"
