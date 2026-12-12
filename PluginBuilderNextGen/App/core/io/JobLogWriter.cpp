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
 * \brief EN: Turn a job name into something safe for a file name.
 *        FR: Transforme un nom de job en quelque chose de sur pour un nom de fichier.
 *
 * EN: Plugin names come from the user and can hold anything; a slash or a colon
 *     would silently break the path on Windows.
 * FR: Les noms de plugin viennent de l utilisateur et peuvent contenir n importe
 *     quoi ; un slash ou deux-points casserait silencieusement le chemin sous
 *     Windows.
 *
 * \param name EN: Raw job name. / FR: Nom de job brut.
 * \return EN: A sanitised name, never empty. / FR: Un nom assaini, jamais vide.
 */
QString sanitise(const QString &name)
{
    static const QRegularExpression invalid(QStringLiteral(R"([^A-Za-z0-9._-])"));
    static const QRegularExpression runs(QStringLiteral(R"([._-]{2,})"));
    static const QRegularExpression edges(QStringLiteral(R"(^[._-]+|[._-]+$)"));

    QString clean = name.simplified();
    clean.replace(invalid, QStringLiteral("_"));

    // EN: Collapse runs of separators and trim them at both ends: a name like
    //     "../../evil" used to become ".._.._evil", correct but unreadable.
    //     Slashes are already gone, so no traversal is possible; this is only
    //     about producing a clean file name.
    // FR: Ecraser les suites de separateurs et les rogner aux extremites : un nom
    // comme "../../evil" devenait ".._.._evil", correct mais illisible. Les
    // barres ayant deja disparu, aucune traversee n est possible ; il ne
    // s agit ici que de produire un nom de fichier propre.
    clean.replace(runs, QStringLiteral("_"));
    clean.remove(edges);

    clean = clean.left(48);
    return clean.isEmpty() ? QStringLiteral("job") : clean;
}

} // namespace

/*!
 * \brief EN: Resolves the default log directory from the standard AppData location.
 *        FR: Resout le dossier de logs par defaut depuis l emplacement AppData standard.
 * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
 */
JobLogWriter::JobLogWriter(QObject *parent)
    : QObject(parent)
    , m_directory(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                  + QStringLiteral("/logs"))
{
}

/*!
 * \brief EN: Flushes anything still open before the object disappears.
 *        FR: Vide tout ce qui est encore ouvert avant la disparition de l objet.
 */
JobLogWriter::~JobLogWriter()
{
    closeAll();
}

/*!
 * \brief EN: Switches the destination directory, closing open files first.
 *        FR: Change le dossier de destination, en fermant d abord les fichiers ouverts.
 *
 * EN: Switching while a job is being written would otherwise leave its stream
 *     pointing at the old directory. An empty path is a no-op, and so is
 *     setting the directory that is already in use.
 * FR: Changer pendant qu un job s ecrit laisserait sinon son flux pointe sur
 *     l ancien dossier. Un chemin vide ne fait rien, tout comme le fait de
 *     redonner le dossier deja utilise.
 *
 * \param path EN: New directory. / FR: Nouveau dossier.
 */
void JobLogWriter::setLogsDirectory(const QString &path)
{
    if (path.isEmpty() || path == m_directory)
        return;
    closeAll();
    m_directory = path;
}

/*!
 * \brief EN: Lazily opens a job's log file and remembers it.
 *        FR: Ouvre paresseusement le fichier de log d un job et le memorise.
 *
 * EN: An already-open job returns its existing state, which is what makes
 *     appendLine() safe to call before beginJob(). The directory is created on
 *     demand and UTF-8 is forced so non-ASCII plugin names survive.
 * FR: Un job deja ouvert renvoie son etat existant, ce qui rend appendLine()
 *     appelable sans risque avant beginJob(). Le dossier est cree a la demande
 *     et l UTF-8 est force pour que les noms de plugin non ASCII survivent.
 *
 * \param jobId EN: Job to open. / FR: Job a ouvrir.
 * \param jobName EN: Name used in the file name. / FR: Nom utilise dans le nom de fichier.
 * \return EN: The open state, or nullptr when creation/opening failed.
 *         FR: L etat ouvert, ou nullptr si la creation/l ouverture a echoue.
 */
JobLogWriter::OpenLog *JobLogWriter::openFor(const QString &jobId, const QString &jobName)
{
    if (auto *existing = m_open.value(jobId, nullptr))
        return existing;

    if (!QDir{}.mkpath(m_directory))
        return nullptr;

    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));

    // EN: Name first so the directory sorts usefully, then a timestamp, then a
    //     short id fragment to keep two runs of the same job distinct.
    // FR: Le nom d abord pour que le dossier se trie utilement, puis un
    //     horodatage, puis un court fragment d identifiant pour distinguer deux
    //     executions du meme job.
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

/*!
 * \brief EN: Starts a fresh log file, optionally replacing a previous run's.
 *        FR: Demarre un fichier de log neuf, en remplacant eventuellement celui d une execution precedente.
 * \param jobId EN: Job identifier; empty ids are ignored. / FR: Identifiant du job ; les ids vides sont ignores.
 * \param jobName EN: Name used in the file name and header. / FR: Nom utilise dans le nom de fichier et l en-tete.
 */
void JobLogWriter::beginJob(const QString &jobId, const QString &jobName)
{
    if (jobId.isEmpty())
        return;

    // EN: A re-run starts a new file rather than appending to the previous one.
    // FR: Une nouvelle execution demarre un fichier neuf plutot que d ajouter au precedent.
    endJob(jobId);

    if (OpenLog *log = openFor(jobId, jobName)) {
        log->stream << QStringLiteral("# %1 - %2\n")
                           .arg(jobName,
                                QDateTime::currentDateTime().toString(Qt::ISODate));
    }
}

/*!
 * \brief EN: Writes one timestamped, level-tagged line.
 *        FR: Ecrit une ligne horodatee et prefixee par son niveau.
 * \param jobId EN: Job the line belongs to. / FR: Job auquel la ligne appartient.
 * \param level EN: Severity shown in brackets. / FR: Severite affichee entre crochets.
 * \param message EN: Text to write. / FR: Texte a ecrire.
 */
void JobLogWriter::appendLine(const QString &jobId, LogLevel level, const QString &message)
{
    if (jobId.isEmpty())
        return;

    // EN: Tolerate a line arriving before beginJob(): losing output because of an
    //     ordering detail would defeat the purpose of writing it down.
    // FR: Tolerer une ligne arrivant avant beginJob() : perdre de la sortie a
    //     cause d un detail d ordre irait contre le but meme de l ecrire.
    OpenLog *log = openFor(jobId, QStringLiteral("job"));
    if (!log)
        return;

    log->stream << QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss"))
                << QStringLiteral(" [") << toKey(level) << QStringLiteral("] ")
                << message << QLatin1Char('\n');
}

/*!
 * \brief EN: Flushes, closes and forgets one job's log file.
 *        FR: Vide, ferme et oublie le fichier de log d un job.
 * \param jobId EN: Job to close; unknown ids are ignored.
 *             FR: Job a fermer ; les ids inconnus sont ignores.
 */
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

/*!
 * \brief EN: Closes every open job by iterating over a snapshot of the keys.
 *        FR: Ferme tous les jobs ouverts en iterant sur un instantane des cles.
 *
 * EN: The key list is copied first because endJob() removes entries from the
 *     hash while it runs.
 * FR: La liste des cles est d abord copiee car endJob() retire des entrees du
 *     hash pendant son execution.
 */
void JobLogWriter::closeAll()
{
    const QStringList ids = m_open.keys();
    for (const QString &id : ids)
        endJob(id);
}

/*!
 * \brief EN: Tells whether a path is one of the files currently being written.
 *        FR: Indique si un chemin est l un des fichiers en cours d ecriture.
 * \param absolutePath EN: Absolute path to look for. / FR: Chemin absolu a rechercher.
 * \return EN: True when an open log has this exact path.
 *         FR: Vrai quand un log ouvert a exactement ce chemin.
 */
bool JobLogWriter::isOpen(const QString &absolutePath) const
{
    for (const OpenLog *log : m_open) {
        if (log && log->path == absolutePath)
            return true;
    }
    return false;
}

/*!
 * \brief EN: Returns the current file path for one job.
 *        FR: Renvoie le chemin du fichier courant d un job.
 * \param jobId EN: Job to look up. / FR: Job a rechercher.
 * \return EN: The path, or an empty string when nothing is open.
 *         FR: Le chemin, ou une chaine vide quand rien n est ouvert.
 */
QString JobLogWriter::filePathFor(const QString &jobId) const
{
    const OpenLog *log = m_open.value(jobId, nullptr);
    return log ? log->path : QString();
}

/*!
 * \brief EN: Deletes every closed log file, one by one.
 *        FR: Supprime tous les fichiers de log fermes, un par un.
 *
 * EN: Only "*.log" files are considered, so the directory can safely hold
 *     other artefacts. Files still open for a running build are skipped: the
 *     removal would not stop the writer, it would only lose that build's log.
 * FR: Seuls les fichiers "*.log" sont consideres, le dossier peut donc contenir
 *     d autres artefacts sans risque. Les fichiers encore ouverts pour un build
 *     en cours sont ignores : la suppression n arreterait pas l ecriture, elle
 *     ne ferait que perdre le journal de ce build.
 *
 * \return EN: How many files were deleted. / FR: Combien de fichiers ont ete supprimes.
 */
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

/*!
 * \brief EN: Removes log files whose last modification is older than a cutoff.
 *        FR: Supprime les fichiers de log dont la derniere modification precede un seuil.
 *
 * EN: Age is measured from lastModified(), not from the name, so a file that
 *     was copied or touched recently is kept. A non-positive day count
 *     disables pruning entirely, which is the safe default for tests.
 * FR: L age est mesure via lastModified(), pas via le nom, afin qu un fichier
 *     recemment copie ou touche soit conserve. Un nombre de jours non positif
 *     desactive completement l elagage, ce qui est le choix par defaut sans
 *     risque pour les tests.
 *
 * \param days EN: Age threshold in days. / FR: Seuil d age en jours.
 * \return EN: How many files were deleted. / FR: Combien de fichiers ont ete supprimes.
 */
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
        // EN: Never delete a file we are still writing to.
        // FR: Ne jamais supprimer un fichier dans lequel on ecrit encore.
        if (isOpen(info.absoluteFilePath()))
            continue;
        if (QFile::remove(info.absoluteFilePath()))
            ++removed;
    }
    return removed;
}

} // namespace pb
