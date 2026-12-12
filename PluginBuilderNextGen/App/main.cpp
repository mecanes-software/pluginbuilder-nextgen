// Copyright (C) 2026 Mecanes.

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QLocale>
#include <QTranslator>

#include "autogen/environment.h"
#include "App/settingsmanager.h"
#include "App/buildqueue.h"
#include "App/logmodel.h"
#include "App/diagnosticmodel.h"
#include "App/unrealinstallmodel.h"
#include "App/updatechecker.h"

/**
 * @brief EN: Application entry point: environment, translations, C++ objects and QML engine.
 *        FR: Point d'entrée de l'application : environnement, traductions, objets C++ et moteur QML.
 *
 * EN: Objects are created in dependency order and published to QML as context properties, so
 *     App.qml sees buildQueue, logModel, diagnostics, settingsManager, unrealInstalls and
 *     updateChecker without any registration call.
 * FR: Les objets sont créés dans l'ordre des dépendances et publiés au QML en propriétés de
 *     contexte, si bien qu'App.qml voit buildQueue, logModel, diagnostics, settingsManager,
 *     unrealInstalls et updateChecker sans appel d'enregistrement.
 *
 * @param argc EN: Argument count, forwarded to QApplication. / FR: Nombre d'arguments, transmis à QApplication.
 * @param argv EN: Argument vector, forwarded to QApplication. / FR: Vecteur d'arguments, transmis à QApplication.
 * @return EN: The event loop exit code. / FR: Le code de sortie de la boucle d'événements.
 */
int main(int argc, char *argv[])
{
    set_qt_environment();
    QApplication app(argc, argv);

    // ── EN: Name the application for QSettings and QStandardPaths / FR: Nommer l'application pour QSettings et QStandardPaths ──
    app.setOrganizationName("Mecanes");
    app.setApplicationName ("PluginBuilderNextGen");
#ifdef PB_APP_VERSION
    app.setApplicationVersion(QStringLiteral(PB_APP_VERSION));
#endif

    /*
     * EN: Translation. The interface is written in English -- the tool targets the FAB
     *     community -- and French is provided as a translation. The translator is installed
     *     before the QML engine is created so qsTr() calls resolve on the first render.
     * FR: Traduction. L interface est ecrite en anglais -- l outil s adresse a la
     *     communaute FAB -- et le francais est fourni en traduction. Le
     *     traducteur est installe avant la creation du moteur QML pour que les
     *     qsTr() soient resolus des le premier rendu.
     *
     * EN: With no file matching the system language, nothing is installed and English
     *     applies: that is the intended behaviour, not a failure.
     * FR: Sans fichier correspondant a la langue du systeme, rien n est installe
     *     et l anglais s applique : c est le comportement voulu, pas un echec.
     */
    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("PluginBuilderNextGen"),
                        QStringLiteral("_"), QStringLiteral(":/i18n"))) {
        app.installTranslator(&translator);
    }

    // ── EN: Create the C++ objects in dependency order / FR: Créer les objets C++ dans l'ordre des dépendances ──
    // EN: 1. SettingsManager: no dependency.
    // FR: 1. SettingsManager : pas de dépendance
    // (the numbering of the remaining comments follows the historical order below / la
    //  numerotation des commentaires restants suit l ordre historique ci-dessous)
    auto *settings = new SettingsManager(&app);


    // EN: 3. LogModel: independent, fed by BuildQueue.
    // FR: 3. LogModel : indépendant, alimenté par BuildQueue
    auto *logModel = new LogModel(&app);

    // EN: 2. BuildQueue: depends on SettingsManager.
    //     Creates BuildJobModel, JobStorage and the scheduler internally.
    // FR: 2. BuildQueue : dépend de SettingsManager
    //    Crée en interne : BuildJobModel, JobStorage, BuildRunner
    auto *diagnostics = new DiagnosticModel(&app);

    auto *queue    = new BuildQueue(settings, logModel, diagnostics, &app);


    // EN: Connects the runner logs to LogModel.
    //     BuildQueue relays BuildRunner logLine through errorOccurred (temporary).
    //     Eventually: expose a logLine signal directly on BuildQueue.
    // FR: Connecte les logs du runner → LogModel
    // BuildQueue réémet les logLine de BuildRunner via errorOccurred (temporaire)
    // À terme : exposer un signal logLine directement sur BuildQueue

    // EN: unrealInstalls: the dynamic engine list, replacing the five UE 5.1..5.5
    //     rows hard-coded in the Settings dialog.
    // FR: unrealInstalls : la liste dynamique des engines, qui remplace les cinq
    // lignes UE 5.1..5.5 ecrites en dur dans le dialogue de reglages.
    auto *unrealInstalls = new UnrealInstallModel(settings->registry(), &app);

    // EN: updateChecker: the project's only network need. The checkUpdatesOnStartup
    //     setting already existed but was read by nobody.
    // FR: updateChecker : seul besoin reseau du projet. Le reglage
    // checkUpdatesOnStartup existait deja mais n etait lu par personne.
    auto *updateChecker = new UpdateChecker(app.applicationVersion(), &app);
    if (settings->checkUpdatesOnStartup())
        updateChecker->checkNow();

    // ── EN: Expose the objects to QML / FR: Exposer les objets au QML ──────────
    QQmlApplicationEngine engine;

    // EN: buildQueue.model -> replaces pluginsInfo in MainScreenForm.ui.qml.
    // FR: buildQueue.model → remplace pluginsInfo dans MainScreenForm.ui.qml
    engine.rootContext()->setContextProperty("buildQueue",      queue);

    // EN: logModel -> replaces the static ListModel in BuildLogPanel.qml.
    // FR: logModel → remplace le ListModel statique dans BuildLogPanel.qml
    engine.rootContext()->setContextProperty("logModel",        logModel);

    // EN: diagnostics -> the "Errors" panel of BuildLogPanel.
    // FR: diagnostics -> panneau "Errors" du BuildLogPanel
    engine.rootContext()->setContextProperty("diagnostics",     diagnostics);

    // EN: settingsManager -> used by the Settings dialog in App.qml.
    // FR: settingsManager → utilisé par le dialog Settings dans App.qml
    engine.rootContext()->setContextProperty("settingsManager", settings);

    // EN: Model of the Unreal installations, for the Settings dialog.
    // FR: Modele des installations Unreal, pour le dialogue de reglages.
    engine.rootContext()->setContextProperty("unrealInstalls",  unrealInstalls);

    // EN: Update check, purely informative.
    // FR: Verification de mise a jour, purement informative.
    engine.rootContext()->setContextProperty("updateChecker",  updateChecker);

    const QUrl url(mainQmlFile);
    QObject::connect(
                &engine, &QQmlApplicationEngine::objectCreated, &app,
                [url](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl)
            QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);

    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml");
    engine.addImportPath(":/");
    engine.load(url);

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
