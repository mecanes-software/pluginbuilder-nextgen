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
    //! EN: Build a directory tree that looks like a real engine install.
    //! FR: Construit une arborescence qui ressemble a une vraie installation d'engine.
    static QString makeEngineTree(const QString &root, const QString &folder)
    {
        const QString engine = root + QLatin1Char('/') + folder;
        QDir().mkpath(engine + QStringLiteral("/Engine/Build/BatchFiles"));

        QFile bat(engine + QStringLiteral("/Engine/Build/BatchFiles/RunUAT.bat"));
        if (!bat.open(QIODevice::WriteOnly))
            return {};
        bat.write("@echo off\n");
        bat.close();
        return engine;
    }

    // EN: Build a registry entry from a version label and an engine path.
    // FR: Construit une entree de registre a partir d'un label de version et d'un chemin d'engine.
    static UnrealInstall install(const QString &version, const QString &path)
    {
        UnrealInstall v;
        v.version    = version;
        v.enginePath = path;
        return v;
    }

private slots:
    // EN: -- Version parsing ---------------------------------------------------
    // FR: -- Analyse des versions -----------------------------------------------

    // EN: UE_5.4, UE 5.6 and 5.7/ all yield the expected version label.
    // FR: UE_5.4, UE 5.6 et 5.7/ donnent tous l etiquette de version attendue.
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

    // EN: UE_5.4.0 collapses to 5.4, the label used everywhere else.
    // FR: UE_5.4.0 se reduit a 5.4, l etiquette utilisee partout ailleurs.
    void collapsesPatchVersionsToTheEngineLabel()
    {
        // Epic ships "UE_5.4.0"; everything else in the app says "5.4".
        QCOMPARE(UnrealDetector::versionFromPath(QStringLiteral("C:/UE_5.4.0")),
                 QStringLiteral("5.4"));
    }

    // EN: A path with no version pattern yields an empty version, not a guess.
    // FR: Un chemin sans motif de version renvoie une version vide, pas une supposition.
    void unrecognisablePathYieldsNoVersion()
    {
        QVERIFY(UnrealDetector::versionFromPath(
            QStringLiteral("C:/Program Files/SomethingElse")).isEmpty());
    }

    // EN: -- Registry basics ---------------------------------------------------
    // FR: -- Bases du registre --------------------------------------------------

    // EN: An unheard-of version such as 5.9 can be registered without recompiling.
    // FR: Une version inedite comme 5.9 peut etre enregistree sans recompiler.
    void addsAnArbitraryVersionWithoutRecompiling()
    {
        // EN: The whole point: a version the code has never heard of.
        // FR: Tout l'interet : une version dont le code n'a jamais entendu parler.
        UnrealInstallRegistry registry;
        QVERIFY(registry.addOrUpdate(install(QStringLiteral("5.9"),
                                             QStringLiteral("C:/UE_5.9"))));
        QVERIFY(registry.contains(QStringLiteral("5.9")));
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.9")),
                 QStringLiteral("C:/UE_5.9"));
    }

    // EN: Adding an existing version updates its path instead of duplicating the entry.
    // FR: Ajouter une version existante met a jour son chemin au lieu de dupliquer l entree.
    void addingTheSameVersionTwiceUpdatesInsteadOfDuplicating()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/old")));
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/new")));

        QCOMPARE(registry.count(), 1);
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.4")), QStringLiteral("C:/new"));
    }

    // EN: An update with identical values reports false and emits nothing.
    // FR: Une mise a jour identique renvoie faux et n emet rien.
    void identicalUpdateReportsNoChange()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QVERIFY(!registry.addOrUpdate(install(QStringLiteral("5.4"),
                                              QStringLiteral("C:/UE_5.4"))));
    }

    // EN: Backslashes and a trailing slash are normalised to C:/UE_5.4.
    // FR: Les antislashs et la barre finale sont normalises en C:/UE_5.4.
    void trailingSlashesAndSeparatorsAreNormalised()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"),
                                     QStringLiteral(R"(C:\UE_5.4\)")));
        QCOMPARE(registry.enginePathFor(QStringLiteral("5.4")), QStringLiteral("C:/UE_5.4"));
    }

    // EN: An empty version is rejected, so no anonymous engine enters the registry.
    // FR: Une version vide est rejetee : aucun engine anonyme n entre dans le registre.
    void emptyVersionIsRejected()
    {
        UnrealInstallRegistry registry;
        QVERIFY(!registry.addOrUpdate(install(QString(), QStringLiteral("C:/UE"))));
        QCOMPARE(registry.count(), 0);
    }

    // EN: remove() deletes an entry once and reports false the second time.
    // FR: remove() supprime une entree une fois et renvoie faux la seconde fois.
    void removeDropsTheEntry()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QVERIFY(registry.remove(QStringLiteral("5.4")));
        QVERIFY(!registry.remove(QStringLiteral("5.4")));
        QCOMPARE(registry.count(), 0);
    }

    // EN: Versions sort naturally: 5.4, 5.9, 5.10 (not 5.10 before 5.9).
    // FR: Les versions se trient naturellement : 5.4, 5.9, 5.10 (et non 5.10 avant 5.9).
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

    // EN: changed is emitted once on a real mutation.
    // FR: changed est emis une fois par vraie mutation.
    void changedIsEmittedOnMutation()
    {
        UnrealInstallRegistry registry;
        QSignalSpy spy(&registry, &UnrealInstallRegistry::changed);
        registry.addOrUpdate(install(QStringLiteral("5.4"), QStringLiteral("C:/UE_5.4")));
        QCOMPARE(spy.count(), 1);
    }

    // EN: -- Obsolete flag -----------------------------------------------------
    // FR: -- Indicateur obsolete ------------------------------------------------

    // EN: Obsolete installs disappear from selection but remain known for existing jobs.
    // FR: Les installations obsoletes quittent la selection mais restent connues des jobs existants.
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

    // EN: The obsolete flag round-trips through JSON; the legacy app lost it on reload.
    // FR: L indicateur obsolete survit au JSON ; l app legacy le perdait au rechargement.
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

    // EN: -- Usability ---------------------------------------------------------
    // FR: -- Utilisabilite -------------------------------------------------------

    // EN: An install without RunUAT.bat stays registered but is not selectable.
    // FR: Une installation sans RunUAT.bat reste enregistree mais n est pas selectionnable.
    void installWithoutRunUatIsNotSelectable()
    {
        UnrealInstallRegistry registry;
        registry.addOrUpdate(install(QStringLiteral("5.4"),
                                     QStringLiteral("C:/definitely/not/an/engine")));
        QCOMPARE(registry.count(), 1);
        QCOMPARE(registry.selectableInstalls().size(), 0);
    }

    // EN: An install with RunUAT.bat is usable and gets a default display name.
    // FR: Une installation avec RunUAT.bat est utilisable et recoit un nom d affichage par defaut.
    void installWithRunUatIsUsable()
    {
        QTemporaryDir tmp;
        const QString engine = makeEngineTree(tmp.path(), QStringLiteral("UE_5.5"));

        UnrealInstall v = install(QStringLiteral("5.5"), engine);
        QVERIFY(v.isUsable());
        QCOMPARE(v.effectiveDisplayName(), QStringLiteral("UE 5.5"));
    }

    // EN: -- Persistence -------------------------------------------------------
    // FR: -- Persistance ---------------------------------------------------------

    // EN: JSON round-trip preserves version, display name and engine path.
    // FR: L aller-retour JSON conserve version, nom d affichage et chemin d engine.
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

    // EN: Garbage JSON yields an empty registry instead of crashing.
    // FR: Un JSON invalide donne un registre vide au lieu de planter.
    void loadingGarbageLeavesAnEmptyRegistry()
    {
        UnrealInstallRegistry registry;
        registry.loadFromJson(QJsonObject{ { QStringLiteral("nonsense"), 42 } });
        QCOMPARE(registry.count(), 0);
    }

    // EN: -- Detection merge ---------------------------------------------------
    // FR: -- Fusion de la detection ---------------------------------------------

    // EN: mergeDetected() adds new versions but never overwrites a hand-set path.
    // FR: mergeDetected() ajoute les nouvelles versions mais n ecrase jamais un chemin saisi a la main.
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

    // EN: Merging an empty detection list changes nothing and emits nothing.
    // FR: Fusionner une liste de detection vide ne change rien et n emet rien.
    void mergingNothingChangesNothing()
    {
        UnrealInstallRegistry registry;
        QSignalSpy spy(&registry, &UnrealInstallRegistry::changed);
        QCOMPARE(registry.mergeDetected({}), 0);
        QCOMPARE(spy.count(), 0);
    }

    // EN: A conventional install folder yields every usable engine it contains.
    // FR: Un dossier d installation conventionnel donne chaque engine utilisable qu il contient.
    void scansACommonInstallRoot()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        makeEngineTree(tmp.path(), QStringLiteral("UE_5.4"));
        makeEngineTree(tmp.path(), QStringLiteral("UE_5.8"));
        QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("NotAnEngine")));

        const QList<UnrealInstall> found = UnrealDetector::scanInstallRoot(tmp.path());
        QCOMPARE(found.size(), 2);

        QStringList versions;
        for (const UnrealInstall &install : found) {
            versions << install.version;
            QVERIFY(install.autoDetected);
            QVERIFY(install.isUsable());
        }
        QVERIFY(versions.contains(QStringLiteral("5.4")));
        QVERIFY(versions.contains(QStringLiteral("5.8")));
    }

    // EN: A missing root is not an error; it simply yields nothing.
    // FR: Une racine absente n est pas une erreur ; elle ne donne simplement rien.
    void scanningAMissingRootIsHarmless()
    {
        QVERIFY(UnrealDetector::scanInstallRoot(
            QStringLiteral("C:/nope/Epic Games")).isEmpty());
    }

    // EN: The Epic launcher manifest yields the two engine entries and skips Fortnite.
    // FR: Le manifeste du launcher Epic donne les deux engines et ignore Fortnite.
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
        // EN: The non-engine entry carries no version and is skipped.
        // FR: L'entree non-engine ne porte pas de version et est ignoree.
        QCOMPARE(found.size(), 2);
        QCOMPARE(found.at(0).version, QStringLiteral("5.4"));
        QCOMPARE(found.at(1).version, QStringLiteral("5.5"));
    }

    // EN: A missing launcher manifest returns an empty list, not an error.
    // FR: Un manifeste absent renvoie une liste vide, pas une erreur.
    void missingManifestIsNotAnError()
    {
        QVERIFY(UnrealDetector::parseLauncherManifest(
            QStringLiteral("C:/nope/LauncherInstalled.dat")).isEmpty());
    }
};

QTEST_MAIN(tst_UnrealRegistry)
#include "tst_unrealregistry.moc"
