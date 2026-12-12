// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "App/updatechecker.h"

#include <QTest>

/*!
 * \brief Version ordering used by the update check.
 *
 * EN: Only the comparison is tested, and on purpose: it is the part that can
 *     be wrong in a way nobody notices. A network round trip to GitHub would
 *     make the suite slow, flaky and dependent on a published release, while
 *     proving nothing about the rule that actually matters -- whether 0.10.0
 *     is treated as newer than 0.9.0.
 *
 * FR: Seule la comparaison est testee, et volontairement : c est la partie qui
 *     peut se tromper sans que personne ne le remarque. Un aller-retour reseau
 *     vers GitHub rendrait la suite lente, instable et dependante d une
 *     release publiee, sans rien prouver sur la regle qui compte vraiment --
 *     savoir si 0.10.0 est bien considere comme plus recent que 0.9.0.
 */
class tst_UpdateChecker : public QObject
{
    Q_OBJECT

private slots:
    // EN: Ordinary dotted versions compare in the expected direction and are equal to themselves.
    // FR: Des versions pointees ordinaires se comparent dans le bon sens et sont egales a elles-memes.
    void comparesOrdinaryVersions()
    {
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("0.2.1"),
                                               QStringLiteral("0.3.0")) < 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("0.3.0"),
                                               QStringLiteral("0.2.1")) > 0);
        QCOMPARE(UpdateChecker::compareVersions(QStringLiteral("1.0.0"),
                                                QStringLiteral("1.0.0")), 0);
    }

    // EN: 0.10.0 is newer than 0.9.0: comparison is numeric, not textual.
    // FR: 0.10.0 est plus recente que 0.9.0 : la comparaison est numerique, pas textuelle.
    void comparesNumericallyNotAlphabetically()
    {
        // The classic trap: as text, "0.10.0" sorts before "0.9.0".
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("0.9.0"),
                                               QStringLiteral("0.10.0")) < 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("1.2.9"),
                                               QStringLiteral("1.2.10")) < 0);
    }

    // EN: A leading v or V from a GitHub tag is ignored.
    // FR: Un v ou V initial d un tag GitHub est ignore.
    void toleratesTheGitTagPrefix()
    {
        // GitHub returns tag_name like "v0.3.0".
        QCOMPARE(UpdateChecker::compareVersions(QStringLiteral("0.3.0"),
                                                QStringLiteral("v0.3.0")), 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("v0.2.0"),
                                               QStringLiteral("V0.3.0")) < 0);
    }

    // EN: Missing components count as zero: 1.2 equals 1.2.0.
    // FR: Les composants absents valent zero : 1.2 egale 1.2.0.
    void missingComponentsCountAsZero()
    {
        QCOMPARE(UpdateChecker::compareVersions(QStringLiteral("1.2"),
                                                QStringLiteral("1.2.0")), 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("1.2"),
                                               QStringLiteral("1.2.1")) < 0);
    }

    // EN: A pre-release suffix is ignored, so 1.2.0-beta.1 compares as 1.2.0.
    // FR: Un suffixe de prerelease est ignore : 1.2.0-beta.1 se compare comme 1.2.0.
    void preReleaseSuffixesCompareAsTheirBaseVersion()
    {
        QCOMPARE(UpdateChecker::compareVersions(QStringLiteral("1.2.0-beta.1"),
                                                QStringLiteral("1.2.0")), 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("1.2.0-rc1"),
                                               QStringLiteral("1.3.0")) < 0);
    }

    // EN: Four-component legacy tags such as 0.2.0.2 are ordered correctly.
    // FR: Les tags legacy a quatre composants comme 0.2.0.2 sont ordonnes correctement.
    void handlesFourComponentVersions()
    {
        // The legacy project used tags like 0.2.0.2.
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("0.2.0.1"),
                                               QStringLiteral("0.2.0.2")) < 0);
    }

    // EN: An unparseable tag is never announced as newer than a valid version.
    // FR: Un tag illisible n est jamais annonce comme plus recent qu une version valide.
    void garbageIsNeverNewerThanAValidVersion()
    {
        // An unparseable tag must not be announced as an update.
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("1.0.0"),
                                               QStringLiteral("not-a-version")) > 0);
        QVERIFY(UpdateChecker::compareVersions(QStringLiteral("1.0.0"),
                                               QString()) > 0);
    }

    // EN: Two empty versions are equivalent.
    // FR: Deux versions vides sont equivalentes.
    void emptyVersionsAreEquivalent()
    {
        QCOMPARE(UpdateChecker::compareVersions(QString(), QString()), 0);
    }

    // EN: Surrounding whitespace does not affect comparison.
    // FR: Les espaces autour n affectent pas la comparaison.
    void whitespaceIsIgnored()
    {
        QCOMPARE(UpdateChecker::compareVersions(QStringLiteral("  1.2.3 "),
                                                QStringLiteral("1.2.3")), 0);
    }

    // EN: A fresh checker reports no update, is not checking, and exposes its current version.
    // FR: Un verificateur neuf ne signale aucune mise a jour, ne verifie pas et expose sa version courante.
    void freshCheckerReportsNoUpdate()
    {
        // Before any check has run, nothing may claim an update exists.
        UpdateChecker checker(QStringLiteral("0.3.0"));
        QVERIFY(!checker.updateAvailable());
        QVERIFY(!checker.checking());
        QCOMPARE(checker.currentVersion(), QStringLiteral("0.3.0"));
        QVERIFY(checker.latestVersion().isEmpty());
    }
};

QTEST_MAIN(tst_UpdateChecker)
#include "tst_updatechecker.moc"
