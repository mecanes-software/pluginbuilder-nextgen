// Copyright (C) 2026 Mecanes.

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>

#include "autogen/environment.h"
#include "App/settingsmanager.h"
#include "App/buildqueue.h"
#include "App/logmodel.h"

/**
 * @brief EN: Application entry point: sets up Qt, enforces single-instance, wires the
 *        C++ services and loads the QML scene.
 *        FR: Point d'entrée de l'application : configure Qt, impose l'instance unique,
 *        câble les services C++ et charge la scène QML.
 *
 * EN: Startup order is deliberate:
 *       1. set_qt_environment() before QApplication, because the variables it sets
 *          (QML URL resolution compatibility, Qt Quick Controls config) must be visible
 *          when Qt initialises;
 *       2. organisation/application names, which determine both the QSettings location
 *          and QStandardPaths::AppDataLocation, hence where `jobs.json` and the lock
 *          file live;
 *       3. the QLockFile, before any object can touch the queue;
 *       4. the services in dependency order, then their exposure to QML.
 * FR: L'ordre de démarrage est volontaire :
 *       1. set_qt_environment() avant QApplication, car les variables qu'il pose
 *          (compatibilité de résolution d'URL QML, configuration Qt Quick Controls)
 *          doivent être visibles quand Qt s'initialise ;
 *       2. les noms d'organisation et d'application, qui déterminent à la fois
 *          l'emplacement QSettings et QStandardPaths::AppDataLocation, donc l'endroit où
 *          vivent `jobs.json` et le fichier de verrou ;
 *       3. le QLockFile, avant qu'un objet puisse toucher à la file ;
 *       4. les services dans l'ordre des dépendances, puis leur exposition au QML.
 *
 * @param argc EN: Argument count forwarded to QApplication. / FR: Nombre d'arguments transmis à QApplication.
 * @param argv EN: Argument vector forwarded to QApplication. / FR: Vecteur d'arguments transmis à QApplication.
 * @return EN: The Qt event loop exit code, 0 when another instance is already running,
 *             -1 when the QML scene cannot be created.
 *         FR: Le code de sortie de la boucle d'événements Qt, 0 quand une autre instance
 *             tourne déjà, -1 quand la scène QML ne peut pas être créée.
 */
int main(int argc, char *argv[])
{
    // EN: Must run before QApplication so the environment is read by Qt during init.
    // FR: Doit s'exécuter avant QApplication pour que Qt lise l'environnement à l'init.
    set_qt_environment();
    QApplication app(argc, argv);

    // ── EN: Name the application for QSettings and QStandardPaths ────────────
    // ── FR: Nommer l'application pour QSettings et QStandardPaths ────────────
    // EN: These three values define the registry/INI scope and the data directory; they
    //     must stay stable across releases or users lose their queue and preferences.
    // FR: Ces trois valeurs définissent la portée registre/INI et le dossier de données ;
    //     elles doivent rester stables entre versions, sinon les utilisateurs perdent leur
    //     file et leurs préférences.
    app.setOrganizationName("Mecanes");
    app.setApplicationName ("PluginBuilderNextGen");
    app.setApplicationVersion("0.2.1");

    // ── EN: Single-instance lock: prevents two processes from overwriting jobs.json ───
    // ── FR: Verrou mono-instance : évite que deux processus écrasent jobs.json ───
    // EN: Two instances would both load the queue at startup and each would overwrite
    //     jobs.json on its next save, silently discarding the other's jobs.
    // FR: Deux instances chargeraient chacune la file au démarrage puis écraseraient
    //     jobs.json à leur sauvegarde suivante, perdant silencieusement les jobs de l'autre.
    const QString dataDir =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    // EN: The lock lives in the data directory, which QLockFile requires to exist.
    // FR: Le verrou vit dans le dossier de données, que QLockFile exige existant.
    QDir{}.mkpath(dataDir);

    QLockFile instanceLock(dataDir + QStringLiteral("/application.lock"));
    instanceLock.setStaleLockTime(30000); // EN: a dead process's lock expires. / FR: un lock d'un processus mort expire
    // EN: setStaleLockTime() makes a lock left by a crashed process expire after 30 s;
    //     tryLock(100) waits 100 ms, which is enough for a normal start and keeps the
    //     launch feeling instant when the app is already running.
    // FR: setStaleLockTime() fait expirer après 30 s un verrou laissé par un processus
    //     planté ; tryLock(100) attend 100 ms, assez pour un démarrage normal tout en
    //     gardant un lancement instantané quand l'application tourne déjà.
    if (!instanceLock.tryLock(100)) {
        QMessageBox::information(
            nullptr,
            QObject::tr("Plugin Builder Next Gen"),
            QObject::tr("The application is already running."));
        return 0;
    }

    // ── EN: Create the C++ objects in dependency order ───────────────────────
    // ── FR: Créer les objets C++ dans l'ordre des dépendances ────────────────
    // EN: 1. SettingsManager: no dependency.
    // FR: 1. SettingsManager : pas de dépendance
    auto *settings = new SettingsManager(&app);

    // EN: 2. LogModel: independent, fed by BuildQueue.
    // FR: 2. LogModel : indépendant, alimenté par BuildQueue
    auto *logModel = new LogModel(&app);

    // EN: 3. BuildQueue: depends on SettingsManager and LogModel.
    //     Creates internally: BuildJobModel, JobStorage, BuildRunner.
    // FR: 3. BuildQueue : dépend de SettingsManager et LogModel
    //     Crée en interne : BuildJobModel, JobStorage, BuildRunner
    auto *queue = new BuildQueue(settings, logModel, &app);

    // EN: Queue-level errors are not fatal for the UI (a bad job is reported in the log),
    //     so they are only traced to the console for diagnostics.
    // FR: Les erreurs de file ne sont pas fatales pour l'UI (un job en échec est rapporté
    //     dans le log), elles sont donc seulement tracées en console pour le diagnostic.
    QObject::connect(queue, &BuildQueue::errorOccurred, &app,
                     [](const QString &message) {
        qWarning("BuildQueue: %s", qUtf8Printable(message));
    });

    // ── EN: Expose the objects to QML ─────────────────────────────────────────
    // ── FR: Exposer les objets au QML ─────────────────────────────────────────
    // EN: Context properties instead of registered types: the QML side uses a single
    //     instance of each service, so there is nothing to instantiate per component.
    // FR: Propriétés de contexte plutôt que types enregistrés : le QML n'utilise qu'une
    //     instance de chaque service, il n'y a donc rien à instancier par composant.
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("buildQueue",      queue);
    engine.rootContext()->setContextProperty("logModel",        logModel);
    engine.rootContext()->setContextProperty("settingsManager", settings);

    // EN: mainQmlFile comes from the generated environment.h and points into the QML
    //     module resources ("qrc:/qt/qml/.../App.qml").
    // FR: mainQmlFile vient de l'environment.h généré et pointe dans les ressources du
    //     module QML ("qrc:/qt/qml/.../App.qml").
    const QUrl url(mainQmlFile);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated, &app,
        [url](QObject *obj, const QUrl &objUrl) {
            // EN: A failed root object creation is otherwise silent: abort with -1 so a
            //     broken QML file is visible in CI and packaging tests.
            // FR: Un échec de création de l'objet racine est sinon silencieux : on sort
            //     avec -1 pour qu'un fichier QML cassé soit visible en CI et en test de
            //     packaging.
            if (!obj && url == objUrl)
                QCoreApplication::exit(-1);
        }, Qt::QueuedConnection);

    // EN: Two import roots: the deployed qml/ folder next to the binary (development and
    //     installed layouts) and the compiled-in ":/" resources (single-file builds).
    // FR: Deux racines d'import : le dossier qml/ déployé à côté du binaire (développement
    //     et installation) et les ressources compilées ":/" (builds monofichier).
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml");
    engine.addImportPath(":/");
    engine.load(url);

    // EN: With a queued objectCreated handler, the root object may not exist yet; an
    //     empty object list means Qt could not even start the scene, so fail fast.
    // FR: Avec un gestionnaire objectCreated en queued, l'objet racine peut ne pas encore
    //     exister ; une liste d'objets vide signifie que Qt n'a même pas pu démarrer la
    //     scène, on échoue donc immédiatement.
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
