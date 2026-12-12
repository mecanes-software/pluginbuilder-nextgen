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
 * \brief EN: Mirrors every build log line to a file, one file per job.
 *        FR: Recopie chaque ligne de log de build dans un fichier, un fichier par job.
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
    /*!
     * \brief EN: Creates a writer that will log under the default AppData directory.
     *        FR: Cree un ecrivain qui journalisera sous le dossier AppData par defaut.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit JobLogWriter(QObject *parent = nullptr);

    /*!
     * \brief EN: Closes every file still open.
     *        FR: Ferme tous les fichiers encore ouverts.
     *
     * EN: Destruction is a last-resort flush: a job that was never ended still
     *     leaves a complete file behind.
     * FR: La destruction est un vidage de dernier recours : un job jamais
     *     termine laisse malgre tout un fichier complet.
     */
    ~JobLogWriter() override;

    /*!
     * \brief EN: Directory the log files are written to.
     *        FR: Dossier dans lequel les fichiers de log sont ecrits.
     *
     * EN: Defaults to `<AppData>/logs`. Created lazily on the first write.
     * FR: Vaut `<AppData>/logs` par defaut. Cree paresseusement a la premiere ecriture.
     *
     * \return EN: The current log directory. / FR: Le dossier de logs courant.
     */
    QString logsDirectory() const { return m_directory; }

    /*!
     * \brief EN: Changes the output directory.
     *        FR: Change le dossier de sortie.
     *
     * EN: Every open file is closed first, so a build never keeps writing into
     *     the previous directory after the switch. An empty path is ignored.
     * FR: Tous les fichiers ouverts sont d abord fermes, afin qu un build ne
     *     continue jamais d ecrire dans l ancien dossier apres le changement.
     *     Un chemin vide est ignore.
     *
     * \param path EN: New log directory. / FR: Nouveau dossier de logs.
     */
    void    setLogsDirectory(const QString &path);

    /*!
     * \brief EN: Start a file for \a jobId, replacing any previous session's.
     *        FR: Demarre un fichier pour \a jobId, en remplacant celui d une session precedente.
     *
     * EN: \a jobName only shapes the file name; the job id keeps it unique.
     * FR: \a jobName ne fait que faconner le nom de fichier ; l identifiant du job assure l unicite.
     *
     * EN: The file starts with a comment header holding the job name and an
     *     ISO date, so a log found later is self-describing.
     * FR: Le fichier commence par un en-tete de commentaire contenant le nom du
     *     job et une date ISO, afin qu un log retrouve plus tard se decrive seul.
     *
     * \param jobId EN: Unique job identifier. / FR: Identifiant unique du job.
     * \param jobName EN: Human-readable name used in the file name.
     *                FR: Nom lisible utilise dans le nom de fichier.
     */
    void beginJob(const QString &jobId, const QString &jobName);

    /*!
     * \brief EN: Append one line. Opens the file if beginJob() was not called.
     *        FR: Ajoute une ligne. Ouvre le fichier si beginJob() n a pas ete appele.
     *
     * EN: Each line is stamped with the local time and the level key, matching
     *     the in-memory log format.
     * FR: Chaque ligne est horodatee en heure locale et prefixee par la cle de
     *     niveau, au format du journal en memoire.
     *
     * \param jobId EN: Job the line belongs to. / FR: Job auquel la ligne appartient.
     * \param level EN: Severity of the line. / FR: Severite de la ligne.
     * \param message EN: Text to write, already formatted. / FR: Texte a ecrire, deja formate.
     */
    void appendLine(const QString &jobId, LogLevel level, const QString &message);

    /*!
     * \brief EN: Flush and close \a jobId's file.
     *        FR: Vide et ferme le fichier de \a jobId.
     * \param jobId EN: Job whose file must be closed. / FR: Job dont le fichier doit etre ferme.
     */
    void endJob(const QString &jobId);

    /*!
     * \brief EN: Flush and close every open file.
     *        FR: Vide et ferme tous les fichiers ouverts.
     */
    void closeAll();

    /*!
     * \brief EN: Path of \a jobId's current file, or empty when none is open.
     *        FR: Chemin du fichier courant de \a jobId, ou vide si aucun n est ouvert.
     * \param jobId EN: Job to look up. / FR: Job a rechercher.
     * \return EN: The absolute file path, or an empty string.
     *         FR: Le chemin absolu du fichier, ou une chaine vide.
     */
    QString filePathFor(const QString &jobId) const;

    /*!
     * \brief EN: Delete log files older than \a days.
     *        FR: Supprime les fichiers de log plus anciens que \a days jours.
     *
     * EN: Called at startup: without it the directory grows forever, and nobody
     *     ever goes looking for last month's build output.
     * FR: Appele au demarrage : sans cela le dossier grossit sans fin, et
     *     personne ne va jamais chercher la sortie de build du mois dernier.
     *
     * EN: Files still open for writing are skipped regardless of their age.
     * FR: Les fichiers encore ouverts en ecriture sont ignores quel que soit leur age.
     *
     * \param days EN: Age threshold in days; zero or less disables pruning.
     *             FR: Seuil d age en jours ; zero ou moins desactive l elagage.
     * \return EN: how many files were removed.
     *         FR: combien de fichiers ont ete supprimes.
     */
    int pruneOlderThan(int days);

    /*!
     * \brief EN: Delete every log file on disk.
     *        FR: Supprime tous les fichiers de log sur disque.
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
     * \return EN: How many files were deleted. / FR: Combien de fichiers ont ete supprimes.
     */
    int removeAllLogs();

private:
    /*!
     * \brief EN: State of one job's log file while it is being written.
     *        FR: Etat du fichier de log d un job pendant son ecriture.
     *
     * EN: The stream is kept here rather than rebuilt per line so UTF-8
     *     encoding and buffering are configured exactly once.
     * FR: Le flux est conserve ici plutot que reconstruit a chaque ligne, afin
     *     que l encodage UTF-8 et le tampon soient configures une seule fois.
     */
    struct OpenLog {
        QFile      *file { nullptr };  ///< EN: Owned file handle. / FR: Poignee de fichier possedee.
        QTextStream stream;            ///< EN: UTF-8 stream bound to \a file. / FR: Flux UTF-8 lie a \a file.
        QString     path;              ///< EN: Absolute path, used by isOpen(). / FR: Chemin absolu, utilise par isOpen().
    };

    /*!
     * \brief EN: Opens (once) the log file for a job and returns its state.
     *        FR: Ouvre (une seule fois) le fichier de log d un job et renvoie son etat.
     *
     * EN: The directory is created on demand; the file name combines the job
     *     name, a timestamp and a short id fragment. Returns nullptr when the
     *     directory cannot be created or the file cannot be opened.
     * FR: Le dossier est cree a la demande ; le nom de fichier combine le nom
     *     du job, un horodatage et un fragment court de l identifiant. Renvoie
     *     nullptr si le dossier ne peut etre cree ou le fichier ouvert.
     *
     * \param jobId EN: Job to open. / FR: Job a ouvrir.
     * \param jobName EN: Name used to build the file name. / FR: Nom utilise pour construire le nom de fichier.
     * \return EN: The opened state, or nullptr on failure.
     *         FR: L etat ouvert, ou nullptr en cas d echec.
     */
    OpenLog *openFor(const QString &jobId, const QString &jobName);

    /*!
     * \brief EN: True while a build still holds \a absolutePath open for writing.
     *        FR: Vrai tandis qu un build tient encore \a absolutePath ouvert en ecriture.
     * \param absolutePath EN: Absolute file path to test. / FR: Chemin absolu de fichier a tester.
     * \return EN: True when the path belongs to an open log.
     *         FR: Vrai quand le chemin correspond a un log ouvert.
     */
    bool isOpen(const QString &absolutePath) const;

    QString                    m_directory;  ///< EN: Directory holding every log. / FR: Dossier contenant tous les logs.
    QHash<QString, OpenLog *>  m_open;       ///< EN: jobId -> open file state. / FR: jobId -> etat du fichier ouvert.
};

} // namespace pb
