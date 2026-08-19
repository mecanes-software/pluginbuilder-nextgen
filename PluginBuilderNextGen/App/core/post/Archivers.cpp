// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "IArchiver.h"
#include "SystemZipArchiver.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

namespace pb {

// ── NullArchiver ──────────────────────────────────────────────────────────

void NullArchiver::compressDirectory(const QString &, const QString &archivePath)
{
    // Answer asynchronously so callers observe the same signal ordering as
    // with a real backend: finished() never fires before the call returns.
    QTimer::singleShot(0, this, [this, archivePath]() {
        emit finished(false, archivePath,
                      QStringLiteral("Archiving is unavailable on this system."));
    });
}

// ── SystemZipArchiver ─────────────────────────────────────────────────────

SystemZipArchiver::SystemZipArchiver(QObject *parent)
    : IArchiver(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::finished,
            this, &SystemZipArchiver::handleFinished);

    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        // Keep only the tail: bsdtar can be chatty, and the useful part of a
        // failure is always the last thing it said.
        m_stderrTail += QString::fromLocal8Bit(m_process->readAllStandardError());
        if (m_stderrTail.size() > 2000)
            m_stderrTail = m_stderrTail.right(2000);
    });

    connect(m_process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                emit finished(false, m_archivePath,
                              QStringLiteral("Could not start the system archiver: ")
                                  + m_process->errorString());
            });
}

SystemZipArchiver::~SystemZipArchiver()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

QString SystemZipArchiver::systemArchiverPath()
{
#ifdef Q_OS_WIN
    // Resolved from the system directory on purpose: a `tar` from Git, MSYS
    // or WSL may be first on PATH and does not necessarily write ZIP.
    const QString candidate =
        QDir::fromNativeSeparators(qEnvironmentVariable("SystemRoot",
                                                        QStringLiteral("C:/Windows")))
        + QStringLiteral("/System32/tar.exe");
    return QFileInfo::exists(candidate) ? QDir::toNativeSeparators(candidate) : QString();
#else
    // bsdtar writes ZIP through -a; GNU tar does not, so require bsdtar.
    const QString found = QStandardPaths::findExecutable(QStringLiteral("bsdtar"));
    return found;
#endif
}

bool SystemZipArchiver::isSupported() const
{
    return !systemArchiverPath().isEmpty();
}

bool SystemZipArchiver::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void SystemZipArchiver::compressDirectory(const QString &sourceDir,
                                          const QString &archivePath)
{
    m_archivePath = archivePath;
    m_cancelled   = false;
    m_stderrTail.clear();

    auto failLater = [this, archivePath](const QString &why) {
        QTimer::singleShot(0, this, [this, archivePath, why]() {
            emit finished(false, archivePath, why);
        });
    };

    if (isRunning()) {
        failLater(QStringLiteral("Archiver is already busy."));
        return;
    }

    const QString tool = systemArchiverPath();
    if (tool.isEmpty()) {
        failLater(QStringLiteral("No system archiver available; the package was "
                                 "left as a folder."));
        return;
    }

    const QFileInfo sourceInfo(sourceDir);
    if (!sourceInfo.exists() || !sourceInfo.isDir()) {
        failLater(QStringLiteral("Nothing to archive, folder not found: ") + sourceDir);
        return;
    }

    QDir{}.mkpath(QFileInfo(archivePath).absolutePath());

    // Remove any leftover from a previous attempt: bsdtar would otherwise
    // refuse or append.
    QFile::remove(archivePath);

    // -a  pick the format from the extension (.zip)
    // -c  create
    // -f  output file
    // -C  change into the package directory, then archive "." so entries are
    //     stored relative -- the layout FAB expects, and the one the legacy
    //     Python zipper produced.
    const QStringList args {
        QStringLiteral("-a"),
        QStringLiteral("-c"),
        QStringLiteral("-f"), QDir::toNativeSeparators(archivePath),
        QStringLiteral("-C"), QDir::toNativeSeparators(sourceInfo.absoluteFilePath()),
        QStringLiteral(".")
    };

    m_process->setProgram(tool);
    m_process->setArguments(args);
    m_process->start();
}

void SystemZipArchiver::cancel()
{
    if (!isRunning())
        return;
    m_cancelled = true;
    m_process->kill();   // bsdtar has no cooperative abort.
}

void SystemZipArchiver::handleFinished(int exitCode, QProcess::ExitStatus status)
{
    if (m_cancelled) {
        // A truncated archive is worse than no archive at all.
        QFile::remove(m_archivePath);
        emit finished(false, m_archivePath, QStringLiteral("Archiving cancelled"));
        return;
    }

    const bool ok = (status == QProcess::NormalExit)
                 && exitCode == 0
                 && QFileInfo::exists(m_archivePath);

    if (ok) {
        emit finished(true, m_archivePath, QString());
        return;
    }

    QFile::remove(m_archivePath);

    QString why = QStringLiteral("Archiving failed (exit code %1)").arg(exitCode);
    if (!m_stderrTail.trimmed().isEmpty())
        why += QStringLiteral(": ") + m_stderrTail.trimmed();

    emit finished(false, m_archivePath, why);
}

} // namespace pb
