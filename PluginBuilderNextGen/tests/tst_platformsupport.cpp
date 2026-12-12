// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/config/PlatformSupport.h"

#include <QDir>
#include <QTest>

using namespace pb;

/*!
 * \brief Pre-flight check on target platforms.
 *
 * EN: Ticking a platform this machine cannot build does not fail fast. UAT
 *     compiles the host platform first -- all seventeen modules, happily --
 *     and only then reports "Platform X is not a valid platform to build",
 *     seventy seconds in, marking the whole job failed although the part that
 *     mattered had succeeded. These cases pin the check that now runs before
 *     UAT is launched.
 *
 *     The rules are conservative by design: they answer "is this obviously
 *     impossible", not "is this guaranteed to work". Being wrong permissively
 *     only restores the old behaviour of hearing it from UAT; being wrong
 *     strictly would block a build that would have succeeded.
 *
 * FR: Cocher une plateforme que la machine ne sait pas construire n echoue pas
 *     tout de suite. UAT compile d abord la plateforme hote -- les dix-sept
 *     modules, sans probleme -- et ne signale qu ensuite "Platform X is not a
 *     valid platform to build", soixante-dix secondes plus tard, marquant le
 *     job entier en echec alors que l essentiel avait reussi. Ces cas figent
 *     la verification qui precede desormais le lancement d UAT.
 *
 *     Les regles sont prudentes a dessein : elles repondent a "est-ce
 *     manifestement impossible", pas a "est-ce garanti de marcher". Se tromper
 *     dans le sens permissif ne fait que retrouver l ancien comportement ; se
 *     tromper dans le sens strict bloquerait un build qui aurait abouti.
 */
class tst_PlatformSupport : public QObject
{
    Q_OBJECT

private slots:
    // EN: On Windows, Win64 is always considered buildable.
    // FR: Sous Windows, Win64 est toujours considere constructible.
    void hostPlatformIsAlwaysAvailable()
    {
#ifdef Q_OS_WIN
        QVERIFY(PlatformSupport::isAvailable(QStringLiteral("Win64")));
#endif
    }

    // EN: Mac, IOS and TVOS are refused off macOS, with the platform named in the reason.
    // FR: Mac, IOS et TVOS sont refuses hors macOS, avec la plateforme nommee dans la raison.
    void applePlatformsAreRejectedAwayFromMacOs()
    {
#ifndef Q_OS_MACOS
        for (const QString &platform : {QStringLiteral("Mac"),
                                        QStringLiteral("IOS"),
                                        QStringLiteral("TVOS")}) {
            QVERIFY2(!PlatformSupport::isAvailable(platform), qPrintable(platform));
            // The reason has to name the platform, or a combined message is
            // useless when three are ticked at once.
            QVERIFY(PlatformSupport::unavailableReason(platform).contains(platform));
        }
#endif
    }

    // EN: Platform names are matched case-insensitively.
    // FR: Les noms de plateforme sont compares sans tenir compte de la casse.
    void platformNamesAreCaseInsensitive()
    {
#ifndef Q_OS_MACOS
        QVERIFY(!PlatformSupport::isAvailable(QStringLiteral("mac")));
        QVERIFY(!PlatformSupport::isAvailable(QStringLiteral("iOS")));
#endif
    }

    // EN: Unknown and console platforms are assumed available, so UAT decides and an NDA build is not blocked.
    // FR: Les plateformes inconnues et console sont supposees disponibles : UAT decide, sans bloquer un build sous NDA.
    void unknownPlatformsAreLeftToUat()
    {
        // A console platform behind an NDA has its own installation rules.
        // Guessing would block a build that works.
        QVERIFY(PlatformSupport::isAvailable(QStringLiteral("SomeConsole")));
        QVERIFY(PlatformSupport::isAvailable(QString()));
    }

    // EN: An available platform has an empty reason.
    // FR: Une plateforme disponible a une raison vide.
    void reasonIsEmptyForAnAvailablePlatform()
    {
        QVERIFY(PlatformSupport::unavailableReason(QStringLiteral("SomeConsole")).isEmpty());
    }

    // EN: unavailablePlatforms() returns only the blocked entries from a mixed list.
    // FR: unavailablePlatforms() ne renvoie que les entrees bloquees d une liste mixte.
    void listsOnlyTheBlockedPlatforms()
    {
        const QStringList targets{QStringLiteral("Win64"),
                                  QStringLiteral("SomeConsole"),
                                  QStringLiteral("Mac")};
        const QStringList blocked = PlatformSupport::unavailablePlatforms(targets);

        QVERIFY(!blocked.contains(QStringLiteral("Win64")));
        QVERIFY(!blocked.contains(QStringLiteral("SomeConsole")));
#ifndef Q_OS_MACOS
        QVERIFY(blocked.contains(QStringLiteral("Mac")));
#endif
    }

    // EN: describeUnavailable() is empty when every target is buildable or the list is empty.
    // FR: describeUnavailable() est vide quand toutes les cibles sont constructibles ou la liste vide.
    void descriptionIsEmptyWhenEverythingIsBuildable()
    {
        QVERIFY(PlatformSupport::describeUnavailable(
                    {QStringLiteral("Win64")}).isEmpty());
        QVERIFY(PlatformSupport::describeUnavailable({}).isEmpty());
    }

    // EN: A combined message names every blocked platform, not just the first.
    // FR: Un message combine nomme chaque plateforme bloquee, pas seulement la premiere.
    void descriptionCoversEveryBlockedPlatform()
    {
#ifndef Q_OS_MACOS
        const QString text = PlatformSupport::describeUnavailable(
            {QStringLiteral("Win64"), QStringLiteral("Mac"), QStringLiteral("IOS")});
        QVERIFY(!text.isEmpty());
        QVERIFY(text.contains(QLatin1String("Mac")));
        QVERIFY(text.contains(QLatin1String("IOS")));
#endif
    }

    // EN: A stale NDKROOT is reported with the offending path, the commonest Android breakage.
    // FR: Un NDKROOT perime est signale avec le chemin fautif, la panne Android la plus courante.
    void aDanglingNdkRootIsNamedInTheReason()
    {
        // The most common Android breakage by far: NDKROOT still points at an
        // NDK that has been upgraded away. The variable is set and the SDK
        // directory is there, so a looser check passes while UBT reports
        // "Android - buildable: False" with no hint as to why.
        const QByteArray previous = qgetenv("NDKROOT");
        qputenv("NDKROOT", QByteArrayLiteral("C:/definitely/not/an/ndk"));

        const QString reason = PlatformSupport::unavailableReason(
            QStringLiteral("Android"));
        QVERIFY(!reason.isEmpty());
        QVERIFY(reason.contains(QLatin1String("NDKROOT")));
        // The offending path is quoted so the fix is obvious.
        QVERIFY(reason.contains(QLatin1String("not/an/ndk")));

        if (previous.isEmpty()) qunsetenv("NDKROOT");
        else                    qputenv("NDKROOT", previous);
    }

    // EN: An existing NDKROOT is left to UAT instead of being second-guessed.
    // FR: Un NDKROOT existant est laisse a UAT au lieu d etre remis en cause.
    void anExistingNdkRootIsLeftToUat()
    {
        const QByteArray previous = qgetenv("NDKROOT");
        qputenv("NDKROOT", QDir::currentPath().toUtf8());

        QVERIFY(PlatformSupport::isAvailable(QStringLiteral("Android")));

        if (previous.isEmpty()) qunsetenv("NDKROOT");
        else                    qputenv("NDKROOT", previous);
    }

    // EN: Whitespace around a platform name is ignored.
    // FR: Les espaces autour d un nom de plateforme sont ignores.
    void whitespaceAroundNamesIsIgnored()
    {
#ifndef Q_OS_MACOS
        QVERIFY(!PlatformSupport::isAvailable(QStringLiteral("  Mac  ")));
#endif
    }
};

QTEST_APPLESS_MAIN(tst_PlatformSupport)
#include "tst_platformsupport.moc"
