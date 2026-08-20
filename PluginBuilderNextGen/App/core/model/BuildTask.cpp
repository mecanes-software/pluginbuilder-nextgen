// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "BuildTask.h"

#include <QDir>

namespace pb {

QString BuildTask::packageName() const
{
    // Legacy convention: <Name>_UE<Version>_v<PluginVersion>
    // The "v" prefix is added only when the caller did not already supply one.
    QString v = jobVersion.trimmed();
    if (!v.isEmpty() && !v.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        v.prepend(QLatin1Char('v'));

    QString name = jobName.trimmed();
    if (name.isEmpty())
        name = QStringLiteral("Plugin");

    QString out = name + QLatin1String("_UE") + ueVersion;
    if (!v.isEmpty())
        out += QLatin1Char('_') + v;
    return out;
}

QString BuildTask::stagingDir() const
{
    return QDir::cleanPath(outputRoot + QLatin1Char('/') + packageName());
}

QString BuildTask::resourceKey() const
{
    // The engine installation is what UAT's mutex is keyed on. Normalised so
    // two spellings of the same path are recognised as one resource.
    QString key = QDir::fromNativeSeparators(enginePath).toLower();
    while (key.endsWith(QLatin1Char('/')))
        key.chop(1);
    return key;
}

bool BuildTask::isValid() const
{
    return !jobId.isEmpty()
        && !pluginPath.isEmpty()
        && !outputRoot.isEmpty()
        && !ueVersion.isEmpty()
        && !enginePath.isEmpty()
        && !platforms.isEmpty();
}

} // namespace pb
