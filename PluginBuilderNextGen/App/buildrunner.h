#ifndef BUILDRUNNER_H
#define BUILDRUNNER_H

#include <QObject>
#include <QProcess>
#include <QQueue>

class SettingsManager;


/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildRunner — Lance UBT et lit sa sortie
 * ════════════════════════════════════════════════════════════════════
 *
 *  UBT = UnrealBuildTool, le compilateur d'Unreal Engine.
 *  BuildRunner l'appelle via QProcess (l'équivalent Qt de system()).
 *
 *  UN JOB = PLUSIEURS TÂCHES :
 *    Un job "EOSAuth" sur UE 5.3 + UE 5.4 + Win64 + Linux génère 4 tâches :
 *      - EOSAuth / 5.3 / Win64
 *      - EOSAuth / 5.3 / Linux
 *      - EOSAuth / 5.4 / Win64
 *      - EOSAuth / 5.4 / Linux
 *    Chacune est une BuildTask mise dans la file m_queue.
 *    BuildRunner les traite une par une (ou en parallèle si configuré).
 *
 *  COMMANDE UBT GÉNÉRÉE (exemple) :
 *    RunUBT.bat BuildPlugin
 *      -Plugin="C:/Projects/EOSAuth/EOSAuth.uplugin"
 *      -Package="C:/Builds/Output/EOSAuth_5.3_Win64"
 *      -TargetPlatforms=Win64
 *      -Configuration=Shipping   (Production) ou Development (Debug)
 *
 *  LECTURE DE LA SORTIE :
 *    UBT écrit des lignes comme :
 *      "[1/42] Compiling Module.EOSAuth.cpp..."
 *      "Warning: Missing dependency..."
 *      "BUILD SUCCESSFUL"
 *    BuildRunner parse ces lignes pour en extraire un % de progression
 *    et un niveau (INFO/WARN/ERROR/SUCCESS) envoyés au LogModel.
 *
 *  QUI L'UTILISE :
 *    - BuildQueue : l'instancie et connecte ses signaux
 *    - Personne d'autre : BuildRunner est interne à BuildQueue
 * ════════════════════════════════════════════════════════════════════
 */


class BuildRunner : public QObject
{
    Q_OBJECT

public:
    explicit BuildRunner(SettingsManager *settings, QObject *parent = nullptr);

    /*
     * BuildTask : une tâche atomique = 1 plugin × 1 version UE × 1 platform.
     * BuildQueue crée autant de BuildTask que nécessaire depuis un BuildJob
     * et les enfile via enqueue().
     */
    struct BuildTask {
        QString jobId;          // UUID du BuildJob parent (pour les signaux)
        QString pluginPath;     // Chemin vers le .uplugin
        QString distPath;       // Dossier de destination des artefacts
        QString ueVersion;      // "5.3", "5.4"...
        QString platform;       // "Win64", "Linux", "Mac"...
        QString buildProfile;   // "Production" → -Configuration=Shipping
        // "Debug"      → -Configuration=Development
        bool    optFAB;         // Si true : structure FAB en post-traitement
        bool    optZIP;         // Si true : appelle ZipHelper après le build
        bool    optCleanInter;  // Si true : supprime le dossier Intermediate/
        bool    optCleanBin;    // Si true : supprime le dossier Binaries/
        bool    optValidation;  // Si true : valide le .uplugin avant le build
    };

    /*
     * enqueue : ajoute une tâche à la file.
     * Si aucun build n'est en cours, démarre immédiatement.
     * Sinon, la tâche attend son tour dans m_queue (FIFO).
     */
    void enqueue(const BuildTask &task);

    /*
     * cancel : annule toutes les tâches d'un jobId donné.
     * Si la tâche est en cours, appelle QProcess::kill() (arrêt brutal).
     * Si elle est en attente, la retire simplement de m_queue.
     */
    void cancel (const QString &jobId);

    /*
     * cancelAll : vide toute la file et stoppe le process en cours.
     * Appelé par BuildQueue::pauseQueue() ou clearAll().
     */
    void cancelAll();

    // true si un QProcess est actuellement en train de tourner
    bool isRunning() const { return m_process && m_process->state() != QProcess::NotRunning; }

signals:
    /*
     * progressChanged : émis à chaque ligne parsée qui indique une progression.
     * percent : 0–100, calculé depuis "[X/Y]" dans la sortie UBT.
     * BuildQueue le reçoit et appelle job->setProgress(percent).
     */
    void progressChanged (const QString &jobId, int percent);

    /*
     * logLine : émis pour chaque ligne de sortie UBT.
     * level   : "INFO", "WARN", "ERROR", "SUCCESS" (déduit du contenu)
     * message : la ligne brute nettoyée
     * BuildQueue le reçoit et appelle logModel->appendLine().
     */
    void logLine         (const QString &jobId, const QString &level, const QString &message);

    /*
     * taskFinished : émis quand un QProcess se termine.
     * success : true si exit code == 0 et pas d'"Error" dans la sortie.
     * BuildQueue met à jour le status du job ("done" ou "failed")
     * et déclenche la tâche suivante dans la file.
     */
    void taskFinished    (const QString &jobId, bool success);

    // allFinished : émis quand m_queue est vide ET aucun process en cours
    void allFinished     ();

private slots:
    /*
     * startNext : démarre la prochaine BuildTask de m_queue.
     * Appelé par taskFinished (enchaînement) ou directement par enqueue()
     * si la file était vide.
     */
    void startNext     ();

    /*
     * onReadyRead : déclenché par QProcess quand de nouvelles lignes
     * sont disponibles sur stdout/stderr du process UBT.
     * Lit les lignes, les parse, et émet logLine() + progressChanged().
     */
    void onReadyRead   ();

    /*
     * onProcessExit : déclenché quand UBT se termine normalement.
     * exitCode == 0 → succès, sinon échec.
     * Émet taskFinished() puis appelle startNext().
     */
    void onProcessExit (int exitCode, QProcess::ExitStatus status);

    /*
     * onProcessError : déclenché si QProcess ne peut pas démarrer UBT
     * (mauvais chemin, droits insuffisants, etc.).
     * Émet taskFinished(false) avec un message d'erreur dans le log.
     */
    void onProcessError(QProcess::ProcessError error);

private:
    SettingsManager  *m_settings;
    QProcess         *m_process  { nullptr }; // Le process UBT actif
    QQueue<BuildTask> m_queue;                // File des tâches en attente
    BuildTask         m_current;              // Tâche en cours d'exécution

    /*
     * buildUBTArgs : construit la liste des arguments pour UBT.
     * Ex: ["-Plugin=...", "-Package=...", "-TargetPlatforms=Win64", ...]
     */
    QStringList buildUBTArgs(const BuildTask &task) const;

    /*
     * ubtPath : retourne le chemin vers RunUBT.bat pour une version UE.
     * Ex: "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     * Lu depuis SettingsManager.
     */
    QString ubtPath(const QString &ueVersion) const;

    /*
     * parseProgress : analyse une ligne UBT et retourne 0–100 ou -1.
     * UBT écrit "[1/42]", "[2/42]"... → 1/42 * 100 = 2%
     * Retourne -1 si la ligne ne contient pas d'info de progression.
     */
    int     parseProgress(const QString &line) const;

    /*
     * parseLevel : déduit le niveau de log depuis le contenu d'une ligne.
     * Cherche des mots-clés comme "Error:", "Warning:", "Successful".
     * Retourne "INFO" par défaut.
     */
    QString parseLevel   (const QString &line) const;
};

#endif // BUILDRUNNER_H
