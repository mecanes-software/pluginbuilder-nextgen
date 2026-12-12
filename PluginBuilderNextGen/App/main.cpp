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

int main(int argc, char *argv[])
{
    set_qt_environment();
    QApplication app(argc, argv);

    // ── Nommer l'application pour QSettings et QStandardPaths ────────────────
    app.setOrganizationName("Mecanes");
    app.setApplicationName ("PluginBuilderNextGen");
#ifdef PB_APP_VERSION
    app.setApplicationVersion(QStringLiteral(PB_APP_VERSION));
#endif

    /*
     * Traduction. L interface est ecrite en anglais -- l outil s adresse a la
     * communaute FAB -- et le francais est fourni en traduction. Le
     * traducteur est installe avant la creation du moteur QML pour que les
     * qsTr() soient resolus des le premier rendu.
     *
     * Sans fichier correspondant a la langue du systeme, rien n est installe
     * et l anglais s applique : c est le comportement voulu, pas un echec.
     */
    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("PluginBuilderNextGen"),
                        QStringLiteral("_"), QStringLiteral(":/i18n"))) {
        app.installTranslator(&translator);
    }

    // ── Créer les objets C++ dans l'ordre des dépendances ────────────────────
    // 1. SettingsManager : pas de dépendance
    auto *settings = new SettingsManager(&app);


    // 3. LogModel : indépendant, alimenté par BuildQueue
    auto *logModel = new LogModel(&app);

    // 2. BuildQueue : dépend de SettingsManager
    //    Crée en interne : BuildJobModel, JobStorage, BuildRunner
    // diagnostics : les erreurs de compilation isolees du journal brut.
    auto *diagnostics = new DiagnosticModel(&app);

    auto *queue    = new BuildQueue(settings, logModel, diagnostics, &app);


    // Connecte les logs du runner → LogModel
    // BuildQueue réémet les logLine de BuildRunner via errorOccurred (temporaire)
    // À terme : exposer un signal logLine directement sur BuildQueue

    // unrealInstalls : la liste dynamique des engines, qui remplace les cinq
    // lignes UE 5.1..5.5 ecrites en dur dans le dialogue de reglages.
    auto *unrealInstalls = new UnrealInstallModel(settings->registry(), &app);

    // updateChecker : seul besoin reseau du projet. Le reglage
    // checkUpdatesOnStartup existait deja mais n etait lu par personne.
    auto *updateChecker = new UpdateChecker(app.applicationVersion(), &app);
    if (settings->checkUpdatesOnStartup())
        updateChecker->checkNow();

    // ── Exposer les objets au QML ─────────────────────────────────────────────
    QQmlApplicationEngine engine;

    // buildQueue.model → remplace pluginsInfo dans MainScreenForm.ui.qml
    engine.rootContext()->setContextProperty("buildQueue",      queue);

    // logModel → remplace le ListModel statique dans BuildLogPanel.qml
    engine.rootContext()->setContextProperty("logModel",        logModel);

    // diagnostics -> panneau "Errors" du BuildLogPanel
    engine.rootContext()->setContextProperty("diagnostics",     diagnostics);

    // settingsManager → utilisé par le dialog Settings dans App.qml
    engine.rootContext()->setContextProperty("settingsManager", settings);

    // Modele des installations Unreal, pour le dialogue de reglages.
    engine.rootContext()->setContextProperty("unrealInstalls",  unrealInstalls);

    // Verification de mise a jour, purement informative.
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
