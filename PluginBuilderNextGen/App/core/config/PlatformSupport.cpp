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

    if (name.compare(QLatin1String("Android"), Qt::CaseInsensitive) == 0) {
        // UnrealBuildTool locates the NDK through these.
        if (envPointsAtADirectory({QStringLiteral("NDKROOT"),
                                   QStringLiteral("ANDROID_NDK_ROOT"),
                                   QStringLiteral("ANDROID_HOME"),
                                   QStringLiteral("ANDROID_SDK_ROOT")}))
            return {};
        return QStringLiteral("Android needs the Android SDK and NDK. Install "
                              "them through the Unreal Engine installer, then "
                              "set NDKROOT or ANDROID_HOME.");
    }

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
