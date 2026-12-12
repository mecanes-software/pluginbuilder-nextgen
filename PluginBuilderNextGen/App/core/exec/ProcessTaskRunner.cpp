// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "ProcessTaskRunner.h"

#include "OutputParser.h"
#include "UatCommandBuilder.h"
#include "core/post/IArchiver.h"
#include "core/post/PostBuildPipeline.h"
#include "core/config/PlatformSupport.h"
#include "core/post/SystemZipArchiver.h"

#include <QDir>

namespace pb {

namespace {

//! Build progress occupies 0-85%, the packaging pipeline the remaining 15%.
constexpr int kBuildProgressCeiling = 85;

/*!
 * \brief Pick an archiving backend for one runner.
 *
 * Each runner gets its own instance, so two tasks compressing at the same
 * time never share a process or a destination path.
 */
IArchiver *makeArchiver(QObject *parent)
{
    auto *system = new SystemZipArchiver(parent);
    if (system->isSupported())
        return system;

    delete system;
    return new NullArchiver(parent);
}

} // namespace

// ── Construction ──────────────────────────────────────────────────────────

ProcessTaskRunner::ProcessTaskRunner(QObject *parent)
    : ITaskRunner(parent)
    , m_process(new QProcess(this))
    , m_archiver(makeArchiver(this))
{
    // Merging the channels keeps interleaved output in the order UAT wrote
    // it. Severity comes from the line's content, never from which stream it
    // arrived on -- the legacy rule that flagged any stderr line as a failure
    // made a harmless warning look like a broken build.
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &ProcessTaskRunner::onReadyRead);
    connect(m_process, &QProcess::finished,
            this, &ProcessTaskRunner::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred,
            this, &ProcessTaskRunner::onProcessError);

    m_pipeline = new PostBuildPipeline(m_archiver, this);

    connect(m_pipeline, &PostBuildPipeline::log, this,
            [this](LogLevel level, const QString &message) {
                emit logLine(m_task.taskId, level, message);
            });

    connect(m_pipeline, &PostBuildPipeline::progress, this, [this](int percent) {
        const int mapped = kBuildProgressCeiling
                         + percent * (100 - kBuildProgressCeiling) / 100;
        emit progress(m_task.taskId, qBound(0, mapped, 100));
    });

    connect(m_pipeline, &PostBuildPipeline::finished, this,
            [this](bool ok, const QString &producedPath, const QString &error) {
                if (m_cancelRequested) {
                    emitResult(TaskStatus::Cancelled, -1,
                               QStringLiteral("Cancelled by user"), producedPath);
                    return;
                }
                emitResult(ok ? TaskStatus::Succeeded : TaskStatus::Failed,
                           ok ? 0 : 1, error, producedPath);
            });

    m_killTimer.setSingleShot(true);
    connect(&m_killTimer, &QTimer::timeout, this, [this]() {
        if (m_process->state() != QProcess::NotRunning) {
            emit logLine(m_task.taskId, LogLevel::Warning,
                         QStringLiteral("UAT did not stop in time, killing it."));
            m_process->kill();
        }
    });
}

ProcessTaskRunner::~ProcessTaskRunner()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

bool ProcessTaskRunner::isRunning() const
{
    return (m_process && m_process->state() != QProcess::NotRunning)
        || (m_pipeline && m_pipeline->isRunning());
}

// ── Start ─────────────────────────────────────────────────────────────────

void ProcessTaskRunner::start(const BuildTask &task)
{
    m_task            = task;
    m_cancelRequested = false;
    m_resultEmitted   = false;
    m_sawErrorLine    = false;
    m_lastRawPercent  = -1;
    m_completedCycles = 0;
    m_highestProgress = 0;

    if (!task.isValid()) {
        emitResult(TaskStatus::Failed, -1,
                   QStringLiteral("Task is incomplete: check the plugin path, "
                                  "the output folder and the engine version."));
        return;
    }

    // Pre-flight validation: cheaper to fail here than after ten minutes of
    // compilation because a path had a typo.
    if (task.options.validate) {
        QString reason;
        if (!PostBuildPipeline::validatePluginDescriptor(task.pluginPath, &reason)) {
            emit logLine(m_task.taskId, LogLevel::Error, reason);
            emitResult(TaskStatus::Failed, -1, reason);
            return;
        }
        emit logLine(m_task.taskId, LogLevel::Info,
                     QStringLiteral("Plugin descriptor validated."));
    }

    // Une plateforme manifestement inconstructible fait echouer le job apres
    // avoir compile l hote avec succes, soixante-dix secondes plus tard. Le
    // dire tout de suite coute une seconde.
    if (const QString blocked = PlatformSupport::describeUnavailable(task.platforms);
        !blocked.isEmpty()) {
        // Pas de logLine ici : le message du resultat est deja journalise par
        // l appelant, et l emettre deux fois donne une erreur en double.
        emitResult(TaskStatus::Failed, -1, blocked);
        return;
    }

    const UatCommandBuilder::Command cmd =
        UatCommandBuilder::build(task, m_extraArguments);

    if (!cmd.isValid()) {
        const QString err = QStringLiteral("No Unreal Engine installation configured "
                                           "for UE ") + task.ueVersion;
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, -1, err);
        return;
    }

    if (!QFileInfo::exists(cmd.program)) {
        const QString err = QStringLiteral("RunUAT.bat not found: ") + cmd.program;
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, -1, err);
        return;
    }

    // Each task owns a distinct staging directory, so creating it here can
    // never collide with a concurrently running sibling task.
    QDir{}.mkpath(task.outputRoot);

    emit logLine(m_task.taskId, LogLevel::Info,
                 QStringLiteral("Building ") + task.packageName()
                     + QStringLiteral(" for ")
                     + UatCommandBuilder::targetPlatformsValue(task.platforms));
    emit logLine(m_task.taskId, LogLevel::Info,
                 cmd.program + QLatin1Char(' ') + cmd.arguments.join(QLatin1Char(' ')));

    emit progress(m_task.taskId, 0);

    m_process->setProgram(cmd.program);
    m_process->setArguments(cmd.arguments);
    m_process->setWorkingDirectory(cmd.workingDirectory);
    m_process->start();
}

// ── Output ────────────────────────────────────────────────────────────────

void ProcessTaskRunner::onReadyRead()
{
    while (m_process->canReadLine()) {
        // UAT writes in the console code page on Windows, not UTF-8.
        const QString line =
            QString::fromLocal8Bit(m_process->readLine()).trimmed();
        if (line.isEmpty())
            continue;

        const LogLevel level = OutputParser::parseLevel(line);
        if (level == LogLevel::Error)
            m_sawErrorLine = true;

        // Noted rather than acted on: the process is already dying, and
        // deciding what to do about it belongs to the scheduler.
        if (OutputParser::isRetryableContention(line))
            m_sawContention = true;

        if (const auto pct = OutputParser::parseProgress(line))
            reportBuildProgress(*pct);

        emit logLine(m_task.taskId, level, line);
    }
}

void ProcessTaskRunner::reportBuildProgress(int percent)
{
    const int raw = qBound(0, percent, 100);

    // A counter that goes backwards means UAT moved on to the next platform.
    if (m_lastRawPercent >= 0 && raw < m_lastRawPercent)
        ++m_completedCycles;
    m_lastRawPercent = raw;

    // One compilation cycle per target platform, at least one.
    const int cycles = qMax(1, int(m_task.platforms.size()));
    const double done = (m_completedCycles + raw / 100.0) / cycles;

    const int mapped = qBound(0, int(done * kBuildProgressCeiling),
                              kBuildProgressCeiling);

    // Never retreat: a bar that goes back down reads as a failure.
    m_highestProgress = qMax(m_highestProgress, mapped);
    emit progress(m_task.taskId, m_highestProgress);
}

// ── Termination ───────────────────────────────────────────────────────────

void ProcessTaskRunner::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    m_killTimer.stop();

    // Drain whatever is still buffered so the log is complete.
    onReadyRead();

    if (m_cancelRequested) {
        // A killed process exits non-zero exactly like a broken build; the
        // request flag is the only thing that distinguishes the two.
        emit logLine(m_task.taskId, LogLevel::Warning,
                     QStringLiteral("Build cancelled."));
        emitResult(TaskStatus::Cancelled, exitCode,
                   QStringLiteral("Cancelled by user"));
        return;
    }

    if (status == QProcess::CrashExit) {
        const QString err = QStringLiteral("UAT crashed.");
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, exitCode, err);
        return;
    }

    if (exitCode != 0) {
        const QString err =
            QStringLiteral("Build failed (exit code ") + QString::number(exitCode)
            + QLatin1Char(')');
        emit logLine(m_task.taskId, LogLevel::Error, err);
        emitResult(TaskStatus::Failed, exitCode, err);
        return;
    }

    emit logLine(m_task.taskId, LogLevel::Success,
                 QStringLiteral("Build succeeded, packaging..."));
    reportBuildProgress(100);
    startPostBuild();
}

void ProcessTaskRunner::onProcessError(QProcess::ProcessError error)
{
    if (m_resultEmitted)
        return;

    // FailedToStart is the only error that is terminal on its own; the others
    // are followed by finished(), which already reports the outcome.
    if (error != QProcess::FailedToStart)
        return;

    const QString err = QStringLiteral("Could not start UAT: ") + m_process->errorString();
    emit logLine(m_task.taskId, LogLevel::Error, err);
    emitResult(TaskStatus::Failed, -1, err);
}

void ProcessTaskRunner::requestCancel()
{
    if (m_resultEmitted)
        return;

    m_cancelRequested = true;

    if (m_pipeline && m_pipeline->isRunning()) {
        m_pipeline->cancel();
        return;
    }

    if (m_process->state() == QProcess::NotRunning) {
        emitResult(TaskStatus::Cancelled, -1, QStringLiteral("Cancelled by user"));
        return;
    }

    emit logLine(m_task.taskId, LogLevel::Info,
                 QStringLiteral("Asking UAT to stop..."));

    // Ask politely first so UAT can tear down its child compilers, then
    // force the issue if it ignores us.
    m_process->terminate();
    m_killTimer.start(m_gracePeriodMs);
}

// ── Post-build ────────────────────────────────────────────────────────────

void ProcessTaskRunner::startPostBuild()
{
    if (m_cancelRequested) {
        emitResult(TaskStatus::Cancelled, 0, QStringLiteral("Cancelled by user"));
        return;
    }
    m_pipeline->run(m_task);
}

void ProcessTaskRunner::emitResult(TaskStatus status, int exitCode,
                                   const QString &error, const QString &producedPath)
{
    if (m_resultEmitted)
        return;                 // finished() must fire exactly once.
    m_resultEmitted = true;

    Result result;
    result.taskId       = m_task.taskId;
    result.jobId        = m_task.jobId;
    result.status       = status;
    result.exitCode     = exitCode;
    result.errorMessage = error;
    result.producedPath = producedPath;

    // Only a failure can be replayed: a cancellation was deliberate, and a
    // success has nothing to retry.
    result.retryable    = m_sawContention && status == TaskStatus::Failed;

    if (status == TaskStatus::Succeeded)
        emit progress(m_task.taskId, 100);

    emit finished(result);
}

// ── Factory ───────────────────────────────────────────────────────────────

ITaskRunner *ProcessTaskRunnerFactory::createRunner(QObject *parent)
{
    auto *runner = new ProcessTaskRunner(parent);
    runner->setExtraArguments(m_extraArguments);
    return runner;
}

} // namespace pb
