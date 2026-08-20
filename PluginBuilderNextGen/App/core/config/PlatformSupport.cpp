// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "PlatformSupport.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

namespace pb {
namespace {

bool envPointsAtADirectory(const QStringList &variables)
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString &name : variables) {
        const QString value = env.value(name);
        if (!value.isEmpty() && QFileInfo(value).isDir())
            return true;
    }
    return false;
}

/*!
 * \brief Why Android cannot be built, empty when nothing obvious blocks it.
 *
 * EN: UnrealBuildTool resolves the NDK through NDKROOT. Checking merely that
 *     ANDROID_HOME exists is not enough, and misses the most common breakage
 *     by far: NDKROOT left pointing at an NDK that has since been upgraded
 *     away. The variable is set, the SDK directory is there, and UBT still
 *     reports "Android - buildable: False" -- with no hint that a stale path
 *     is the reason.
 *
 *     A dangling NDKROOT is therefore called out by name, since the fix is to
 *     repoint one variable.
 *
 * FR: UnrealBuildTool resout le NDK via NDKROOT. Verifier seulement
 *     qu ANDROID_HOME existe ne suffit pas et laisse passer, de loin, la panne
 *     la plus courante : un NDKROOT reste pointe sur un NDK entre-temps mis a
 *     jour. La variable est definie, le dossier du SDK est bien la, et UBT
 *     annonce malgre tout "Android - buildable: False" -- sans indiquer qu un
 *     chemin perime en est la cause.
 *
 *     Un NDKROOT pendant est donc nomme explicitement, la correction tenant a
 *     repointer une seule variable.
 */
QString androidReason()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

    for (const QString &name : {QStringLiteral("NDKROOT"),
                                QStringLiteral("ANDROID_NDK_ROOT")}) {
        const QString value = env.value(name);
        if (value.isEmpty())
            continue;
        if (QFileInfo(value).isDir())
            return {};                       // Looks usable; UAT decides.
        return QStringLiteral("Android cannot be built: %1 points at \"%2\", "
                              "which does not exist. Repoint it at an installed "
                              "NDK.").arg(name, value);
    }

    // No NDK variable at all: fall back to an NDK inside the SDK directory.
    for (const QString &name : {QStringLiteral("ANDROID_HOME"),
                                QStringLiteral("ANDROID_SDK_ROOT")}) {
        const QString sdk = env.value(name);
        if (sdk.isEmpty())
            continue;
        const QDir ndkDir(sdk + QStringLiteral("/ndk"));
        if (ndkDir.exists()
            && !ndkDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty())
            return {};
    }

    return QStringLiteral("Android needs the Android SDK and NDK. Install them "
                          "through the Unreal Engine installer, then set "
                          "NDKROOT.");
}

} // namespace

QString PlatformSupport::unavailableReason(const QString &platform)
{
    const QString name = platform.trimmed();
    if (name.isEmpty())
        return {};

    // Apple platforms need macOS and Xcode. Unreal can drive a remote Mac,
    // but that is a deliberate setup, not something to assume.
    if (name.compare(QLatin1String("Mac"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("IOS"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("TVOS"), Qt::CaseInsensitive) == 0) {
#ifdef Q_OS_MACOS
        return {};
#else
        return QStringLiteral("%1 can only be built from macOS "
                              "(or through a configured remote Mac).").arg(name);
#endif
    }

    if (name.compare(QLatin1String("Android"), Qt::CaseInsensitive) == 0)
        return androidReason();

    if (name.compare(QLatin1String("Linux"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("LinuxArm64"), Qt::CaseInsensitive) == 0) {
#ifdef Q_OS_LINUX
        return {};
#else
        if (envPointsAtADirectory({QStringLiteral("LINUX_MULTIARCH_ROOT"),
                                   QStringLiteral("LINUX_ROOT")}))
            return {};
        return QStringLiteral("%1 needs the cross-compile toolchain. Install "
                              "it, then set LINUX_MULTIARCH_ROOT.").arg(name);
#endif
    }

    // Win64 on Windows, and anything unrecognised, are left to UAT to judge:
    // a console platform behind an NDA has its own installation rules, and
    // guessing wrong would block a build that works.
    return {};
}

bool PlatformSupport::isAvailable(const QString &platform)
{
    return unavailableReason(platform).isEmpty();
}

QStringList PlatformSupport::unavailablePlatforms(const QStringList &platforms)
{
    QStringList out;
    for (const QString &platform : platforms) {
        if (!isAvailable(platform))
            out << platform.trimmed();
    }
    return out;
}

QString PlatformSupport::describeUnavailable(const QStringList &platforms)
{
    const QStringList blocked = unavailablePlatforms(platforms);
    if (blocked.isEmpty())
        return {};

    QStringList reasons;
    for (const QString &platform : blocked)
        reasons << unavailableReason(platform);

    return reasons.join(QLatin1Char(' '));
}

} // namespace pb
