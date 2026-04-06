#include "buildrunner.h"
#include "settingsmanager.h"
#include <QRegularExpression>
#include <qfileinfo.h>

// ── Constructeur ──────────────────────────────────────────────────────────────
BuildRunner::BuildRunner(SettingsManager *settings, QObject *parent)
    : QObject{parent}
    , m_settings{settings}
    , m_process{new QProcess(this)}
{
    // Connecte les signaux du QProcess vers nos slots
    connect(m_process, &QProcess::readyReadStandardOutput, this, &BuildRunner::onReadyRead);
    connect(m_process, &QProcess::readyReadStandardError,  this, &BuildRunner::onReadyRead);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &BuildRunner::onProcessExit);
    connect(m_process, &QProcess::errorOccurred, this, &BuildRunner::onProcessError);
}

// ── enqueue : ajoute une tâche à la file ─────────────────────────────────────
void BuildRunner::enqueue(const BuildTask &task)
{
    m_queue.enqueue(task);
    // Si rien ne tourne, démarre immédiatement
    if (!isRunning()) startNext();
}

// ── cancel : annule les tâches d'un jobId donné ───────────────────────────────
void BuildRunner::cancel(const QString &jobId)
{
    // Retire les tâches en attente
    QQueue<BuildTask> kept;
    while (!m_queue.isEmpty()) {
        const auto t = m_queue.dequeue();
        if (t.jobId != jobId) kept.enqueue(t);
    }
    m_queue = kept;

    // Stoppe si c'est la tâche en cours
    if (m_current.jobId == jobId && isRunning())
        m_process->kill();
}

// ── cancelAll : stoppe tout ───────────────────────────────────────────────────
void BuildRunner::cancelAll()
{
    m_queue.clear();
    if (isRunning()) m_process->kill();
}

// ── startNext : démarre la prochaine tâche de la file ────────────────────────
void BuildRunner::startNext()
{
    if (m_queue.isEmpty()) {
        emit allFinished();
        return;
    }

    m_current = m_queue.dequeue();

    const QString path = ubtPath(m_current.ueVersion);
    if (path.isEmpty()) {
        emit logLine(m_current.jobId, "ERROR",
                     "UBT not configured for UE " + m_current.ueVersion);
        emit taskFinished(m_current.jobId, false);
        startNext();
        return;
    }

    m_process->setProgram(path);
    m_process->setArguments(buildUBTArgs(m_current));
    m_process->start();
}

// ── onReadyRead : lit la sortie UBT ligne par ligne ───────────────────────────
void BuildRunner::onReadyRead()
{
    while (m_process->canReadLine()) {
        const QString line = QString::fromUtf8(m_process->readLine()).trimmed();
        if (line.isEmpty()) continue;

        const int     pct   = parseProgress(line);
        const QString level = parseLevel(line);

        if (pct >= 0)
            emit progressChanged(m_current.jobId, pct);

        emit logLine(m_current.jobId, level, line);
    }
}

// ── onProcessExit : UBT s'est terminé ────────────────────────────────────────
void BuildRunner::onProcessExit(int exitCode, QProcess::ExitStatus)
{
    const bool success = (exitCode == 0);
    emit taskFinished(m_current.jobId, success);
    startNext();  // Lance la tâche suivante dans la file
}

// ── onProcessError : QProcess n'a pas pu démarrer UBT ────────────────────────
void BuildRunner::onProcessError(QProcess::ProcessError error)
{
    const QString msg = "Process error: " + m_process->errorString();
    emit logLine(m_current.jobId, "ERROR", msg);
    emit taskFinished(m_current.jobId, false);
    startNext();
}

// ── buildUBTArgs : construit la liste d'arguments pour UBT ───────────────────
QStringList BuildRunner::buildUBTArgs(const BuildTask &task) const
{
    const QString config = (task.buildProfile == "Debug")
    ? "Development" : "Shipping";

    const QString packageDir = task.distPath + "/"
                               + QFileInfo(task.pluginPath).baseName()
                               + "_" + task.ueVersion
                               + "_" + task.platform;

    return {
        "BuildPlugin",
        "-Plugin=\"" + task.pluginPath + "\"",
        "-Package=\"" + packageDir + "\"",
        "-TargetPlatforms=" + task.platform,
        "-Configuration=" + config
    };
}

// ── ubtPath : chemin vers RunUBT.bat pour une version donnée ─────────────────
QString BuildRunner::ubtPath(const QString &ueVersion) const
{
    return m_settings ? m_settings->ubtPathForVersion(ueVersion) : QString{};
}

// ── parseProgress : extrait le % depuis "[X/Y]" ───────────────────────────────
int BuildRunner::parseProgress(const QString &line) const
{
    // Cherche le pattern "[12/42]"
    static QRegularExpression re(R"(\[(\d+)/(\d+)\])");
    const auto match = re.match(line);
    if (!match.hasMatch()) return -1;

    const int current = match.captured(1).toInt();
    const int total   = match.captured(2).toInt();
    if (total <= 0) return -1;

    return qBound(0, current * 100 / total, 100);
}

// ── parseLevel : déduit INFO/WARN/ERROR/SUCCESS depuis le contenu ─────────────
QString BuildRunner::parseLevel(const QString &line) const
{
    const QString lower = line.toLower();
    if (lower.contains("error:"))              return "ERROR";
    if (lower.contains("warning:"))            return "WARN";
    if (lower.contains("build successful") ||
        lower.contains("plugin built successfully")) return "SUCCESS";
    return "INFO";
}
