#ifndef ZIPHELPER_H
#define ZIPHELPER_H

#include <QObject>
#include <QProcess>

/*
 * ════════════════════════════════════════════════════════════════════
 *  ZipHelper — Wrapping de zipper.py via QProcess
 * ════════════════════════════════════════════════════════════════════
 *
 *  Le problème : Qt n'a pas de module natif pour créer des .zip.
 *  La solution déjà en place : zipper.py packagé avec PyInstaller
 *  en un exécutable autonome (zipper.exe sur Windows).
 *
 *  ZipHelper lance zipper.exe via QProcess, exactement comme
 *  BuildRunner lance UBT. C'est le même pattern.
 *
 *  QUAND EST-IL APPELÉ :
 *    Par BuildRunner, après qu'un build UBT a réussi, si optZIP = true.
 *    Le flux est :
 *      UBT termine → onProcessExit() → BuildRunner vérifie optZIP
 *      → ZipHelper::zipAsync(jobId, sourceDir, outputPath)
 *      → zipper.exe tourne en arrière-plan
 *      → zipFinished() est émis → BuildRunner log le résultat
 *
 *  COMMANDE ZIPPER.EXE GÉNÉRÉE (exemple) :
 *    zipper.exe "C:/Builds/Output/EOSAuth_5.3_Win64" "C:/Builds/Output/EOSAuth_5.3_Win64.zip"
 *    Arguments : [sourceDir, outputPath]
 *
 *  CHEMIN DE ZIPPER.EXE :
 *    Cherché dans le même dossier que l'application (applicationDirPath()).
 *    Si absent, zipError() est émis sans lancer de process.
 *
 *  NOTE sur le bug sys.argv déjà corrigé :
 *    PyInstaller peut passer None dans sys.argv sur Windows.
 *    Le script zipper.py a déjà le guard :
 *      sys.argv = [x for x in sys.argv if x is not None]
 * ════════════════════════════════════════════════════════════════════
 */



class ZipHelper : public QObject
{
    Q_OBJECT
public:
    explicit ZipHelper(QObject *parent = nullptr);

    /*
     * zipAsync : lance zipper.exe en arrière-plan (non bloquant).
     *
     * jobId      : UUID du job parent → repassé dans les signaux pour
     *              que BuildQueue sache quel job est concerné.
     * sourceDir  : dossier du plugin buildé à compresser.
     *              Ex: "C:/Builds/Output/EOSAuth_5.3_Win64"
     * outputPath : chemin complet du fichier .zip à créer.
     *              Ex: "C:/Builds/Output/EOSAuth_5.3_Win64.zip"
     *
     * Si un zip est déjà en cours, la nouvelle tâche est ignorée
     * (on ne lance pas deux QProcess simultanément dans cette classe).
     */
    void zipAsync(const QString &jobId,
                  const QString &sourceDir,
                  const QString &outputPath);

    // true si zipper.exe est actuellement en train de tourner
    bool isRunning() const;

signals:
    /*
     * zipProgress : émis régulièrement pendant la compression.
     * zipper.py écrit sur stdout des lignes comme "PROGRESS:42"
     * que onReadyRead() parse pour calculer le pourcentage.
     * BuildQueue peut l'utiliser pour mettre à jour le message du job.
     */
    void zipProgress(const QString &jobId, int percent);

    /*
     * zipFinished : émis quand zipper.exe se termine.
     * success  : true si exit code == 0.
     * zipPath  : chemin du .zip créé (pour l'afficher dans le log).
     * BuildRunner écoute ce signal pour savoir quand post-traiter
     * (optCleanInter, optCleanBin) et mettre le job à "done".
     */
    void zipFinished(const QString &jobId, bool success, const QString &zipPath);

    /*
     * zipError : émis si zipper.exe ne peut pas démarrer
     * (exécutable introuvable, droits insuffisants...).
     */
    void zipError   (const QString &jobId, const QString &reason);

private slots:
    /*
     * onReadyRead : lit stdout de zipper.exe ligne par ligne.
     * Cherche les lignes "PROGRESS:XX" pour émettre zipProgress().
     * Les autres lignes sont transmises au log via BuildQueue.
     */
    void onReadyRead   ();

    /*
     * onProcessExit : déclenché quand zipper.exe se termine.
     * exitCode == 0 → succès, on émet zipFinished(true).
     * exitCode != 0 → échec, on émet zipFinished(false).
     */
    void onProcessExit (int exitCode, QProcess::ExitStatus status);

    /*
     * onProcessError : déclenché si QProcess ne peut pas démarrer.
     * Ex: "zipper.exe" introuvable → émission de zipError().
     */
    void onProcessError(QProcess::ProcessError error);

private:
    QProcess *m_process         { nullptr }; // Le QProcess de zipper.exe
    QString   m_currentJobId;                // jobId de la tâche en cours
    QString   m_expectedZipPath;             // Chemin du .zip attendu en sortie

    /*
     * zipperExecutablePath : retourne le chemin vers zipper.exe.
     * Cherche d'abord dans applicationDirPath(), puis dans PATH.
     * Retourne "" si introuvable (→ zipError sera émis).
     */
    QString zipperExecutablePath() const;
};

#endif // ZIPHELPER_H
