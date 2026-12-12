// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "UatCommandBuilder.h"

#include <QDir>
#include <QFileInfo>

namespace pb {

QString UatCommandBuilder::runUatRelativePath()
{
    return QStringLiteral("Engine/Build/BatchFiles/RunUAT.bat");
}

QString UatCommandBuilder::runUatPath(const QString &enginePath)
{
    if (enginePath.isEmpty())
        return {};

    QString root = QDir::fromNativeSeparators(enginePath);
    while (root.endsWith(QLatin1Char('/')))
        root.chop(1);

    // Tolerate a path that already points at RunUAT.bat, which is what the
    // legacy settings dialog used to store.
    if (root.endsWith(QLatin1String("RunUAT.bat"), Qt::CaseInsensitive))
        return QDir::cleanPath(root);

    // Tolerate a path pointing straight at the BatchFiles directory.
    if (root.endsWith(QLatin1String("BatchFiles"), Qt::CaseInsensitive))
        return QDir::cleanPath(root + QLatin1String("/RunUAT.bat"));

    return QDir::cleanPath(root + QLatin1Char('/') + runUatRelativePath());
}

QString UatCommandBuilder::targetPlatformsValue(const QStringList &platforms)
{
    QStringList cleaned;
    cleaned.reserve(platforms.size());
    for (const QString &p : platforms) {
        const QString t = p.trimmed();
        if (!t.isEmpty() && !cleaned.contains(t))
            cleaned << t;
    }
    if (cleaned.isEmpty())
        return QStringLiteral("Win64");   // Legacy fallback.
    return cleaned.join(QLatin1Char('+'));
}

UatCommandBuilder::Command UatCommandBuilder::build(const BuildTask &task,
                                                    const QStringList &extraArguments)
{
    Command cmd;

    const QString uat = runUatPath(task.enginePath);
    if (uat.isEmpty())
        return cmd;   // invalid

    cmd.program = QDir::toNativeSeparators(uat);
    cmd.workingDirectory = QFileInfo(uat).absolutePath();

    // NOTE: values are passed raw. QProcess performs the Win32 quoting.
    // Adding quotes here would embed them into the argument value.
    cmd.arguments
        << QStringLiteral("BuildPlugin")
        << QStringLiteral("-Plugin=")  + QDir::toNativeSeparators(task.pluginPath)
        << QStringLiteral("-Package=") + QDir::toNativeSeparators(task.stagingDir())
        << QStringLiteral("-TargetPlatforms=") + targetPlatformsValue(task.platforms);

    // -Rocket asks UAT to produce an installed-build-compatible package,
    // which is what a distributable plugin needs. A Debug profile skips it
    // so local iteration builds stay fast.
    if (task.profile == BuildProfile::Production)
        cmd.arguments << QStringLiteral("-Rocket");

    cmd.arguments << QStringLiteral("-VS2022")
                  << QStringLiteral("-Progress");

    // The scheduler already keeps two of our own tasks off the same engine,
    // but a UAT started outside this application -- from the editor, or a
    // script -- would still hold the mutex. Waiting for it beats dying on
    // "A conflicting instance of AutomationTool is already running".
    cmd.arguments << QStringLiteral("-WaitForUATMutex");

    cmd.arguments << extraArguments;

    return cmd;
}

} // namespace pb
