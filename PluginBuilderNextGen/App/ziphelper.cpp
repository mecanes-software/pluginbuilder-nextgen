#include "ziphelper.h"
#include <QCoreApplication>
#include <QFileInfo>

// ── Constructeur ──────────────────────────────────────────────────────────────
ZipHelper::ZipHelper(QObject *parent)
    : QObject{parent}
    , m_process{new QProcess(this)}
{
    connect(m_process, &QProcess::readyReadStandardOutput, this, &ZipHelper::onReadyRead);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &ZipHelper::onProcessExit);
    connect(m_process, &QProcess::errorOccurred, this, &ZipHelper::onProcessError);
}

// ── isRunning ─────────────────────────────────────────────────────────────────
bool ZipHelper::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

// ── zipAsync : lance zipper.exe en arrière-plan ───────────────────────────────
void ZipHelper::zipAsync(const QString &jobId,
                         const QString &sourceDir,
                         const QString &outputPath)
{
    if (isRunning()) {
        emit zipError(jobId, "ZipHelper: already running, skipping");
        return;
    }

    const QString exe = zipperExecutablePath();
    if (exe.isEmpty()) {
        emit zipError(jobId, "zipper.exe not found next to the application");
        return;
    }

    m_currentJobId     = jobId;
    m_expectedZipPath  = outputPath;

    m_process->setProgram(exe);
    m_process->setArguments({ sourceDir, outputPath });
    m_process->start();
}

// ── onReadyRead : lit "PROGRESS:42" sur stdout ────────────────────────────────
void ZipHelper::onReadyRead()
{
    while (m_process->canReadLine()) {
        const QString line = QString::fromUtf8(m_process->readLine()).trimmed();
        if (line.startsWith("PROGRESS:")) {
            const int pct = QStringView{line}.mid(9).toInt();
            emit zipProgress(m_currentJobId, qBound(0, pct, 100));
        }
    }
}

// ── onProcessExit : zipper.exe terminé ───────────────────────────────────────
void ZipHelper::onProcessExit(int exitCode, QProcess::ExitStatus)
{
    const bool ok = (exitCode == 0);
    emit zipFinished(m_currentJobId, ok, ok ? m_expectedZipPath : QString{});
}

// ── onProcessError : QProcess ne peut pas démarrer zipper.exe ────────────────
void ZipHelper::onProcessError(QProcess::ProcessError)
{
    emit zipError(m_currentJobId, "Failed to start zipper: " + m_process->errorString());
}

// ── zipperExecutablePath : cherche zipper.exe dans le dossier de l'app ────────
QString ZipHelper::zipperExecutablePath() const
{
    const QString exe = QCoreApplication::applicationDirPath()
    + "/zipper"
#ifdef Q_OS_WIN
        + ".exe"
#endif
        ;
    return QFileInfo::exists(exe) ? exe : QString{};
}
