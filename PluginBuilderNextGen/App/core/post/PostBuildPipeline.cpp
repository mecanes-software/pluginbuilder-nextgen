// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "PostBuildPipeline.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

namespace pb {
namespace {

//! How many regular files \a root holds, recursively.
int countFilesIn(const QString &root)
{
    int count = 0;
    QDirIterator it(root, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        ++count;
        if (count > 0)
            break;   // Presence is all that matters; stop at the first hit.
    }
    return count;
}

} // namespace

PostBuildPipeline::PostBuildPipeline(IArchiver *archiver, QObject *parent)
    : QObject(parent)
    , m_archiver(archiver)
{
    if (m_archiver) {
        connect(m_archiver, &IArchiver::finished, this,
                [this](bool ok, const QString &archivePath, const QString &error) {
                    if (!m_running)
                        return;   // A late signal from a previous run.

                    if (!ok) {
                        // The package folder is deliberately left in place:
                        // a failed zip must never cost the user the build.
                        emit log(LogLevel::Error, error);
                        finish(false, m_task.stagingDir(), error);
                        return;
                    }

                    emit log(LogLevel::Info,
                             QStringLiteral("Archive written: ") + archivePath);
                    emit progress(90);

                    // Only now is it safe to drop the uncompressed folder.
                    QDir staging(m_task.stagingDir());
                    if (staging.exists() && !staging.removeRecursively()) {
                        emit log(LogLevel::Warning,
                                 QStringLiteral("Archive is fine, but the package folder "
                                                "could not be removed: ") + m_task.stagingDir());
                    }

                    emit progress(100);
                    finish(true, archivePath, QString());
                });
    }
}

// ── Pre-flight validation ─────────────────────────────────────────────────

bool PostBuildPipeline::validatePluginDescriptor(const QString &pluginPath, QString *reason)
{
    auto fail = [reason](const QString &why) {
        if (reason) *reason = why;
        return false;
    };

    if (pluginPath.isEmpty())
        return fail(QStringLiteral("No .uplugin file selected."));

    const QFileInfo info(pluginPath);
    if (!info.exists() || !info.isFile())
        return fail(QStringLiteral("Plugin descriptor not found: ") + pluginPath);

    if (info.suffix().compare(QLatin1String("uplugin"), Qt::CaseInsensitive) != 0)
        return fail(QStringLiteral("Not a .uplugin file: ") + pluginPath);

    QFile file(pluginPath);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Plugin descriptor cannot be read: ") + pluginPath);

    QJsonParseError err {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("Plugin descriptor is not valid JSON: ") + err.errorString());

    const QJsonObject root = doc.object();
    if (!root.contains(QLatin1String("FriendlyName")) &&
        !root.contains(QLatin1String("Modules")))
        return fail(QStringLiteral("Plugin descriptor looks incomplete: neither "
                                   "FriendlyName nor Modules is present."));

    if (reason) reason->clear();
    return true;
}

// ── Run ───────────────────────────────────────────────────────────────────

void PostBuildPipeline::run(const BuildTask &task)
{
    m_task      = task;
    m_running   = true;
    m_cancelled = false;

    const PackagingOptions &opt = task.options;
    const QString staging = task.stagingDir();

    if (!QFileInfo::exists(staging)) {
        finish(false, staging,
               QStringLiteral("UAT reported success but produced no package at ") + staging);
        return;
    }

    emit progress(0);

    // -- Stage 1: strip build leftovers -----------------------------------
    // Intermediate/ and Binaries/ are rebuilt by the consumer engine and must
    // not ship: they bloat the archive and can break a FAB submission.
    if (opt.effectiveCleanIntermediate()) {
        emit log(LogLevel::Info, QStringLiteral("Removing Intermediate/"));
        if (!removePackageSubdirectory(QStringLiteral("Intermediate")))
            return;
    }
    emit progress(20);

    if (opt.effectiveCleanBinaries()) {
        emit log(LogLevel::Info, QStringLiteral("Removing Binaries/"));
        if (!removePackageSubdirectory(QStringLiteral("Binaries")))
            return;
    }
    emit progress(40);

    if (m_cancelled) {
        finish(false, staging, QStringLiteral("Cancelled"));
        return;
    }

    // -- Stage 2: refuse to ship nothing -----------------------------------
    //
    // Cleaning can empty a package: a Blueprint-only plugin whose whole output
    // was Binaries/, or a descriptor pointing somewhere unexpected. Archiving
    // that produces a valid but empty zip, and the job reports "Artifacts
    // exported successfully" over nothing at all. Better to say so.
    if (countFilesIn(staging) == 0) {
        const QString why =
            QStringLiteral("The package is empty after cleaning: nothing was "
                           "left to archive in %1. Untick \"Delete Binaries "
                           "folder\" if this plugin ships compiled binaries.")
                .arg(staging);
        emit log(LogLevel::Error, why);
        finish(false, staging, why);
        return;
    }

    // -- Stage 3: archive --------------------------------------------------
    if (!opt.effectiveZip()) {
        emit log(LogLevel::Success,
                 QStringLiteral("Package ready: ") + staging);
        emit progress(100);
        finish(true, staging, QString());
        return;
    }

    startArchiving();
}

void PostBuildPipeline::startArchiving()
{
    const QString staging = m_task.stagingDir();
    m_archivePath = QDir::cleanPath(m_task.outputRoot + QLatin1Char('/')
                                    + m_task.packageName() + QLatin1String(".zip"));

    if (!m_archiver || !m_archiver->isSupported()) {
        // Degrade gracefully: keep the folder and say why there is no archive.
        const QString why =
            QStringLiteral("No archiving backend available; the package was left "
                           "as a folder: ") + staging;
        emit log(LogLevel::Warning, why);
        emit progress(100);
        finish(true, staging, QString());
        return;
    }

    emit log(LogLevel::Info, QStringLiteral("Compressing to ") + m_archivePath);
    emit progress(50);
    m_archiver->compressDirectory(staging, m_archivePath);
}

void PostBuildPipeline::cancel()
{
    if (!m_running)
        return;
    m_cancelled = true;
    if (m_archiver)
        m_archiver->cancel();
}

bool PostBuildPipeline::removePackageSubdirectory(const QString &subDir)
{
    const QString path = QDir::cleanPath(m_task.stagingDir() + QLatin1Char('/') + subDir);
    QDir dir(path);

    if (!dir.exists())
        return true;   // Nothing to do is not a failure.

    if (!dir.removeRecursively()) {
        const QString err = QStringLiteral("Could not remove ") + path
                          + QStringLiteral(" (is a file still open?)");
        emit log(LogLevel::Error, err);
        finish(false, m_task.stagingDir(), err);
        return false;
    }
    return true;
}

void PostBuildPipeline::finish(bool success, const QString &producedPath, const QString &error)
{
    if (!m_running)
        return;
    m_running = false;
    emit finished(success, producedPath, error);
}

} // namespace pb
