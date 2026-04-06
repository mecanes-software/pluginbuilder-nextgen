#ifndef BUILDQUEUE_H
#define BUILDQUEUE_H

#include "App/logmodel.h"
#include "buildjobmodel.h"
#include <QObject>



class JobStorage;
class BuildRunner;
class SettingsManager;


/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildQueue — Le chef d'orchestre central
 * ════════════════════════════════════════════════════════════════════
 *
 *  C'est la classe principale que le QML "connaît".
 *  Elle est exposée au QML dans main.cpp :
 *
 *    engine.rootContext()->setContextProperty("buildQueue", queue);
 *
 *  Toutes les actions de l'UI passent par ses méthodes Q_INVOKABLE :
 *
 *    // Dans MainScreen.qml (remplacement des handlers actuels)
 *    Connections {
 *        target: actionButtons
 *        function onPrimaryActionRequested() {
 *            buildQueue.addJob(pluginName, pluginVersion, ...)
 *        }
 *    }
 *
 *  RESPONSABILITÉS :
 *    1. Créer / modifier / supprimer des BuildJob
 *    2. Demander à JobStorage de persister après chaque changement
 *    3. Déléguer l'exécution à BuildRunner
 *    4. Relayer les signaux de BuildRunner vers le QML
 *       (progression, logs, fin de build)
 *
 *  PROPRIÉTÉS EXPOSÉES AU QML :
 *    buildQueue.model        → le BuildJobModel (liste de la sidebar)
 *    buildQueue.running      → true si un build est en cours
 *    buildQueue.activeCount  → nombre de builds actifs
 * ════════════════════════════════════════════════════════════════════
 */



class BuildQueue : public QObject
{
    Q_OBJECT

    /*
     * model : le BuildJobModel qui remplace "pluginsInfo" dans le QML.
     * CONSTANT signifie que le pointeur ne change jamais (pas de setter).
     * Le QML l'utilise ainsi :
     *   ListView { model: buildQueue.model }
     */
    Q_PROPERTY(BuildJobModel* model       READ model       CONSTANT)

    /*
     * running : true dès qu'au moins un build est lancé.
     * Permet de griser/activer les boutons dans l'UI.
     */
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

    /*
     * activeCount : nombre de builds simultanés en cours.
     * Affiché dans le header de la sidebar ("2 building").
     */
    Q_PROPERTY(int            activeCount READ activeCount NOTIFY activeCountChanged)

    // buildqueue.h — ajouter
    Q_PROPERTY(int countBuilding READ countBuilding NOTIFY statsChanged)
    Q_PROPERTY(int countQueued   READ countQueued   NOTIFY statsChanged)
    Q_PROPERTY(int countDone     READ countDone     NOTIFY statsChanged)
    Q_PROPERTY(int countFailed   READ countFailed   NOTIFY statsChanged)

public:
    // explicit BuildQueue(SettingsManager *settings, QObject *parent = nullptr);
    explicit BuildQueue(SettingsManager *settings,
                        LogModel *logModel,          // ← ajouter
                        QObject *parent = nullptr);

    BuildJobModel* model()       const { return m_model; }
    bool           running()     const { return m_running; }
    int            activeCount() const { return m_activeCount; }

    int countBuilding() const { return countByStatus("building"); }
    int countQueued()   const { return countByStatus("queued");   }
    int countDone()     const { return countByStatus("done");     }
    int countFailed()   const { return countByStatus("failed");   }

    // ══════════════════════════════════════════════════════════════
    //  ACTIONS EXPOSÉES AU QML via Q_INVOKABLE
    //  Ces méthodes remplacent tous les handlers JS de MainScreen.qml
    // ══════════════════════════════════════════════════════════════

    /*
     * addJob : crée un nouveau BuildJob et l'ajoute à la queue.
     * Appelé quand l'utilisateur clique "Add to queue".
     * Les paramètres correspondent aux champs du formulaire.
     * Après l'ajout, sauvegarde automatiquement via JobStorage.
     */
    Q_INVOKABLE void addJob(
        const QString     &name,
        const QString     &version,
        const QString     &pluginPath,
        const QString     &distPath,
        const QStringList &ueVersions,   // Ex: ["5.3", "5.4"]
        const QStringList &platforms,    // Ex: ["Win64", "Linux"]
        const QString     &buildProfile, // "Production" ou "Debug"
        const QString     &priority,     // "Normal", "High", "Urgent"
        bool optFAB, bool optZIP,
        bool optCleanInter, bool optCleanBin, bool optValidation
        );

    /*
     * updateJob : modifie un job existant (mode viewingEditable).
     * Appelé quand l'utilisateur clique "Save changes" sur un job queued.
     * Le premier paramètre id identifie quel job modifier.
     */
    Q_INVOKABLE void updateJob(
        const QString     &id,
        const QString     &name,
        const QString     &version,
        const QString     &pluginPath,
        const QString     &distPath,
        const QStringList &ueVersions,
        const QStringList &platforms,
        const QString     &buildProfile,
        const QString     &priority,
        bool optFAB, bool optZIP,
        bool optCleanInter, bool optCleanBin, bool optValidation
        );

    /*
     * removeJob : supprime un job par son UUID.
     * Appelé via le menu contextuel (clic droit → Supprimer).
     * Sauvegarde automatiquement.
     */
    Q_INVOKABLE void removeJob (const QString &id);

    /*
     * clearAll : vide toute la queue.
     * Appelé via Queue → Clear dans le menu.
     */
    Q_INVOKABLE void clearAll  ();

    /*
     * startQueue : lance les builds de tous les jobs "queued"
     * dans l'ordre de leur priorité (Urgent → High → Normal).
     * Appelé via Queue → Start dans le menu.
     */
    Q_INVOKABLE void startQueue();

    /*
     * buildNow : lance immédiatement UN job spécifique,
     * sans attendre les autres dans la queue.
     * Appelé quand l'utilisateur clique "Build now".
     */
    Q_INVOKABLE void buildNow  (const QString &id);

    /*
     * pauseQueue : met en pause les prochains lancements.
     * Le build en cours se termine, mais le suivant ne démarre pas.
     */
    Q_INVOKABLE void pauseQueue();

    /*
     * cancelJob : arrête le build d'un job en cours (QProcess::kill).
     * Le job repasse à "queued" pour pouvoir être relancé.
     */
    Q_INVOKABLE void cancelJob (const QString &id);

    // ── Menu Data ─────────────────────────────────────────────────
    // Délèguent à JobStorage avec un chemin choisi par l'utilisateur
    Q_INVOKABLE bool exportJobs (const QString &filePath);
    Q_INVOKABLE bool importJobs (const QString &filePath);

    // ── Menu Tools ────────────────────────────────────────────────
    Q_INVOKABLE QString logsFolder    () const; // Retourne le chemin des logs
    Q_INVOKABLE void    openLogsFolder();        // Ouvre le dossier dans l'explorateur

signals:
    void runningChanged    ();
    void activeCountChanged();

    // Signaux informatifs pour le QML (si besoin d'animations ou de toasts)
    void jobAdded    (const QString &id);
    void jobRemoved  (const QString &id);
    void jobUpdated  (const QString &id);
    void buildStarted(const QString &id);
    void buildFinished(const QString &id, bool success);
    void errorOccurred(const QString &message);

    void statsChanged();

private slots:
    /*
     * Ces 3 slots reçoivent les signaux de BuildRunner
     * et les répercutent sur le BuildJob concerné.
     * jobId permet de savoir quel job mettre à jour
     * quand plusieurs builds tournent en parallèle.
     */
    void onRunnerProgress (const QString &jobId, int progress);
    void onRunnerLogLine  (const QString &jobId, const QString &level, const QString &msg);
    void onRunnerFinished (const QString &jobId, bool success);

private:
    BuildJobModel  *m_model;     // La liste de jobs (propriété exposée au QML)
    JobStorage     *m_storage;   // Pour persister après chaque modif
    BuildRunner    *m_runner;    // Pour lancer les builds
    SettingsManager*m_settings;  // Pour lire les chemins UBT

    bool m_running     { false };
    int  m_activeCount { 0 };
    LogModel       *m_logModel { nullptr };

    /*
     * persistAsync : sauvegarde en arrière-plan (thread séparé)
     * pour ne pas bloquer l'UI pendant l'écriture du fichier JSON.
     * Appelée après chaque addJob, updateJob, removeJob, etc.
     */
    void persistAsync();

    int countByStatus(const QString &status) const {
        int n = 0;
        for (int i = 0; i < m_model->rowCount(); ++i)
            if (m_model->jobAt(i)->status() == status) ++n;
        return n;
    }
};

#endif // BUILDQUEUE_H
