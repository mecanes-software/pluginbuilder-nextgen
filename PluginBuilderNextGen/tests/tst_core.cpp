// EN: Unit-test suite for the C++ core of PluginBuilderNextGen. It exercises
// EN: BuildJob, BuildRunner, BuildQueue, JobStorage, LogModel and ZipHelper
// EN: without ever launching Unreal Engine (fake .bat scripts stand in for UBT).
// FR: Suite de tests unitaires du cœur C++ de PluginBuilderNextGen. Elle couvre
// FR: BuildJob, BuildRunner, BuildQueue, JobStorage, LogModel et ZipHelper sans
// FR: jamais lancer Unreal Engine (des scripts .bat factices remplacent UBT).

// EN: QtTest provides the QCOMPARE/QVERIFY macros, QSignalSpy lives in QtTest too,
// EN: and QTEST_GUILESS_MAIN at the bottom runs the slots without a GUI event loop.
// FR: QtTest fournit les macros QCOMPARE/QVERIFY (QSignalSpy vient aussi de QtTest)
// FR: et QTEST_GUILESS_MAIN en bas du fichier exécute les slots sans boucle GUI.
#include <QtTest>

// EN: Local filesystem helpers: the tests build throw-away plugin trees and read
// EN: back the JSON/ZIP artefacts they produce.
// FR: Aides système de fichiers : les tests créent des arborescences de plugins
// FR: jetables et relisent les artefacts JSON/ZIP produits.
#include <QDir>
#include <QFile>
#include <QFileInfo>
// EN: JSON types are used both to feed BuildJob::fromJson and to tamper with the
// EN: generated payload (invalid status, empty id) so sanitising can be checked.
// FR: Les types JSON servent à alimenter BuildJob::fromJson et à falsifier la
// FR: charge générée (statut invalide, id vide) pour vérifier l'assainissement.
#include <QJsonDocument>
#include <QJsonObject>
// EN: QSignalSpy records emitted signals (count + arguments) and wait() blocks
// EN: until an asynchronous operation completes, replacing sleeps/polling loops.
// FR: QSignalSpy enregistre les signaux émis (nombre + arguments) et wait() attend
// FR: la fin d'une opération asynchrone, évitant les temporisations/polling.
#include <QSignalSpy>
// EN: Test mode redirects QSettings and AppDataLocation to a sandbox, so the
// EN: developer's real jobs.json / preferences are never read or overwritten.
// FR: Le mode test redirige QSettings et AppDataLocation vers un bac à sable :
// FR: le jobs.json et les préférences réels du développeur ne sont pas touchés.
#include <QStandardPaths>
// EN: Per-test temporary directory, deleted automatically when it goes out of scope.
// FR: Dossier temporaire par test, supprimé automatiquement à sa destruction.
#include <QTemporaryDir>

// EN: std::unique_ptr gives clear ownership of the BuildJob* returned by fromJson.
// FR: std::unique_ptr clarifie la propriété du BuildJob* retourné par fromJson.
#include <memory>

// EN: Classes under test. The test target adds ${CMAKE_SOURCE_DIR} to its include
// EN: path (see tests/CMakeLists.txt), hence the "App/..." prefix.
// FR: Classes testées. La cible de test ajoute ${CMAKE_SOURCE_DIR} à son chemin
// FR: d'inclusion (voir tests/CMakeLists.txt), d'où le préfixe "App/...".
#include "App/buildjob.h"
#include "App/buildjobmodel.h"
#include "App/buildqueue.h"
#include "App/buildrunner.h"
#include "App/jobstorage.h"
#include "App/logmodel.h"
#include "App/settingsmanager.h"
#include "App/ziphelper.h"

// EN: Test fixture: every private slot whose name starts with "test" would be a
// EN: test, but here each slot already has a descriptive name and is discovered
// EN: by QTest through the meta-object generated from Q_OBJECT.
// FR: Fixture de test : chaque slot privé préfixé "test" serait un test, mais ici
// FR: chaque slot porte déjà un nom explicite et est découvert par QTest via le
// FR: méta-objet généré grâce à Q_OBJECT.
class CoreTests : public QObject
{
    Q_OBJECT

private slots:
    // EN: initTestCase runs once before all tests. It isolates persistence:
    // EN: test mode + dedicated org/app names mean QSettings and jobs.json are
    // EN: written under a separate test prefix instead of the real application data.
    // FR: initTestCase s'exécute une fois avant tous les tests. Il isole la
    // FR: persistance : mode test + noms d'organisation/application dédiés font
    // FR: écrire QSettings et jobs.json sous un préfixe de test, pas dans les
    // FR: données réelles de l'application.
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("MecanesTest");
        QCoreApplication::setApplicationName("PluginBuilderNextGenTest");
    }

    // EN: Verifies that BuildJob sanitises its inputs and that a JSON round-trip
    // EN: preserves every field. Also checks defensive deserialisation: unknown
    // EN: statuses fall back to "queued" and an empty id is regenerated (a job
    // EN: loaded from disk must always be addressable by a unique UUID).
    // FR: Vérifie que BuildJob assainit ses entrées et qu'un aller-retour JSON
    // FR: conserve tous les champs. Contrôle aussi la désérialisation défensive :
    // FR: un statut inconnu retombe sur "queued" et un id vide est régénéré (un
    // FR: job relu depuis le disque doit toujours avoir un UUID unique).
    void buildJobRoundTrip()
    {
        // EN: Deliberately messy input: spare spaces, duplicates, an empty entry,
        // EN: an out-of-range progress and an unknown status.
        // FR: Entrées volontairement sales : espaces superflus, doublons, entrée
        // FR: vide, progression hors bornes et statut inconnu.
        BuildJob job;
        job.setName("  EOSAuth  ");
        job.setVersion(" 1.2.3 ");
        job.setUeVersions({"5.3", "5.3", "", "5.4"});
        job.setPlatforms({"Win64", "Linux", "Win64"});
        job.setProgress(150);
        job.setStatus("nonsense");

        QCOMPARE(job.name(), QStringLiteral("EOSAuth"));
        QCOMPARE(job.progress(), 100);
        QCOMPARE(job.status(), QString(JobStatus::Queued));
        // EN: Trimming happens in the setters; lists are de-duplicated and empty
        // EN: entries dropped, so 3 UE versions become 2 and 3 platforms become 2.
        // FR: Le trimming est fait par les setters ; les listes sont dédupliquées
        // FR: et les entrées vides retirées : 3 versions UE deviennent 2 et
        // FR: 3 plateformes deviennent 2.
        QCOMPARE(job.ueVersions().size(), 2);
        QCOMPARE(job.platforms().size(), 2);

        // EN: toJson/fromJson is the persistence contract used by jobs.json:
        // EN: every user-visible field must survive the round-trip unchanged.
        // FR: toJson/fromJson est le contrat de persistance de jobs.json :
        // FR: chaque champ visible doit survivre à l'aller-retour sans altération.
        const QJsonObject json = job.toJson();
        std::unique_ptr<BuildJob> copy(BuildJob::fromJson(json));
        QCOMPARE(copy->name(), job.name());
        QCOMPARE(copy->version(), job.version());
        QCOMPARE(copy->ueVersions(), job.ueVersions());
        QCOMPARE(copy->platforms(), job.platforms());
        QVERIFY(!copy->id().isEmpty());

        // EN: A hand-edited/corrupted jobs.json may contain an unknown status.
        // EN: fromJson must not propagate it to the UI; it resets to "queued".
        // FR: Un jobs.json édité à la main ou corrompu peut contenir un statut
        // FR: inconnu. fromJson ne doit pas le propager à l'UI : retour à "queued".
        QJsonObject invalidStatus = json;
        invalidStatus["status"] = "hacked";
        std::unique_ptr<BuildJob> sanitized(BuildJob::fromJson(invalidStatus));
        QCOMPARE(sanitized->status(), QString(JobStatus::Queued));

        // EN: Same guard for the id: an empty UUID is replaced by a fresh one so
        // EN: BuildJobModel lookups (jobById) keep working after loading.
        // FR: Même garde pour l'id : un UUID vide est remplacé par un nouveau pour
        // FR: que les recherches de BuildJobModel (jobById) fonctionnent au chargement.
        QJsonObject emptyId = json;
        emptyId["id"] = "";
        std::unique_ptr<BuildJob> regenerated(BuildJob::fromJson(emptyId));
        QVERIFY(!regenerated->id().isEmpty());
    }

    // EN: optFAB is a preset flag: enabling it implies ZIP creation and both
    // EN: clean-ups, because a "FAB" package is only meaningful when fully
    // EN: archived and stripped of Intermediate/Binaries folders. The test also
    // EN: checks that legacy JSON (FAB=true but options=false) is normalised on
    // EN: load, so old saved queues behave like freshly created ones.
    // FR: optFAB est un flag de preset : l'activer implique la création du ZIP et
    // FR: les deux nettoyages, car un paquet "FAB" n'a de sens qu'archivé et
    // FR: débarrassé des dossiers Intermediate/Binaries. Le test vérifie aussi que
    // FR: le JSON hérité (FAB=true mais options=false) est normalisé au chargement,
    // FR: pour que les anciennes queues se comportent comme les nouvelles.
    void fabPresetEnablesPackagingOptions()
    {
        // EN: Start from every dependent option disabled to prove FAB alone
        // EN: turns them back on.
        // FR: On part de toutes les options dépendantes désactivées pour prouver
        // FR: que FAB seul les réactive.
        BuildJob job;
        job.setOptZIP(false);
        job.setOptCleanInter(false);
        job.setOptCleanBin(false);
        job.setOptFAB(true);

        QVERIFY(job.optFAB());
        QVERIFY(job.optZIP());
        QVERIFY(job.optCleanInter());
        QVERIFY(job.optCleanBin());

        // EN: An old JSON with FAB=true but options=false must be normalised.
        // FR: Un ancien JSON avec FAB=true mais options false doit être normalisé.
        QJsonObject obj = job.toJson();
        obj["optZIP"] = false;
        obj["optCleanInter"] = false;
        obj["optCleanBin"] = false;
        std::unique_ptr<BuildJob> copy(BuildJob::fromJson(obj));
        QVERIFY(copy->optZIP());
        QVERIFY(copy->optCleanInter());
        QVERIFY(copy->optCleanBin());
    }

    // EN: Security/robustness test for the values injected into the UBT command
    // EN: line. Platforms and UE versions are restricted to a safe whitelist so a
    // EN: malicious or mistyped value ("Win64&calc", "Win64|x") cannot chain a
    // EN: second shell command. It also asserts the generated argument vector:
    // EN: exact count, structured switches, a per-task package folder name, and
    // EN: no embedded quotes (QProcess passes argv directly, no shell escaping).
    // FR: Test de sécurité/robustesse des valeurs injectées dans la ligne de
    // FR: commande UBT. Plateformes et versions UE sont limitées à une liste
    // FR: blanche sûre, pour qu'une valeur malveillante ou erronée ("Win64&calc",
    // FR: "Win64|x") ne puisse pas enchaîner une seconde commande shell. Vérifie
    // FR: aussi le vecteur d'arguments : nombre exact, commutateurs structurés,
    // FR: nom de dossier de sortie par tâche, et absence de guillemets (QProcess
    // FR: passe argv directement, sans échappement shell).
    void buildRunnerValidation()
    {
        QVERIFY(BuildRunner::isSafePlatform("Win64"));
        QVERIFY(BuildRunner::isSafePlatform("Android"));
        // EN: Metacharacters used for command injection must be rejected.
        // FR: Les métacaractères utilisés pour l'injection de commandes sont rejetés.
        QVERIFY(!BuildRunner::isSafePlatform("Win64&calc"));
        QVERIFY(!BuildRunner::isSafePlatform("Win64|x"));
        QVERIFY(!BuildRunner::isSafePlatform(""));

        QVERIFY(BuildRunner::isSafeVersion("5.3"));
        QVERIFY(BuildRunner::isSafeVersion("5.10"));
        QVERIFY(!BuildRunner::isSafeVersion("5.3&calc"));
        // EN: A bare major version is not a valid UE version in this tool.
        // FR: Une version majeure seule n'est pas une version UE valide ici.
        QVERIFY(!BuildRunner::isSafeVersion("5"));

        // EN: Sample task whose paths contain spaces: it exercises argument
        // EN: construction without relying on shell quoting.
        // FR: Tâche d'exemple dont les chemins contiennent des espaces : elle
        // FR: exerce la construction des arguments sans quoting shell.
        BuildRunner::BuildTask task;
        task.jobId = "12345678-aaaa";
        task.pluginPath = "C:/My Plugins/EOSAuth.uplugin";
        task.distPath = "C:/Build Output";
        task.ueVersion = "5.3";
        task.platform = "Win64";
        task.buildProfile = "Production";

        const QStringList args = BuildRunner::buildUBTArgs(task);
        // EN: 5 arguments = "BuildPlugin" + Plugin, Package, TargetPlatforms,
        // EN: Configuration. The "Production" profile maps to -Configuration=Shipping.
        // FR: 5 arguments = "BuildPlugin" + Plugin, Package, TargetPlatforms,
        // FR: Configuration. Le profil "Production" donne -Configuration=Shipping.
        QCOMPARE(args.size(), 5);
        QVERIFY(!args.join(' ').contains('"'));
        QVERIFY(args.at(1).startsWith("-Plugin="));
        // EN: The package directory is named <Plugin>_<UE>_<Platform>_<jobId prefix>
        // EN: so parallel targets never write into the same folder.
        // FR: Le dossier de sortie est nommé <Plugin>_<UE>_<Plateforme>_<préfixe jobId>
        // FR: pour que des cibles parallèles n'écrivent jamais dans le même dossier.
        QVERIFY(args.at(2).contains("EOSAuth_5.3_Win64_"));
        QCOMPARE(args.at(3), QStringLiteral("-TargetPlatforms=Win64"));
        QCOMPARE(args.at(4), QStringLiteral("-Configuration=Shipping"));

        // EN: validateTask additionally checks the filesystem: the .uplugin must
        // EN: exist and the destination must be usable. A real temporary tree is
        // EN: created so the "happy path" is validated against real files.
        // FR: validateTask vérifie en plus le système de fichiers : le .uplugin
        // FR: doit exister et la destination doit être utilisable. Une vraie
        // FR: arborescence temporaire est créée pour valider le cas nominal.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString pluginPath = dir.filePath("Test.uplugin");
        QFile plugin(pluginPath);
        QVERIFY(plugin.open(QIODevice::WriteOnly));
        plugin.write("{\"FileVersion\":3}");
        plugin.close();

        task.pluginPath = pluginPath;
        task.distPath = dir.path();
        QString error;
        QVERIFY2(BuildRunner::validateTask(task, &error), qPrintable(error));

        // EN: Even with valid paths, an unsafe platform invalidates the whole task.
        // FR: Même avec des chemins valides, une plateforme non sûre invalide la tâche.
        task.platform = "Win64&calc";
        QVERIFY(!BuildRunner::validateTask(task, &error));
    }

    // EN: Persistence round-trip: save a model, save it a second time, reload it
    // EN: into a fresh model. The second save must produce jobs.json.bak (the
    // EN: previous generation), which is the safety net for a truncated write.
    // FR: Aller-retour de persistance : sauvegarde d'un modèle, seconde sauvegarde,
    // FR: puis rechargement dans un modèle neuf. La seconde sauvegarde doit créer
    // FR: jobs.json.bak (la génération précédente), filet de sécurité en cas
    // FR: d'écriture tronquée.
    void jobStorageRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("jobs.json");

        BuildJobModel model;
        auto *job = new BuildJob;
        job->setName("EOSAuth");
        job->setPluginPath(dir.filePath("EOSAuth.uplugin"));
        job->setDistPath(dir.path());
        job->setUeVersions({"5.3"});
        job->setPlatforms({"Win64"});
        model.addJob(job);

        // EN: Saving twice exercises the backup rotation: the first file becomes
        // EN: jobs.json.bak, the second becomes jobs.json.
        // FR: Sauvegarder deux fois exerce la rotation de sauvegarde : le premier
        // FR: fichier devient jobs.json.bak, le second devient jobs.json.
        JobStorage storage(path);
        QVERIFY(storage.save(&model));
        QVERIFY(storage.save(&model));
        QVERIFY(QFile::exists(path));
        QVERIFY(QFile::exists(path + ".bak")); // EN: Backup of the previous version. FR: Sauvegarde de la version précédente.

        // EN: A distinct JobStorage instance simulates an application restart.
        // FR: Une instance JobStorage distincte simule un redémarrage de l'application.
        BuildJobModel loaded;
        JobStorage reader(path);
        QVERIFY(reader.load(&loaded));
        QCOMPARE(loaded.rowCount(), 1);
        QCOMPARE(loaded.jobAt(0)->name(), QStringLiteral("EOSAuth"));
    }

    // EN: Failure-path test: loading a corrupt jobs.json must fail WITHOUT wiping
    // EN: the in-memory model (otherwise the user would lose the visible queue),
    // EN: and the bad file must be quarantined as jobs.json.corrupt-* for later
    // EN: diagnosis instead of being overwritten silently.
    // FR: Test du chemin d'échec : charger un jobs.json corrompu doit échouer SANS
    // FR: vider le modèle en mémoire (sinon l'utilisateur perdrait la queue
    // FR: affichée), et le fichier fautif doit être mis en quarantaine sous
    // FR: jobs.json.corrupt-* pour diagnostic au lieu d'être écrasé en silence.
    void jobStorageKeepsQueueOnCorruptFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("jobs.json");

        // EN: Deliberately malformed JSON (not even a JSON object).
        // FR: JSON volontairement malformé (même pas un objet JSON).
        QFile corrupt(path);
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        corrupt.write("{ this is not json");
        corrupt.close();

        BuildJobModel model;
        auto *job = new BuildJob;
        job->setName("KeepMe");
        model.addJob(job);

        JobStorage storage(path);
        QVERIFY(!storage.load(&model));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.jobAt(0)->name(), QStringLiteral("KeepMe"));

        // EN: Exactly one quarantine copy must exist, proving the corrupt file was
        // EN: moved aside rather than deleted or reused.
        // FR: Une seule copie en quarantaine doit exister, ce qui prouve que le
        // FR: fichier corrompu a été déplacé, pas supprimé ni réutilisé.
        const QStringList quarantined =
            QDir(dir.path()).entryList({"jobs.json.corrupt-*"}, QDir::Files);
        QCOMPARE(quarantined.size(), 1);
    }

    // EN: Import path test: importing a bad file (here a truncated "{") must be
    // EN: rejected atomically. The destination model keeps its existing job, so a
    // EN: failed Import action never destroys the current queue.
    // FR: Test du chemin d'import : importer un fichier invalide (ici un "{" tronqué)
    // FR: doit être rejeté de façon atomique. Le modèle cible conserve son job
    // FR: existant : un import raté ne détruit jamais la queue courante.
    void jobStorageRejectsInvalidImport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString badPath = dir.filePath("bad.json");

        QFile bad(badPath);
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("{");
        bad.close();

        BuildJobModel model;
        auto *job = new BuildJob;
        job->setName("KeepMe");
        model.addJob(job);

        JobStorage storage(dir.filePath("jobs.json"));
        QVERIFY(!storage.importFromFile(&model, badPath));
        QCOMPARE(model.rowCount(), 1);
    }

    // EN: LogModel behaviour: rows are filtered by job id (the UI shows only the
    // EN: selected job's output) while all entries stay in memory; clearing the
    // EN: filter restores the full view. maxEntries acts as a FIFO memory cap, and
    // EN: clearForJob removes one job's lines only. The cap is clamped to at least
    // EN: 1 so a 0 value can never make the model unusable (and divide/loop bugs).
    // FR: Comportement de LogModel : les lignes sont filtrées par jobId (l'UI
    // FR: n'affiche que la sortie du job sélectionné) mais toutes restent en
    // FR: mémoire ; effacer le filtre restaure la vue complète. maxEntries joue le
    // FR: rôle de plafond FIFO, et clearForJob ne retire que les lignes d'un job.
    // FR: Le plafond est borné à 1 minimum pour qu'une valeur 0 ne rende jamais le
    // FR: modèle inutilisable (et n'introduise de bug de boucle/division).
    void logModelFilteringAndTrimming()
    {
        LogModel log;
        // EN: Two entries from two different jobs, ids "a" and "b".
        // FR: Deux entrées issues de deux jobs différents, ids "a" et "b".
        log.appendLine("a", "INFO", "one");
        log.appendLine("b", "INFO", "two");
        QCOMPARE(log.rowCount(), 2);

        log.setFilter("a");
        QCOMPARE(log.rowCount(), 1);

        // EN: An entry from another job is stored but hidden by the active filter.
        // FR: Une entrée d'un autre job est stockée mais masquée par le filtre actif.
        log.appendLine("b", "INFO", "three");
        QCOMPARE(log.rowCount(), 1);

        log.appendLine("a", "INFO", "four");
        QCOMPARE(log.rowCount(), 2);

        // EN: Back to the unfiltered view: all 4 entries become visible again.
        // FR: Retour à la vue non filtrée : les 4 entrées redeviennent visibles.
        log.clearFilter();
        QCOMPARE(log.rowCount(), 4);

        // EN: Cap the model at 2 entries: the two oldest are dropped (FIFO).
        // FR: Plafond à 2 entrées : les deux plus anciennes sont supprimées (FIFO).
        log.setMaxEntries(2);
        QCOMPARE(log.rowCount(), 2);

        log.clearForJob("a");
        QCOMPARE(log.rowCount(), 1);

        // EN: 0 is clamped to 1, so one entry is kept after appending.
        // FR: 0 est borné à 1 : une entrée est conservée après l'ajout.
        log.setMaxEntries(0); // EN: Clamped to 1. FR: Borné à 1.
        log.appendLine("a", "INFO", "x");
        QCOMPARE(log.rowCount(), 1);
    }

    // EN: Model-level test: role names/values are readable (NameRole) and setData
    // EN: clamps progress to 0..100 instead of storing an out-of-range value that
    // EN: would overflow the QML progress bar. Removal is done by UUID, the same
    // EN: key the UI uses.
    // FR: Test au niveau modèle : les rôles sont lisibles (NameRole) et setData
    // FR: borne la progression à 0..100 au lieu de stocker une valeur hors limites
    // FR: qui déborderait la barre de progression QML. La suppression se fait par
    // FR: UUID, la même clé que celle utilisée par l'UI.
    void buildJobModelClampsProgress()
    {
        BuildJobModel model;
        auto *job = new BuildJob;
        job->setName("X");
        model.addJob(job);

        QCOMPARE(model.rowCount(), 1);
        const QModelIndex index = model.index(0);
        QCOMPARE(model.data(index, BuildJobModel::NameRole).toString(),
                 QStringLiteral("X"));

        QVERIFY(model.setData(index, 150, BuildJobModel::ProgressRole));
        QCOMPARE(model.data(index, BuildJobModel::ProgressRole).toInt(), 100);

        const QString id = job->id();
        model.removeJob(id);
        QCOMPARE(model.rowCount(), 0);
    }

    // EN: Contract test with the QML settings screen: the supported UE range is
    // EN: 5.1..5.8 (8 entries). If a version is added/removed in SettingsManager,
    // EN: this test forces the QML chips and the deployment docs to be updated too.
    // FR: Test de contrat avec l'écran de réglages QML : la plage UE supportée va
    // FR: de 5.1 à 5.8 (8 entrées). Si une version est ajoutée/retirée dans
    // FR: SettingsManager, ce test force à mettre à jour les chips QML et la doc.
    void settingsExposeSupportedVersions()
    {
        SettingsManager settings;
        const QStringList versions = settings.supportedUeVersions();
        QVERIFY(versions.contains("5.3"));
        QVERIFY(versions.contains("5.8"));
        QCOMPARE(versions.size(), 8);
    }

    // EN: End-to-end runner test against a fake UBT. A temporary .bat prints a
    // EN: typical progress line and "Build successful", then exits 0. The runner's
    // EN: settings point version 5.3 at that script. QSignalSpy waits (15 s max)
    // EN: for taskFinished and checks exactly one taskStarted/one taskFinished,
    // EN: with success == true (second signal argument).
    // FR: Test de bout en bout du runner face à un faux UBT. Un .bat temporaire
    // FR: affiche une ligne de progression typique puis "Build successful" et sort
    // FR: avec le code 0. Les réglages du runner pointent la version 5.3 vers ce
    // FR: script. QSignalSpy attend (15 s max) taskFinished et vérifie exactement
    // FR: un taskStarted et un taskFinished, avec success == true (2e argument).
    void buildRunnerRunsFakeUbt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // EN: Minimal valid .uplugin so validateTask accepts the job (it only
        // EN: checks existence, not the content).
        // FR: .uplugin minimal valide pour que validateTask accepte le job (elle
        // FR: vérifie seulement l'existence, pas le contenu).
        const QString pluginPath = dir.filePath("Test.uplugin");
        QFile plugin(pluginPath);
        QVERIFY(plugin.open(QIODevice::WriteOnly));
        plugin.write("{\"FileVersion\":3}");
        plugin.close();

        // EN: Fake RunUBT.bat: CRLF line endings because it runs through cmd.exe;
        // EN: it prints a "[1/2]" progress line, a success line and exits 0.
        // FR: Faux RunUBT.bat : fins de ligne CRLF car il s'exécute via cmd.exe ;
        // FR: il affiche une progression "[1/2]", une ligne de succès et sort en 0.
        const QString batPath = dir.filePath("RunUBT.bat");
        QFile bat(batPath);
        QVERIFY(bat.open(QIODevice::WriteOnly));
        bat.write("@echo off\r\n"
                  "echo [1/2] Compiling\r\n"
                  "echo Build successful\r\n"
                  "exit /b 0\r\n");
        bat.close();

        // EN: Redirect only the UE 5.3 UBT path; other versions stay unconfigured.
        // FR: Seul le chemin UBT de UE 5.3 est renseigné ; les autres restent vides.
        SettingsManager settings;
        settings.setUbtPath53(batPath);

        BuildRunner runner(&settings);
        // EN: Spies installed before enqueue() so no early signal is missed.
        // FR: Espions installés avant enqueue() pour ne rater aucun signal précoce.
        QSignalSpy started(&runner, &BuildRunner::taskStarted);
        QSignalSpy finished(&runner, &BuildRunner::taskFinished);

        // EN: One task = one plugin × one UE version × one platform. Packaging
        // EN: options are disabled so the test focuses on process execution.
        // FR: Une tâche = un plugin × une version UE × une plateforme. Les options
        // FR: de packaging sont désactivées pour concentrer le test sur l'exécution.
        BuildRunner::BuildTask task;
        task.jobId = "job-test";
        task.pluginPath = pluginPath;
        task.distPath = dir.path();
        task.ueVersion = "5.3";
        task.platform = "Win64";
        task.buildProfile = "Debug";
        task.optZIP = false;
        task.optCleanInter = false;
        task.optCleanBin = false;
        task.optValidation = true;

        runner.enqueue(task);
        // EN: wait() spins the event loop until taskFinished arrives; the 15 s
        // EN: bound keeps the suite fast if the fake script never completes.
        // FR: wait() fait tourner la boucle d'événements jusqu'à taskFinished ; la
        // FR: limite de 15 s garde la suite rapide si le script ne se termine pas.
        QVERIFY2(finished.wait(15000), "fake UBT did not finish");
        QCOMPARE(started.size(), 1);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finished.first().at(1).toBool(), true);
    }

    // EN: stderr handling test. The fake UBT writes "error: boom" on stderr but
    // EN: still exits 0. BuildRunner must treat that as a failure (it scans the
    // EN: output, not only the exit code) and must forward stderr lines to the
    // EN: logLine signal so the UI shows the real compiler error.
    // FR: Test de gestion de stderr. Le faux UBT écrit "error: boom" sur stderr
    // FR: mais sort quand même avec le code 0. BuildRunner doit le considérer
    // FR: comme un échec (il analyse la sortie, pas seulement le code de retour)
    // FR: et doit relayer les lignes stderr vers logLine pour que l'UI affiche la
    // FR: vraie erreur de compilation.
    void buildRunnerCapturesStderr()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString pluginPath = dir.filePath("Test.uplugin");
        QFile plugin(pluginPath);
        QVERIFY(plugin.open(QIODevice::WriteOnly));
        plugin.write("{\"FileVersion\":3}");
        plugin.close();

        // EN: "1>&2" redirects the echo to stderr; "exit /b 0" keeps a zero exit
        // EN: code so only output-based error detection can mark the task failed.
        // FR: "1>&2" redirige l'echo vers stderr ; "exit /b 0" garde un code de
        // FR: retour nul, donc seule la détection d'erreur dans la sortie peut
        // FR: marquer la tâche comme échouée.
        const QString batPath = dir.filePath("RunUBT.bat");
        QFile bat(batPath);
        QVERIFY(bat.open(QIODevice::WriteOnly));
        bat.write("@echo off\r\n"
                  "echo error: boom 1>&2\r\n"
                  "exit /b 0\r\n");
        bat.close();

        SettingsManager settings;
        settings.setUbtPath53(batPath);

        BuildRunner runner(&settings);
        // EN: logLine carries (jobId, level, message); the test scans every
        // EN: recorded message for "boom" to prove stderr is not dropped.
        // FR: logLine transporte (jobId, level, message) ; le test parcourt chaque
        // FR: message enregistré à la recherche de "boom" pour prouver que stderr
        // FR: n'est pas perdu.
        QSignalSpy logs(&runner, &BuildRunner::logLine);
        QSignalSpy finished(&runner, &BuildRunner::taskFinished);

        BuildRunner::BuildTask task;
        task.jobId = "job-stderr";
        task.pluginPath = pluginPath;
        task.distPath = dir.path();
        task.ueVersion = "5.3";
        task.platform = "Win64";
        task.buildProfile = "Debug";
        task.optZIP = false;
        task.optCleanInter = false;
        task.optCleanBin = false;
        task.optValidation = true;

        runner.enqueue(task);
        QVERIFY2(finished.wait(15000), "fake UBT did not finish");
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finished.first().at(1).toBool(), false);

        bool sawStderr = false;
        for (const QList<QVariant> &args : logs) {
            if (args.at(2).toString().contains("boom"))
                sawStderr = true;
        }
        QVERIFY2(sawStderr, "stderr output was not captured");
    }

    // EN: Multi-target orchestration test, the closest thing to a real job:
    // EN: one job with two UE versions (5.3 and 5.4) expands into two BuildTasks.
    // EN: The fake UBT sleeps ~1 s ("ping -n 2") so the test can observe the
    // EN: intermediate state: after the first task, the job must still be
    // EN: "building" and buildFinished must NOT fire (a job is done only when all
    // EN: its tasks completed). At the end: status "done", progress 100, and one
    // EN: real ZIP per target, each starting with the "PK" magic bytes.
    // FR: Test d'orchestration multi-cibles, au plus près d'un job réel : un job
    // FR: avec deux versions UE (5.3 et 5.4) se développe en deux BuildTasks. Le
    // FR: faux UBT dort ~1 s ("ping -n 2") pour observer l'état intermédiaire :
    // FR: après la première tâche, le job doit rester "building" et buildFinished
    // FR: ne doit PAS être émis (un job n'est fini que si toutes ses tâches le
    // FR: sont). À la fin : statut "done", progression 100, et un vrai ZIP par
    // FR: cible, chacun commençant par les octets magiques "PK".
    void buildQueueCompletesAllTasks()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString pluginPath = dir.filePath("Queued.uplugin");
        QFile plugin(pluginPath);
        QVERIFY(plugin.open(QIODevice::WriteOnly));
        plugin.write("{\"FileVersion\":3}");
        plugin.close();

        // EN: ping is used as a portable ~1 s delay: one ping to localhost takes
        // EN: about a second on Windows, which creates the observable window
        // EN: between the two tasks without extra tooling.
        // FR: ping sert de délai portable d'environ 1 s : un ping vers localhost
        // FR: prend ~1 s sous Windows, ce qui crée la fenêtre observable entre
        // FR: les deux tâches sans outillage supplémentaire.
        const QString batPath = dir.filePath("RunUBT.bat");
        QFile bat(batPath);
        QVERIFY(bat.open(QIODevice::WriteOnly));
        bat.write("@echo off\r\n"
                  "ping 127.0.0.1 -n 2 >nul\r\n"
                  "exit /b 0\r\n");
        bat.close();

        // EN: Avoid loading a leftover queue from test mode.
        // FR: Évite de charger une queue résiduelle du mode test.
        // EN: BuildQueue loads jobs.json in its constructor; deleting the test
        // EN: copy first guarantees the queue starts empty and isolated.
        // FR: BuildQueue charge jobs.json dans son constructeur ; supprimer d'abord
        // FR: la copie de test garantit une queue vide et isolée au démarrage.
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                      + "/jobs.json");

        // EN: Both UE versions point to the same fake UBT, and the destination
        // EN: defaults to the temporary directory.
        // FR: Les deux versions UE pointent vers le même faux UBT, et la
        // FR: destination par défaut est le dossier temporaire.
        SettingsManager settings;
        settings.setUbtPath53(batPath);
        settings.setUbtPath54(batPath);
        settings.setDefaultDistPath(dir.path());

        LogModel log;
        BuildQueue queue(&settings, &log);

        // EN: addJob(name, version, pluginPath, distPath, ueVersions, platforms,
        // EN: buildProfile, priority, optFAB, optZIP, optCleanInter, optCleanBin,
        // EN: optValidation). ZIP enabled, both clean-ups disabled.
        // FR: addJob(nom, version, pluginPath, distPath, ueVersions, platforms,
        // FR: buildProfile, priority, optFAB, optZIP, optCleanInter, optCleanBin,
        // FR: optValidation). ZIP activé, les deux nettoyages désactivés.
        const QString id = queue.addJob(
            "MultiTarget", "1.0", pluginPath, dir.path(),
            {"5.3", "5.4"}, {"Win64"},
            "Debug", "Normal", false, true, false, false, true);
        QVERIFY2(!id.isEmpty(), "job was not created");

        QSignalSpy started(&queue, &BuildQueue::buildStarted);
        QSignalSpy finished(&queue, &BuildQueue::buildFinished);
        queue.startQueue();

        QTest::qWait(1500); // EN: The first of the two tasks has just finished. FR: La première des deux tâches vient de finir.
        // EN: 1.5 s is longer than one fake task but shorter than two, so the
        // EN: first task is finished while the second is still running.
        // FR: 1,5 s dépasse la durée d'une fausse tâche mais reste sous celle des
        // FR: deux : la première est finie pendant que la seconde tourne encore.
        QCOMPARE(started.size(), 1);
        QCOMPARE(finished.size(), 0); // EN: The job must not be marked "done" too early. FR: Le job ne doit pas être "done" trop tôt.

        BuildJob *job = queue.model()->jobById(id);
        QVERIFY(job);
        QCOMPARE(job->status(), QString(JobStatus::Building));

        // EN: Wait for the queue-wide completion signal (all tasks done), then
        // EN: assert the final aggregate state of the job.
        // FR: Attendre le signal de fin global de la queue (toutes tâches finies),
        // FR: puis vérifier l'état agrégé final du job.
        QVERIFY2(finished.wait(15000), "multi-target build did not finish");
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finished.first().at(1).toBool(), true);
        QCOMPARE(job->status(), QString(JobStatus::Done));
        QCOMPARE(job->progress(), 100);

        // EN: One ZIP archive per target (5.3 and 5.4), with distinct folders.
        // FR: Une archive ZIP par cible (5.3 et 5.4), avec des dossiers distincts.
        // EN: Two ".zip" files are expected at the root of distPath, one per UE
        // EN: version (each package folder is suffixed with the version).
        // FR: Deux fichiers ".zip" sont attendus à la racine de distPath, un par
        // FR: version UE (chaque dossier de paquet est suffixé par la version).
        const QStringList archives =
            QDir(dir.path()).entryList({"*.zip"}, QDir::Files);
        QCOMPARE(archives.size(), 2);
        for (const QString &name : archives) {
            QFile archive(dir.filePath(name));
            QVERIFY(archive.open(QIODevice::ReadOnly));
            // EN: "PK" is the ZIP local-file-header magic number: proves the file
            // EN: is a real archive, not an empty placeholder.
            // FR: "PK" est le nombre magique d'en-tête local ZIP : preuve que le
            // FR: fichier est une vraie archive, pas un placeholder vide.
            QCOMPARE(archive.read(2), QByteArray("PK"));
        }
    }

    // EN: ZipHelper unit test: build a small source tree, compress it
    // EN: asynchronously and verify the result. The helper tries zipper.exe,
    // EN: then tar.exe, then Unix zip, so this also smoke-tests the discovery of
    // EN: whichever tool is available on the build machine.
    // FR: Test unitaire de ZipHelper : construit une petite arborescence source,
    // FR: la compresse en asynchrone et vérifie le résultat. L'helper essaie
    // FR: zipper.exe, puis tar.exe, puis zip Unix : ce test valide donc aussi la
    // FR: découverte de l'outil disponible sur la machine de build.
    void zipHelperCreatesArchive()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString source = dir.filePath("package");
        QVERIFY(QDir{}.mkpath(source));

        QFile payload(source + "/artifact.txt");
        QVERIFY(payload.open(QIODevice::WriteOnly));
        payload.write("hello");
        payload.close();

        ZipHelper helper;
        QSignalSpy finished(&helper, &ZipHelper::zipFinished);
        // EN: zipError is spied only to produce a useful failure message below.
        // FR: zipError n'est espionné que pour produire un message d'échec utile.
        QSignalSpy errors(&helper, &ZipHelper::zipError);

        const QString archive = dir.filePath("package.zip");
        helper.zipAsync("job-1", source, archive);

        // EN: 30 s timeout: antivirus scanning or a slow zipper.exe can delay the
        // EN: child process well beyond a normal run on CI machines.
        // FR: Délai de 30 s : un antivirus ou un zipper.exe lent peut retarder le
        // FR: processus bien au-delà d'une exécution normale sur une machine CI.
        QVERIFY2(finished.wait(30000),
                 errors.isEmpty() ? "zip timeout" : qPrintable(errors.first().at(1).toString()));
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finished.first().at(1).toBool(), true);
        // EN: A successful signal is not enough: the archive must exist on disk
        // EN: and be non-empty, which is what the UI/user actually consumes.
        // FR: Un signal de succès ne suffit pas : l'archive doit exister sur le
        // FR: disque et être non vide, c'est ce que l'UI/l'utilisateur consomme.
        QVERIFY(QFileInfo(archive).isFile());
        QVERIFY(QFileInfo(archive).size() > 0);

        QFile check(archive);
        QVERIFY(check.open(QIODevice::ReadOnly));
        QCOMPARE(check.read(2), QByteArray("PK")); // vraie archive ZIP
    }
};

// EN: GUI-less entry point: the suite needs a QCoreApplication but no window
// EN: server, which keeps it runnable in headless CI environments.
// FR: Point d'entrée sans GUI : la suite a besoin d'un QCoreApplication mais pas
// FR: de serveur graphique, ce qui la rend exécutable en CI headless.
QTEST_GUILESS_MAIN(CoreTests)

// EN: Moc output for Q_OBJECT classes declared directly in this .cpp
// EN: (CoreTests); required because no header exists for it.
// FR: Sortie moc des classes Q_OBJECT déclarées directement dans ce .cpp
// FR: (CoreTests) ; nécessaire car aucun en-tête ne leur correspond.
#include "tst_core.moc"
