// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/io/JobLogWriter.h"
#include "TestFormatting.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace pb;

/*!
 * \brief Per-job log files written alongside the capped in-memory log.
 *
 * EN: The in-memory model drops its oldest lines once it hits its cap, and the
 *     oldest lines are where the first error usually is. These tests check the
 *     disk copy keeps everything, keeps each job separate, and never lets a
 *     user-supplied plugin name escape into the file path.
 *
 * FR: Le modele en memoire jette ses lignes les plus anciennes une fois son
 *     plafond atteint, or c est la que se trouve d ordinaire la premiere
 *     erreur. Ces tests verifient que la copie disque conserve tout, garde les
 *     jobs separes, et n autorise jamais un nom de plugin fourni par
 *     l utilisateur a s echapper dans le chemin du fichier.
 */
class tst_JobLogWriter : public QObject
{
    Q_OBJECT

private:
    // EN: Read a log file as UTF-8, returning empty text when it cannot be opened.
    // FR: Lit un journal en UTF-8 et renvoie un texte vide s'il ne peut pas etre ouvert.
    static QString readAll(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return {};
        return QString::fromUtf8(f.readAll());
    }

    // EN: List the .log files in a directory, for assertions on pruning and clearing.
    // FR: Liste les fichiers .log d'un dossier, pour verifier l'elagage et le vidage.
    static QStringList logFiles(const QString &dir)
    {
        return QDir(dir).entryList({QStringLiteral("*.log")}, QDir::Files);
    }

private slots:
    // EN: -- Writing -----------------------------------------------------------
    // FR: -- Ecriture ----------------------------------------------------------

    // EN: Each job gets its own .log file, and the severity tag is written for skimming.
    // FR: Chaque job obtient son propre fichier .log, avec l etiquette de severite pour le survol.
    void writesLinesToAFilePerJob()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("EOSAuth"));
        writer.appendLine(QStringLiteral("job-1"), LogLevel::Info,
                          QStringLiteral("Compiling module"));
        writer.appendLine(QStringLiteral("job-1"), LogLevel::Error,
                          QStringLiteral("undeclared identifier"));
        const QString path = writer.filePathFor(QStringLiteral("job-1"));
        QVERIFY(!path.isEmpty());
        writer.endJob(QStringLiteral("job-1"));

        const QString content = readAll(path);
        QVERIFY(content.contains(QLatin1String("Compiling module")));
        QVERIFY(content.contains(QLatin1String("undeclared identifier")));
        // The severity is recorded, so a file can be skimmed for errors.
        QVERIFY(content.contains(QLatin1String("[ERROR]")));
    }

    // EN: The disk log has no cap: the first line survives after 6000 appends.
    // FR: Le journal disque n a pas de plafond : la premiere ligne survit apres 6000 ajouts.
    void keepsEveryLineEvenWhenTheMemoryLogWouldHaveDropped()
    {
        // The whole reason this class exists: no cap on disk.
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("Big"));
        for (int i = 0; i < 6000; ++i) {
            writer.appendLine(QStringLiteral("job-1"), LogLevel::Info,
                              QStringLiteral("line ") + QString::number(i));
        }
        const QString path = writer.filePathFor(QStringLiteral("job-1"));
        writer.endJob(QStringLiteral("job-1"));

        const QString content = readAll(path);
        // Both ends survive, including the very first line.
        QVERIFY(content.contains(QLatin1String("line 0\n")));
        QVERIFY(content.contains(QLatin1String("line 5999")));
    }

    // EN: Concurrent jobs write to distinct files and cannot see each other s lines.
    // FR: Des jobs concurrents ecrivent dans des fichiers distincts et ne voient pas les lignes des autres.
    void separatesConcurrentJobs()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("job-A"), QStringLiteral("EOSAuth"));
        writer.beginJob(QStringLiteral("job-B"), QStringLiteral("ASA"));

        writer.appendLine(QStringLiteral("job-A"), LogLevel::Info, QStringLiteral("from A"));
        writer.appendLine(QStringLiteral("job-B"), LogLevel::Info, QStringLiteral("from B"));

        const QString pathA = writer.filePathFor(QStringLiteral("job-A"));
        const QString pathB = writer.filePathFor(QStringLiteral("job-B"));
        QVERIFY(pathA != pathB);

        writer.closeAll();

        QVERIFY(readAll(pathA).contains(QLatin1String("from A")));
        QVERIFY(!readAll(pathA).contains(QLatin1String("from B")));
        QVERIFY(readAll(pathB).contains(QLatin1String("from B")));
    }

    // EN: A line arriving before beginJob() still opens the file, so no early output is lost.
    // FR: Une ligne arrivant avant beginJob() ouvre quand meme le fichier : aucune sortie precoce n est perdue.
    void lineArrivingBeforeBeginJobIsStillKept()
    {
        // Losing output to an ordering detail would defeat the purpose.
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.appendLine(QStringLiteral("job-x"), LogLevel::Warning,
                          QStringLiteral("early line"));
        const QString path = writer.filePathFor(QStringLiteral("job-x"));
        QVERIFY(!path.isEmpty());
        writer.endJob(QStringLiteral("job-x"));

        QVERIFY(readAll(path).contains(QLatin1String("early line")));
    }

    // EN: Re-running a job truncates its log instead of mixing two runs.
    // FR: Relancer un job tronque son journal au lieu de melanger deux passes.
    void reRunningAJobStartsAFreshFile()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("EOSAuth"));
        writer.appendLine(QStringLiteral("job-1"), LogLevel::Info, QStringLiteral("first run"));
        writer.endJob(QStringLiteral("job-1"));

        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("EOSAuth"));
        writer.appendLine(QStringLiteral("job-1"), LogLevel::Info, QStringLiteral("second run"));
        const QString second = writer.filePathFor(QStringLiteral("job-1"));
        writer.endJob(QStringLiteral("job-1"));

        // The previous run's output is not mixed into the new file.
        const QString content = readAll(second);
        QVERIFY(content.contains(QLatin1String("second run")));
        QVERIFY(!content.contains(QLatin1String("first run")));
    }

    // EN: Calling endJob() twice is harmless and clears the file mapping once.
    // FR: Appeler endJob() deux fois est sans danger et efface une seule fois la correspondance de fichier.
    void closingIsIdempotent()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());
        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("X"));
        writer.endJob(QStringLiteral("job-1"));
        writer.endJob(QStringLiteral("job-1"));   // must not crash
        QVERIFY(writer.filePathFor(QStringLiteral("job-1")).isEmpty());
    }

    // EN: An empty job id creates no file.
    // FR: Un identifiant de job vide ne cree aucun fichier.
    void emptyJobIdIsIgnored()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());
        writer.appendLine(QString(), LogLevel::Info, QStringLiteral("nowhere"));
        QVERIFY(logFiles(tmp.path()).isEmpty());
    }

    // EN: -- File naming -------------------------------------------------------
    // FR: -- Nommage des fichiers ----------------------------------------------

    // EN: A plugin name with ../ or reserved characters stays inside the log directory.
    // FR: Un nom de plugin contenant ../ ou des caracteres reserves reste dans le dossier de journaux.
    void plugInNameCannotEscapeIntoThePath()
    {
        // Plugin names come from the user; a slash would break the path.
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("job-1"),
                        QStringLiteral("../../evil name:with*chars"));
        const QString path = writer.filePathFor(QStringLiteral("job-1"));
        writer.endJob(QStringLiteral("job-1"));

        QVERIFY(!path.isEmpty());
        // The file lands in the log directory and nowhere else.
        QCOMPARE(QFileInfo(path).absolutePath(), QDir(tmp.path()).absolutePath());
        QVERIFY(!QFileInfo(path).fileName().contains(QLatin1Char('/')));
        QVERIFY(!QFileInfo(path).fileName().contains(QLatin1String("..")));
    }

    // EN: The log file name starts with the plugin name and ends in .log, so it is recognisable.
    // FR: Le nom du journal commence par le nom du plugin et finit par .log, pour rester reconnaissable.
    void fileNameCarriesTheJobName()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());
        writer.beginJob(QStringLiteral("abcdef1234"), QStringLiteral("EOSAuth"));
        const QString name = QFileInfo(writer.filePathFor(QStringLiteral("abcdef1234"))).fileName();
        writer.closeAll();
        QVERIFY(name.startsWith(QLatin1String("EOSAuth_")));
        QVERIFY(name.endsWith(QLatin1String(".log")));
    }

    // EN: -- Pruning -----------------------------------------------------------
    // FR: -- Elagage -----------------------------------------------------------

    // EN: pruneOlderThan() removes only files older than the given number of days.
    // FR: pruneOlderThan() ne retire que les fichiers plus vieux que le nombre de jours donne.
    void prunesOldFilesOnly()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        // One recent file, written normally.
        writer.beginJob(QStringLiteral("job-new"), QStringLiteral("Recent"));
        writer.endJob(QStringLiteral("job-new"));

        // One deliberately aged file.
        const QString oldPath = tmp.path() + QStringLiteral("/Old_20200101-000000_deadbeef.log");
        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write("stale\n");
        old.close();
        QVERIFY(QFile::exists(oldPath));

        // Everything is younger than a year, so nothing goes.
        QCOMPARE(writer.pruneOlderThan(365), 0);
        QCOMPARE(logFiles(tmp.path()).size(), 2);
    }

    // EN: A zero or negative age disables pruning instead of deleting everything.
    // FR: Un age nul ou negatif desactive l elagage au lieu de tout supprimer.
    void pruningIsDisabledForNonPositiveAges()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());
        writer.beginJob(QStringLiteral("job-1"), QStringLiteral("X"));
        writer.endJob(QStringLiteral("job-1"));

        QCOMPARE(writer.pruneOlderThan(0), 0);
        QCOMPARE(writer.pruneOlderThan(-5), 0);
        QCOMPARE(logFiles(tmp.path()).size(), 1);
    }

    // EN: Pruning a directory that does not exist returns zero without error.
    // FR: Elaguer un dossier inexistant renvoie zero sans erreur.
    void pruningAMissingDirectoryIsHarmless()
    {
        JobLogWriter writer;
        writer.setLogsDirectory(QStringLiteral("C:/definitely/not/here"));
        QCOMPARE(writer.pruneOlderThan(1), 0);
    }

    // EN: -- Emptying the folder ------------------------------------------------
    // FR: -- Vidage du dossier ---------------------------------------------------

    // EN: removeAllLogs() deletes every .log file and reports how many.
    // FR: removeAllLogs() supprime tous les fichiers .log et indique combien.
    void removeAllLogsDeletesEveryFile()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        for (const QString &job : {QStringLiteral("a"), QStringLiteral("b"),
                                   QStringLiteral("c")}) {
            writer.beginJob(job, job);
            writer.appendLine(job, LogLevel::Info, QStringLiteral("hello"));
            writer.endJob(job);
        }
        QCOMPARE(QDir(tmp.path()).entryList({QStringLiteral("*.log")},
                                            QDir::Files).count(), 3);

        QCOMPARE(writer.removeAllLogs(), 3);
        QCOMPARE(QDir(tmp.path()).entryList({QStringLiteral("*.log")},
                                            QDir::Files).count(), 0);
    }

    // EN: The log of a build still in progress is preserved by removeAllLogs().
    // FR: Le journal d un build en cours est conserve par removeAllLogs().
    void removeAllLogsKeepsTheFileAStillRunningBuildIsWriting()
    {
        // Deleting it would not stop the writer, it would only lose the log of
        // the build currently in progress.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        writer.beginJob(QStringLiteral("done"), QStringLiteral("done"));
        writer.appendLine(QStringLiteral("done"), LogLevel::Info,
                          QStringLiteral("finished"));
        writer.endJob(QStringLiteral("done"));

        writer.beginJob(QStringLiteral("live"), QStringLiteral("live"));
        writer.appendLine(QStringLiteral("live"), LogLevel::Info,
                          QStringLiteral("still going"));

        QCOMPARE(writer.removeAllLogs(), 1);

        const QString kept = writer.filePathFor(QStringLiteral("live"));
        QVERIFY(!kept.isEmpty());
        QVERIFY(QFile::exists(kept));

        writer.endJob(QStringLiteral("live"));
    }

    // EN: Clearing an empty log folder returns zero and does not fail.
    // FR: Vider un dossier de journaux deja vide renvoie zero sans echouer.
    void removeAllLogsOnAnEmptyFolderIsHarmless()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());

        QCOMPARE(writer.removeAllLogs(), 0);
    }

};

QTEST_MAIN(tst_JobLogWriter)
#include "tst_joblogwriter.moc"
