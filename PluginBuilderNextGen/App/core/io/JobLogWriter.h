// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTypes.h"

#include <QFile>
#include <QHash>
#include <QObject>
#include <QTextStream>

namespace pb {

/*!
 * \brief Mirrors every build log line to a file, one file per job.
 *
 * EN: The in-memory log is capped so the application does not grow without
 *     bound, which means the oldest lines are dropped as a build goes on.
 *     With several builds running at once, each emitting thousands of lines,
 *     the cap is reached quickly -- and the lines that vanish first are the
 *     early ones, exactly where the first error usually is.
 *
 *     This writer keeps the full history on disk instead. It is deliberately
 *     dumb: open on the first line of a job, append, close when the job ends.
 *     Nothing is parsed or reformatted, so the file is what UAT actually said.
 *
 *     Writes are line-buffered rather than flushed per line: a build produces
 *     thousands of lines and one fsync each would visibly slow it down. The
 *     stream is flushed when the job closes, and on destruction, so a finished
 *     build always has a complete file.
 *
 * FR: Le journal en memoire est plafonne pour que l application ne grossisse
 *     pas indefiniment, ce qui signifie que les lignes les plus anciennes sont
 *     jetees au fil du build. Avec plusieurs builds simultanes crachant chacun
 *     des milliers de lignes, le plafond arrive vite -- et les lignes qui
 *     disparaissent en premier sont les plus anciennes, precisement la ou se
 *     trouve d ordinaire la premiere erreur.
 *
 *     Cet ecrivain conserve l historique complet sur disque. Il est
 *     volontairement bete : ouvrir a la premiere ligne d un job, ajouter,
 *     fermer a la fin du job. Rien n est analyse ni reformate, le fichier
 *     contient donc ce qu UAT a reellement dit.
 *
 *     L ecriture est tamponnee par lignes plutot que videe a chaque ligne : un
 *     build en produit des milliers, et un fsync par ligne le ralentirait
 *     visiblement. Le flux est vide a la fermeture du job et a la destruction,
 *     de sorte qu un build termine a toujours un fichier complet.
 */
class JobLogWriter : public QObject
{
    Q_OBJECT

public:
    explicit JobLogWriter(QObject *parent = nullptr);
    ~JobLogWriter() override;

    /*!
     * \brief Directory the log files are written to.
     *
     * Defaults to `<AppData>/logs`. Created lazily on the first write.
     */
    QString logsDirectory() const { return m_directory; }
    void    setLogsDirectory(const QString &path);

    /*!
     * \brief Start a file for \a jobId, replacing any previous session's.
     *
     * \a jobName only shapes the file name; the job id keeps it unique.
     */
    void beginJob(const QString &jobId, const QString &jobName);

    //! Append one line. Opens the file if beginJob() was not called.
    void appendLine(const QString &jobId, LogLevel level, const QString &message);

    //! Flush and close \a jobId's file.
    void endJob(const QString &jobId);

    //! Flush and close every open file.
    void closeAll();

    //! Path of \a jobId's current file, or empty when none is open.
    QString filePathFor(const QString &jobId) const;

    /*!
     * \brief Delete log files older than \a days.
     *
     * Called at startup: without it the directory grows forever, and nobody
     * ever goes looking for last month's build output.
     * \return how many files were removed.
     */
    int pruneOlderThan(int days);

    /*!
     * \brief Delete every log file on disk.
     *
     * EN: Logs accumulate one file per job and nobody ever goes looking for
     *     them until something breaks, so there has to be a way to empty the
     *     folder without hunting for it in AppData.
     *
     *     A file a build is still writing to is left alone: removing it would
     *     not stop the writer, it would only lose the running build's log.
     *
     * FR: Les journaux s accumulent a raison d un fichier par job, et personne
     *     ne va les chercher tant que rien ne casse : il faut donc pouvoir
     *     vider le dossier sans partir a sa recherche dans AppData.
     *
     *     Un fichier qu un build est en train d ecrire est laisse tranquille :
     *     le supprimer n arreterait pas l ecriture, cela ne ferait que perdre
     *     le journal du build en cours.
     *
     * \return How many files were deleted.
     */
    int removeAllLogs();

private:
    struct OpenLog {
        QFile      *file { nullptr };
        QTextStream stream;
        QString     path;
    };

    OpenLog *openFor(const QString &jobId, const QString &jobName);

    //! True while a build still holds \a absolutePath open for writing.
    bool isOpen(const QString &absolutePath) const;

    QString                    m_directory;
    QHash<QString, OpenLog *>  m_open;
};

} // namespace pb
