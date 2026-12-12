// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "JobLogWriter.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

namespace pb {
namespace {

/*!
 * \brief Turn a job name into something safe for a file name.
 *
 * Plugin names come from the user and can hold anything; a slash or a colon
 * would silently break the path on Windows.
 */
QString sanitise(const QString &name)
{
    static const QRegularExpression invalid(QStringLiteral(R"([^A-Za-z0-9._-])"));
    static const QRegularExpression runs(QStringLiteral(R"([._-]{2,})"));
    static const QRegularExpression edges(QStringLiteral(R"(^[._-]+|[._-]+$)"));

    QString clean = name.simplified();
    clean.replace(invalid, QStringLiteral("_"));

    // Ecraser les suites de separateurs et les rogner aux extremites : un nom
    // comme "../../evil" devenait ".._.._evil", correct mais illisible. Les
    // barres ayant deja disparu, aucune traversee n est possible ; il ne
    // s agit ici que de produire un nom de fichier propre.
    clean.replace(runs, QStringLiteral("_"));
    clean.remove(edges);

    clean = clean.left(48);
    return clean.isEmpty() ? QStringLiteral("job") : clean;
}

} // namespace

JobLogWriter::JobLogWriter(QObject *parent)
    : QObject(parent)
    , m_directory(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                  + QStringLiteral("/logs"))
{
}

JobLogWriter::~JobLogWriter()
{
    closeAll();
}

void JobLogWriter::setLogsDirectory(const QString &path)
{
    if (path.isEmpty() || path == m_directory)
        return;
    closeAll();
    m_directory = path;
}

JobLogWriter::OpenLog *JobLogWriter::openFor(const QString &jobId, const QString &jobName)
{
    if (auto *existing = m_open.value(jobId, nullptr))
        return existing;

    if (!QDir{}.mkpath(m_directory))
        return nullptr;

    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));

    // Name first so the directory sorts usefully, then a timestamp, then a
    // short id fragment to keep two runs of the same job distinct.
    const QString fileName = QStringLiteral("%1_%2_%3.log")
                                 .arg(sanitise(jobName), stamp, jobId.left(8));

    auto *log = new OpenLog;
    log->path = QDir::cleanPath(m_directory + QLatin1Char('/') + fileName);
    log->file = new QFile(log->path, this);

    if (!log->file->open(QIODevice::WriteOnly | QIODevice::Text)) {
        delete log->file;
        delete log;
        return nullptr;
    }

    log->stream.setDevice(log->file);
    log->stream.setEncoding(QStringConverter::Utf8);

    m_open.insert(jobId, log);
    return log;
}

void JobLogWriter::beginJob(const QString &jobId, const QString &jobName)
{
    if (jobId.isEmpty())
        return;

    // A re-run starts a new file rather than appending to the previous one.
    endJob(jobId);

    if (OpenLog *log = openFor(jobId, jobName)) {
        log->stream << QStringLiteral("# %1 - %2\n")
                           .arg(jobName,
                                QDateTime::currentDateTime().toString(Qt::ISODate));
    }
}

void JobLogWriter::appendLine(const QString &jobId, LogLevel level, const QString &message)
{
    if (jobId.isEmpty())
        return;

    // Tolerate a line arriving before beginJob(): losing output because of an
    // ordering detail would defeat the purpose of writing it down.
    OpenLog *log = openFor(jobId, QStringLiteral("job"));
    if (!log)
        return;

    log->stream << QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss"))
                << QStringLiteral(" [") << toKey(level) << QStringLiteral("] ")
                << message << QLatin1Char('\n');
}

void JobLogWriter::endJob(const QString &jobId)
{
    OpenLog *log = m_open.take(jobId);
    if (!log)
        return;

    log->stream.flush();
    log->file->close();
    delete log->file;
    delete log;
}

void JobLogWriter::closeAll()
{
    const QStringList ids = m_open.keys();
    for (const QString &id : ids)
        endJob(id);
}

bool JobLogWriter::isOpen(const QString &absolutePath) const
{
    for (const OpenLog *log : m_open) {
        if (log && log->path == absolutePath)
            return true;
    }
    return false;
}

QString JobLogWriter::filePathFor(const QString &jobId) const
{
    const OpenLog *log = m_open.value(jobId, nullptr);
    return log ? log->path : QString();
}

int JobLogWriter::removeAllLogs()
{
    QDir dir(m_directory);
    if (!dir.exists())
        return 0;

    int removed = 0;
    const QFileInfoList entries =
        dir.entryInfoList({QStringLiteral("*.log")}, QDir::Files);

    for (const QFileInfo &info : entries) {
        if (isOpen(info.absoluteFilePath()))
            continue;
        if (QFile::remove(info.absoluteFilePath()))
            ++removed;
    }
    return removed;
}

int JobLogWriter::pruneOlderThan(int days)
{
    if (days <= 0)
        return 0;

    QDir dir(m_directory);
    if (!dir.exists())
        return 0;

    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-days);
    int removed = 0;

    const QFileInfoList entries =
        dir.entryInfoList({QStringLiteral("*.log")}, QDir::Files);

    for (const QFileInfo &info : entries) {
        if (info.lastModified() >= cutoff)
            continue;
        // Never delete a file we are still writing to.
        if (isOpen(info.absoluteFilePath()))
            continue;
        if (QFile::remove(info.absoluteFilePath()))
            ++removed;
    }
    return removed;
}

} // namespace pb
