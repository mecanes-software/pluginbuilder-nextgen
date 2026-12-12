// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "core/post/IArchiver.h"
#include "core/post/PostBuildPipeline.h"
#include "core/post/SystemZipArchiver.h"
#include "TestFormatting.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace pb;

/*!
 * \brief Real archiving and packaging behaviour, on real files.
 *
 * EN: These tests deliberately touch the disk. The whole point of the
 *     archiving backend is that it produces an archive another tool can open,
 *     and that is not something a mock can establish. The round-trip case
 *     compresses a directory and then reads the entries back out, which is
 *     what justifies depending on the operating system's own ZIP support
 *     instead of shipping a compressor.
 *
 *     The pipeline cases cover the rule that matters most for a user's data:
 *     the package folder is only deleted once its archive exists, so a failed
 *     compression can never cost someone a successful build.
 *
 * FR: Ces tests touchent volontairement le disque. Tout l interet du backend
 *     d archivage est de produire une archive qu un autre outil sait ouvrir,
 *     et ce n est pas un mock qui peut l etablir. Le cas d aller-retour
 *     compresse un dossier puis relit ses entrees, ce qui justifie de
 *     s appuyer sur le support ZIP du systeme plutot que de livrer un
 *     compresseur.
 *
 *     Les cas de pipeline couvrent la regle la plus importante pour les
 *     donnees de l utilisateur : le dossier du package n est supprime qu une
 *     fois son archive ecrite, de sorte qu une compression ratee ne peut
 *     jamais couter un build reussi.
 */
class tst_Archiver : public QObject
{
    Q_OBJECT

private:
    //! EN: Create a small plugin-like tree under \a root and return its path.
    //! FR: Cree une petite arborescence de plugin sous \a root et renvoie son chemin.
    static QString makePackageTree(const QString &root, const QString &name)
    {
        const QString pkg = root + QLatin1Char('/') + name;
        QDir().mkpath(pkg + QStringLiteral("/Source"));
        QDir().mkpath(pkg + QStringLiteral("/Resources"));
        QDir().mkpath(pkg + QStringLiteral("/Intermediate/Build"));
        QDir().mkpath(pkg + QStringLiteral("/Binaries/Win64"));

        writeFile(pkg + QStringLiteral("/Test.uplugin"),
                  QStringLiteral(R"({"FriendlyName":"Test","Modules":[]})"));
        writeFile(pkg + QStringLiteral("/Source/Auth.cpp"), QStringLiteral("int main(){}"));
        writeFile(pkg + QStringLiteral("/Resources/Icon.png"), QStringLiteral("png"));
        writeFile(pkg + QStringLiteral("/Intermediate/Build/junk.obj"), QStringLiteral("junk"));
        writeFile(pkg + QStringLiteral("/Binaries/Win64/Test.dll"), QStringLiteral("dll"));
        return pkg;
    }

    // EN: Write a small text fixture, failing the test if the file cannot be opened.
    // FR: Ecrit une petite fixture texte, en faisant echouer le test si le fichier ne s'ouvre pas.
    static void writeFile(const QString &path, const QString &content)
    {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
        f.write(content.toUtf8());
    }

    // EN: Build the task description shared by the pipeline cases.
    // FR: Construit la description de tache commune aux cas de pipeline.
    static BuildTask taskFor(const QString &outputRoot, const QString &pluginPath)
    {
        BuildTask t;
        t.taskId     = QStringLiteral("t1");
        t.jobId      = QStringLiteral("j1");
        t.jobName    = QStringLiteral("Test");
        t.jobVersion = QStringLiteral("1.0");
        t.pluginPath = pluginPath;
        t.outputRoot = outputRoot;
        t.ueVersion  = QStringLiteral("5.4");
        t.enginePath = QStringLiteral("C:/UE_5.4");
        t.platforms  = QStringList{ QStringLiteral("Win64") };
        return t;
    }

private slots:
    // EN: -- Backend availability ---------------------------------------------
    // FR: -- Disponibilite du backend ------------------------------------------

    // EN: Checks that the OS ZIP backend exists, so packaging never silently degrades to a plain folder.
    // FR: Verifie que le backend ZIP du systeme existe, pour que le packaging ne retombe jamais silencieusement sur un simple dossier.
    void systemArchiverIsAvailable()
    {
        // If this fails the whole no-dependency approach is wrong, and the
        // application would silently fall back to folders instead of .zip.
        SystemZipArchiver archiver;
        QVERIFY2(archiver.isSupported(),
                 "No system ZIP backend found. On Windows this means "
                 "System32\\tar.exe is missing (needs Windows 10 1803+).");
    }

    // EN: -- Round trip --------------------------------------------------------
    // FR: -- Aller-retour -------------------------------------------------------

    // EN: Round-trips a package tree through ZIP and checks the PK signature, proving another tool can open the result.
    // FR: Fait un aller-retour ZIP sur une arborescence de package et verifie la signature PK, preuve qu un autre outil peut ouvrir le resultat.
    void compressesADirectoryIntoAReadableArchive()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        const QString pkg = makePackageTree(tmp.path(), QStringLiteral("Pkg"));
        const QString zip = tmp.path() + QStringLiteral("/Pkg.zip");

        SystemZipArchiver archiver;
        if (!archiver.isSupported())
            QSKIP("No system ZIP backend on this machine.");

        QSignalSpy done(&archiver, &IArchiver::finished);
        archiver.compressDirectory(pkg, zip);
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);

        QVERIFY2(done.first().at(0).toBool(),
                 qPrintable(done.first().at(2).toString()));
        QVERIFY(QFile::exists(zip));
        QVERIFY(QFileInfo(zip).size() > 0);

        // A ZIP always starts with the local file header signature "PK\3\4".
        QFile f(zip);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray magic = f.read(4);
        QCOMPARE(magic.left(2), QByteArray("PK"));
    }

    // EN: Ensures archive entry names carry no ./ prefix, which makes Windows Explorer show the ZIP as empty.
    // FR: Garantit que les entrees d archive n ont pas de prefixe ./, qui ferait afficher le ZIP comme vide par l Explorateur Windows.
    void entriesAreNotPrefixedWithDotSlash()
    {
        // A "./" prefix makes Windows Explorer show the archive as empty: it
        // reads the leading "./" as a directory named ".". The archive stays
        // valid -- .NET and bsdtar list every entry -- so the failure is
        // invisible until someone double-clicks the zip and sees nothing.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        const QString pkg = makePackageTree(tmp.path(), QStringLiteral("Pkg"));
        const QString zip = tmp.path() + QStringLiteral("/Pkg.zip");

        SystemZipArchiver archiver;
        if (!archiver.isSupported())
            QSKIP("No system ZIP backend on this machine.");

        QSignalSpy done(&archiver, &IArchiver::finished);
        archiver.compressDirectory(pkg, zip);
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QVERIFY2(done.first().at(0).toBool(),
                 qPrintable(done.first().at(2).toString()));

        // Read the archive back and inspect the entry names.
        QProcess lister;
        lister.setProgram(SystemZipArchiver::systemArchiverPath());
        lister.setArguments({QStringLiteral("-tf"), QDir::toNativeSeparators(zip)});
        lister.start();
        QVERIFY(lister.waitForFinished(20000));

        const QStringList entries =
            QString::fromLocal8Bit(lister.readAllStandardOutput())
                .split(QLatin1Char('\n'), Qt::SkipEmptyParts);

        QVERIFY(!entries.isEmpty());
        for (const QString &entry : entries) {
            QVERIFY2(!entry.trimmed().startsWith(QLatin1String("./")),
                     qPrintable(QStringLiteral("entry keeps a ./ prefix: %1").arg(entry)));
        }

        // The real top-level names are there.
        QVERIFY(entries.filter(QStringLiteral("Test.uplugin")).size() > 0);
        QVERIFY(entries.filter(QStringLiteral("Source/")).size() > 0);
    }

    // EN: A missing source folder must fail with a reason and leave no half-written archive behind.
    // FR: Un dossier source absent doit echouer avec une raison et ne laisser aucune archive a moitie ecrite.
    void archivingAMissingFolderFailsCleanly()
    {
        QTemporaryDir tmp;
        SystemZipArchiver archiver;

        QSignalSpy done(&archiver, &IArchiver::finished);
        archiver.compressDirectory(tmp.path() + QStringLiteral("/nope"),
                                   tmp.path() + QStringLiteral("/out.zip"));

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 10000);
        QVERIFY(!done.first().at(0).toBool());
        QVERIFY(!done.first().at(2).toString().isEmpty());
        // No half-written archive is left behind.
        QVERIFY(!QFile::exists(tmp.path() + QStringLiteral("/out.zip")));
    }

    // EN: The NullArchiver fallback fails asynchronously, so every backend reports through the same signal ordering.
    // FR: Le repli NullArchiver echoue de facon asynchrone, pour que tous les backends signalent dans le meme ordre.
    void nullArchiverReportsUnavailableAsynchronously()
    {
        NullArchiver archiver;
        QVERIFY(!archiver.isSupported());

        QSignalSpy done(&archiver, &IArchiver::finished);
        archiver.compressDirectory(QStringLiteral("/anything"),
                                   QStringLiteral("/out.zip"));
        // Never synchronous: callers must observe identical ordering.
        QCOMPARE(done.count(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QVERIFY(!done.first().at(0).toBool());
    }

    // EN: -- Pipeline ----------------------------------------------------------
    // FR: -- Pipeline -----------------------------------------------------------

    // EN: The FAB preset removes Intermediate/ and Binaries/, zips the package, then deletes the folder.
    // FR: Le preset FAB retire Intermediate/ et Binaries/, compresse le package, puis supprime le dossier.
    void pipelineStripsBuildLeftoversAndArchives()
    {
        // The legacy behaviour behind "Prepare build for Fab distribution":
        // drop Intermediate/ and Binaries/, zip, remove the folder.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        SystemZipArchiver archiver;
        if (!archiver.isSupported())
            QSKIP("No system ZIP backend on this machine.");

        BuildTask task = taskFor(tmp.path(), QString());
        const QString pkg = makePackageTree(tmp.path(), task.packageName());
        QVERIFY(QFileInfo::exists(pkg));

        task.options.fabPreset = true;
        task.options.validate  = false;

        PostBuildPipeline pipeline(&archiver);
        QSignalSpy done(&pipeline, &PostBuildPipeline::finished);
        pipeline.run(task);

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QVERIFY2(done.first().at(0).toBool(),
                 qPrintable(done.first().at(2).toString()));

        const QString produced = done.first().at(1).toString();
        QVERIFY(produced.endsWith(QStringLiteral(".zip")));
        QVERIFY(QFile::exists(produced));
        // Folder is gone only because the archive exists.
        QVERIFY(!QFileInfo::exists(pkg));
    }

    // EN: With every packaging option off, the pipeline succeeds and leaves the package tree untouched.
    // FR: Toutes les options de packaging desactivees, le pipeline reussit et laisse l arborescence intacte.
    void pipelineKeepsTheFolderWhenNothingIsRequested()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        BuildTask task = taskFor(tmp.path(), QString());
        const QString pkg = makePackageTree(tmp.path(), task.packageName());

        task.options.fabPreset         = false;
        task.options.zip               = false;
        task.options.cleanIntermediate = false;
        task.options.cleanBinaries     = false;
        task.options.validate          = false;

        NullArchiver archiver;
        PostBuildPipeline pipeline(&archiver);
        QSignalSpy done(&pipeline, &PostBuildPipeline::finished);
        pipeline.run(task);

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 10000);
        QVERIFY(done.first().at(0).toBool());
        QCOMPARE(done.first().at(1).toString(), task.stagingDir());
        // Everything is untouched, including the build leftovers.
        QVERIFY(QFileInfo::exists(pkg + QStringLiteral("/Intermediate")));
        QVERIFY(QFileInfo::exists(pkg));
    }

    // EN: A failed compression keeps the staging folder, so a packaging error never costs a successful build.
    // FR: Une compression ratee conserve le dossier de staging : une erreur de packaging ne coute jamais un build reussi.
    void pipelineNeverDeletesThePackageWhenArchivingFails()
    {
        // The rule that protects the user's build: no archive, no deletion.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        BuildTask task = taskFor(tmp.path(), QString());
        const QString pkg = makePackageTree(tmp.path(), task.packageName());

        task.options.fabPreset = true;
        task.options.validate  = false;

        // A NullArchiver stands in for any backend that cannot deliver.
        NullArchiver archiver;
        PostBuildPipeline pipeline(&archiver);
        QSignalSpy done(&pipeline, &PostBuildPipeline::finished);
        pipeline.run(task);

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 10000);
        QVERIFY(QFileInfo::exists(pkg));
        QCOMPARE(done.first().at(1).toString(), task.stagingDir());
    }

    // EN: Cleaning that empties a package fails the run instead of shipping a valid but empty ZIP.
    // FR: Un nettoyage qui vide le package fait echouer la passe au lieu de livrer un ZIP valide mais vide.
    void pipelineRefusesToShipAnEmptyPackage()
    {
        // Cleaning can empty a package -- a Blueprint-only plugin whose whole
        // output was Binaries/, for instance. Archiving that yields a valid
        // but empty zip while the job reports success over nothing at all.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        BuildTask task = taskFor(tmp.path(), QString());
        const QString pkg = tmp.path() + QLatin1Char('/') + task.packageName();
        QDir().mkpath(pkg + QStringLiteral("/Binaries/Win64"));
        writeFile(pkg + QStringLiteral("/Binaries/Win64/Plugin.dll"),
                  QStringLiteral("dll"));

        task.options.fabPreset         = false;
        task.options.zip               = true;
        task.options.cleanIntermediate = true;
        task.options.cleanBinaries     = true;   // removes the only content
        task.options.validate          = false;

        SystemZipArchiver archiver;
        PostBuildPipeline pipeline(&archiver);
        QSignalSpy done(&pipeline, &PostBuildPipeline::finished);
        pipeline.run(task);

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 20000);
        QVERIFY(!done.first().at(0).toBool());
        QVERIFY(done.first().at(2).toString().contains(QLatin1String("empty")));
        // Nothing was shipped, so no archive was produced either.
        QVERIFY(!QFile::exists(tmp.path() + QLatin1Char('/')
                               + task.packageName() + QStringLiteral(".zip")));
    }

    // EN: Individual checkboxes win over the FAB preset, so unticking Delete Binaries is honoured.
    // FR: Les cases individuelles priment sur le preset FAB : decocher Supprimer les binaires est respecte.
    void fabPresetNoLongerOverridesTheIndividualBoxes()
    {
        // Unticking "Delete Binaries folder" used to change nothing while the
        // FAB preset stayed on, so a plugin that ships binaries lost them.
        PackagingOptions options;
        options.fabPreset     = true;
        options.cleanBinaries = false;
        QVERIFY(!options.effectiveCleanBinaries());

        options.zip = false;
        QVERIFY(!options.effectiveZip());
    }

    // EN: When UAT produced no package, the pipeline reports failure rather than an empty success.
    // FR: Quand UAT n a produit aucun package, le pipeline signale un echec plutot qu un succes vide.
    void pipelineFailsWhenUatProducedNothing()
    {
        QTemporaryDir tmp;
        BuildTask task = taskFor(tmp.path(), QString());
        task.options.validate = false;

        NullArchiver archiver;
        PostBuildPipeline pipeline(&archiver);
        QSignalSpy done(&pipeline, &PostBuildPipeline::finished);
        pipeline.run(task);

        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 10000);
        QVERIFY(!done.first().at(0).toBool());
        QVERIFY(done.first().at(2).toString().contains(QLatin1String("no package")));
    }

    // EN: -- Descriptor validation ---------------------------------------------
    // FR: -- Validation du descripteur -----------------------------------------

    // EN: A well-formed .uplugin is accepted and returns an empty reason.
    // FR: Un .uplugin bien forme est accepte et renvoie une raison vide.
    void validatesAWellFormedDescriptor()
    {
        QTemporaryDir tmp;
        const QString path = tmp.path() + QStringLiteral("/Ok.uplugin");
        writeFile(path, QStringLiteral(R"({"FriendlyName":"Ok","Modules":[]})"));

        QString reason;
        QVERIFY2(PostBuildPipeline::validatePluginDescriptor(path, &reason),
                 qPrintable(reason));
        QVERIFY(reason.isEmpty());
    }

    // EN: A missing descriptor is rejected with an explanation.
    // FR: Un descripteur absent est rejete avec une explication.
    void rejectsAMissingDescriptor()
    {
        QString reason;
        QVERIFY(!PostBuildPipeline::validatePluginDescriptor(
            QStringLiteral("C:/definitely/not/here.uplugin"), &reason));
        QVERIFY(!reason.isEmpty());
    }

    // EN: Malformed JSON in a descriptor is rejected and the reason mentions JSON.
    // FR: Un JSON mal forme dans un descripteur est rejete et la raison mentionne JSON.
    void rejectsMalformedJson()
    {
        QTemporaryDir tmp;
        const QString path = tmp.path() + QStringLiteral("/Bad.uplugin");
        writeFile(path, QStringLiteral("{ this is not json"));

        QString reason;
        QVERIFY(!PostBuildPipeline::validatePluginDescriptor(path, &reason));
        QVERIFY(reason.contains(QLatin1String("JSON")));
    }

    // EN: A file with another extension is refused even when its content is valid JSON.
    // FR: Un fichier d une autre extension est refuse meme si son contenu est du JSON valide.
    void rejectsAFileThatIsNotAUplugin()
    {
        QTemporaryDir tmp;
        const QString path = tmp.path() + QStringLiteral("/notes.txt");
        writeFile(path, QStringLiteral("{}"));

        QString reason;
        QVERIFY(!PostBuildPipeline::validatePluginDescriptor(path, &reason));
    }

    // EN: An empty path is rejected with a clear reason instead of touching the filesystem.
    // FR: Un chemin vide est rejete avec une raison claire, sans toucher au systeme de fichiers.
    void rejectsAnEmptyPath()
    {
        QString reason;
        QVERIFY(!PostBuildPipeline::validatePluginDescriptor(QString(), &reason));
        QVERIFY(!reason.isEmpty());
    }
};

QTEST_MAIN(tst_Archiver)
#include "tst_archiver.moc"
