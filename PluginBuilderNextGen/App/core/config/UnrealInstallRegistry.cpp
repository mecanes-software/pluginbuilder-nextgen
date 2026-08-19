// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "UnrealInstallRegistry.h"

#include "core/exec/UatCommandBuilder.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <algorithm>

namespace pb {

// ── UnrealInstall ─────────────────────────────────────────────────────────

bool UnrealInstall::isUsable() const
{
    if (enginePath.isEmpty())
        return false;
    return QFileInfo::exists(UatCommandBuilder::runUatPath(enginePath));
}

QString UnrealInstall::effectiveDisplayName() const
{
    if (!displayName.isEmpty())
        return displayName;
    return QStringLiteral("UE ") + version;
}

QJsonObject UnrealInstall::toJson() const
{
    return QJsonObject{
        { QStringLiteral("version"),      version },
        { QStringLiteral("displayName"),  displayName },
        { QStringLiteral("enginePath"),   enginePath },
        { QStringLiteral("obsolete"),     obsolete },
        { QStringLiteral("autoDetected"), autoDetected },
    };
}

UnrealInstall UnrealInstall::fromJson(const QJsonObject &obj)
{
    UnrealInstall v;
    v.version      = obj.value(QStringLiteral("version")).toString();
    v.displayName  = obj.value(QStringLiteral("displayName")).toString();
    v.enginePath   = obj.value(QStringLiteral("enginePath")).toString();
    v.obsolete     = obj.value(QStringLiteral("obsolete")).toBool(false);
    v.autoDetected = obj.value(QStringLiteral("autoDetected")).toBool(false);
    return v;
}

// ── UnrealInstallRegistry ─────────────────────────────────────────────────

UnrealInstallRegistry::UnrealInstallRegistry(QObject *parent)
    : QObject(parent)
{
}

int UnrealInstallRegistry::indexOf(const QString &version) const
{
    for (int i = 0; i < m_installs.size(); ++i) {
        if (m_installs.at(i).version == version)
            return i;
    }
    return -1;
}

bool UnrealInstallRegistry::contains(const QString &version) const
{
    return indexOf(version) >= 0;
}

QString UnrealInstallRegistry::enginePathFor(const QString &version) const
{
    const int i = indexOf(version);
    return i >= 0 ? m_installs.at(i).enginePath : QString();
}

QList<UnrealInstall> UnrealInstallRegistry::selectableInstalls() const
{
    QList<UnrealInstall> out;
    for (const UnrealInstall &v : m_installs) {
        if (!v.obsolete && v.isUsable())
            out.append(v);
    }
    return out;
}

bool UnrealInstallRegistry::addOrUpdate(const UnrealInstall &install)
{
    if (install.version.trimmed().isEmpty())
        return false;

    UnrealInstall copy = install;
    copy.version    = copy.version.trimmed();
    copy.enginePath = QDir::fromNativeSeparators(copy.enginePath.trimmed());
    while (copy.enginePath.endsWith(QLatin1Char('/')))
        copy.enginePath.chop(1);

    const int i = indexOf(copy.version);
    if (i >= 0) {
        if (m_installs.at(i) == copy)
            return false;
        m_installs[i] = copy;
    } else {
        m_installs.append(copy);
        sortInstalls();
    }

    emit changed();
    return true;
}

bool UnrealInstallRegistry::remove(const QString &version)
{
    const int i = indexOf(version);
    if (i < 0)
        return false;
    m_installs.removeAt(i);
    emit changed();
    return true;
}

bool UnrealInstallRegistry::setObsolete(const QString &version, bool obsolete)
{
    const int i = indexOf(version);
    if (i < 0 || m_installs.at(i).obsolete == obsolete)
        return false;
    m_installs[i].obsolete = obsolete;
    emit changed();
    return true;
}

void UnrealInstallRegistry::clear()
{
    if (m_installs.isEmpty())
        return;
    m_installs.clear();
    emit changed();
}

int UnrealInstallRegistry::mergeDetected(const QList<UnrealInstall> &detected)
{
    int added = 0;
    for (const UnrealInstall &v : detected) {
        if (v.version.isEmpty() || contains(v.version))
            continue;   // A path the user set themselves is never overwritten.
        UnrealInstall copy = v;
        copy.autoDetected = true;
        m_installs.append(copy);
        ++added;
    }

    if (added > 0) {
        sortInstalls();
        emit changed();
    }
    return added;
}

void UnrealInstallRegistry::sortInstalls()
{
    // Natural ordering so "5.10" sorts after "5.9", not before it.
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);

    std::sort(m_installs.begin(), m_installs.end(),
              [&collator](const UnrealInstall &a, const UnrealInstall &b) {
                  return collator.compare(a.version, b.version) < 0;
              });
}

QJsonObject UnrealInstallRegistry::toJson() const
{
    QJsonArray array;
    for (const UnrealInstall &v : m_installs)
        array.append(v.toJson());
    return QJsonObject{ { QStringLiteral("unrealInstalls"), array } };
}

void UnrealInstallRegistry::loadFromJson(const QJsonObject &obj)
{
    m_installs.clear();
    const QJsonArray array = obj.value(QStringLiteral("unrealInstalls")).toArray();
    for (const QJsonValue &v : array) {
        const UnrealInstall install = UnrealInstall::fromJson(v.toObject());
        if (!install.version.isEmpty())
            m_installs.append(install);
    }
    sortInstalls();
    emit changed();
}

// ── UnrealDetector ────────────────────────────────────────────────────────

QString UnrealDetector::versionFromPath(const QString &enginePath)
{
    // Matches "UE_5.4", "UE_5.10", "UE 5.4" and bare "5.4" directory names.
    static const QRegularExpression re(
        QStringLiteral(R"((?:UE[_ ]?)?(\d+\.\d+(?:\.\d+)?)$)"),
        QRegularExpression::CaseInsensitiveOption);

    QString path = QDir::fromNativeSeparators(enginePath);
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);

    const QString leaf = path.section(QLatin1Char('/'), -1);
    const auto match = re.match(leaf);
    if (!match.hasMatch())
        return {};

    // Epic ships "5.4.0"; the label used everywhere else is "5.4".
    const QString full = match.captured(1);
    const QStringList parts = full.split(QLatin1Char('.'));
    if (parts.size() >= 2)
        return parts.at(0) + QLatin1Char('.') + parts.at(1);
    return full;
}

QString UnrealDetector::defaultLauncherManifestPath()
{
#ifdef Q_OS_WIN
    const QString programData =
        qEnvironmentVariable("ProgramData", QStringLiteral("C:/ProgramData"));
    return QDir::fromNativeSeparators(programData)
           + QStringLiteral("/Epic/UnrealEngineLauncher/LauncherInstalled.dat");
#else
    return {};
#endif
}

QList<UnrealInstall> UnrealDetector::parseLauncherManifest(const QString &datPath)
{
    QList<UnrealInstall> out;

    QFile file(datPath);
    if (!file.open(QIODevice::ReadOnly))
        return out;

    QJsonParseError err {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return out;

    // The manifest lists every Launcher-installed artifact; engines are the
    // entries whose AppName looks like "UE_5.4".
    const QJsonArray list =
        doc.object().value(QStringLiteral("InstallationList")).toArray();

    for (const QJsonValue &value : list) {
        const QJsonObject entry = value.toObject();
        const QString location  = entry.value(QStringLiteral("InstallLocation")).toString();
        const QString appName   = entry.value(QStringLiteral("AppName")).toString();

        if (location.isEmpty())
            continue;

        QString version = versionFromPath(appName);
        if (version.isEmpty())
            version = versionFromPath(location);
        if (version.isEmpty())
            continue;

        UnrealInstall install;
        install.version      = version;
        install.displayName  = QStringLiteral("UE ") + version;
        install.enginePath   = QDir::fromNativeSeparators(location);
        install.autoDetected = true;
        out.append(install);
    }

    return out;
}

QList<UnrealInstall> UnrealDetector::detectAll()
{
    QList<UnrealInstall> out;
    QStringList seen;

    auto append = [&out, &seen](const UnrealInstall &v) {
        if (v.version.isEmpty() || seen.contains(v.version))
            return;
        if (!v.isUsable())
            return;   // A path without RunUAT.bat is not an engine we can drive.
        seen << v.version;
        out.append(v);
    };

    for (const UnrealInstall &v : parseLauncherManifest(defaultLauncherManifestPath()))
        append(v);

#ifdef Q_OS_WIN
    // Source builds and non-Launcher installs register themselves here.
    QSettings epic(QStringLiteral(R"(HKEY_LOCAL_MACHINE\SOFTWARE\EpicGames\Unreal Engine)"),
                   QSettings::NativeFormat);
    const QStringList keys = epic.childGroups();
    for (const QString &key : keys) {
        const QString dir =
            epic.value(key + QStringLiteral("/InstalledDirectory")).toString();
        if (dir.isEmpty())
            continue;

        UnrealInstall install;
        install.version      = versionFromPath(key).isEmpty() ? key : versionFromPath(key);
        install.displayName  = QStringLiteral("UE ") + install.version;
        install.enginePath   = QDir::fromNativeSeparators(dir);
        install.autoDetected = true;
        append(install);
    }
#endif

    return out;
}

} // namespace pb
