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
    static QString readAll(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return {};
        return QString::fromUtf8(f.readAll());
    }

    static QStringList logFiles(const QString &dir)
    {
        return QDir(dir).entryList({QStringLiteral("*.log")}, QDir::Files);
    }

private slots:
    // -- Writing -----------------------------------------------------------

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

    void emptyJobIdIsIgnored()
    {
        QTemporaryDir tmp;
        JobLogWriter writer;
        writer.setLogsDirectory(tmp.path());
        writer.appendLine(QString(), LogLevel::Info, QStringLiteral("nowhere"));
        QVERIFY(logFiles(tmp.path()).isEmpty());
    }

    // -- File naming -------------------------------------------------------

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

    // -- Pruning -----------------------------------------------------------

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

    void pruningAMissingDirectoryIsHarmless()
    {
        JobLogWriter writer;
        writer.setLogsDirectory(QStringLiteral("C:/definitely/not/here"));
        QCOMPARE(writer.pruneOlderThan(1), 0);
    }

    // -- Emptying the folder ------------------------------------------------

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
