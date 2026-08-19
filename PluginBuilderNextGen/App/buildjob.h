#ifndef BUILDJOB_H
#define BUILDJOB_H

#include <QObject>
#include <QString>
#include <QStringList>

/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildJob — La fiche d'un job de build
 * ════════════════════════════════════════════════════════════════════
 *
 *  C'est la donnée brute d'un job : le plugin à builder, ses targets,
 *  ses options de packaging, et son état courant (status / progress).
 *
 *  RÔLE : stocker les infos. Pas de logique ici.
 *
 *  QUI L'UTILISE :
 *    - BuildJobModel  → pour remplir la liste affichée dans la sidebar
 *    - BuildQueue     → pour créer, modifier et supprimer des jobs
 *    - BuildRunner    → pour lire pluginPath, ueVersions, platforms...
 *    - JobStorage     → pour sérialiser/désérialiser en JSON
 *
 *  CYCLE DE VIE :
 *    1. Créé par BuildQueue::addJob()
 *    2. Ajouté à BuildJobModel (liste QML)
 *    3. Son status passe de "queued" → "building" → "done"/"failed"
 *       via les setters appelés par BuildRunner
 *    4. Supprimé via BuildQueue::removeJob()
 *    5. Sauvegardé/rechargé par JobStorage
 * ════════════════════════════════════════════════════════════════════
 */

class BuildJob : public QObject
{
    Q_OBJECT

    /*
     * Q_PROPERTY expose les membres au QML.
     * Syntaxe : Q_PROPERTY(type  nomQML  READ getter  WRITE setter  NOTIFY signal)
     *
     * Le QML peut alors écrire :
     *   text: job.name       ← lit via getter
     *   job.name = "Foo"     ← écrit via setter, émet le signal
     */

    // ── Identité du job ───────────────────────────────────────────
    // id : UUID unique généré à la création — ne change jamais
    Q_PROPERTY(QString  id             READ id             CONSTANT)
    Q_PROPERTY(QString  name           READ name           WRITE setName           NOTIFY nameChanged)
    Q_PROPERTY(QString  version        READ version        WRITE setVersion        NOTIFY versionChanged)
    // pluginPath : chemin vers le fichier .uplugin sur le disque
    Q_PROPERTY(QString  pluginPath     READ pluginPath     WRITE setPluginPath     NOTIFY pluginPathChanged)
    // distPath : dossier de sortie où les artefacts seront copiés
    Q_PROPERTY(QString  distPath       READ distPath       WRITE setDistPath       NOTIFY distPathChanged)

    // ── Targets de compilation ────────────────────────────────────
    // ueVersions : liste des versions UE à compiler, ex: ["5.3", "5.4"]
    Q_PROPERTY(QStringList ueVersions  READ ueVersions     WRITE setUeVersions     NOTIFY ueVersionsChanged)
    // platforms : liste des plateformes cibles, ex: ["Win64", "Linux"]
    Q_PROPERTY(QStringList platforms   READ platforms      WRITE setPlatforms      NOTIFY platformsChanged)

    // ── Paramètres de build ───────────────────────────────────────
    // buildProfile : "Production" ou "Debug" — passé à UBT comme argument
    Q_PROPERTY(QString  buildProfile   READ buildProfile   WRITE setBuildProfile   NOTIFY buildProfileChanged)
    // priority : "Normal", "High", "Urgent" — gère l'ordre dans BuildQueue
    Q_PROPERTY(QString  priority       READ priority       WRITE setPriority       NOTIFY priorityChanged)

    // ── Options de packaging ──────────────────────────────────────
    // Ces 5 options correspondent aux 5 checkboxes de l'UI
    Q_PROPERTY(bool optFAB             READ optFAB         WRITE setOptFAB         NOTIFY optFABChanged)
    Q_PROPERTY(bool optZIP             READ optZIP         WRITE setOptZIP         NOTIFY optZIPChanged)
    Q_PROPERTY(bool optCleanInter      READ optCleanInter  WRITE setOptCleanInter  NOTIFY optCleanInterChanged)
    Q_PROPERTY(bool optCleanBin        READ optCleanBin    WRITE setOptCleanBin    NOTIFY optCleanBinChanged)
    Q_PROPERTY(bool optValidation      READ optValidation  WRITE setOptValidation  NOTIFY optValidationChanged)

    // ── État runtime (mis à jour par BuildRunner pendant le build) ─
    // status   : "queued" | "building" | "done" | "failed"
    // progress : 0 à 100, affiché dans la progress bar de la card
    // message  : texte court affiché sous la barre, ex: "Compiling..."
    Q_PROPERTY(QString  status         READ status         WRITE setStatus         NOTIFY statusChanged)
    Q_PROPERTY(int      progress       READ progress       WRITE setProgress       NOTIFY progressChanged)
    Q_PROPERTY(QString  message        READ message        WRITE setMessage        NOTIFY messageChanged)

    // lastOutputPath : chemin de l archive ou du dossier produit par le
    // dernier build reussi. Permet au menu contextuel d ouvrir directement le
    // resultat, sans que l utilisateur ait a retrouver le dossier a la main.
    Q_PROPERTY(QString  lastOutputPath READ lastOutputPath WRITE setLastOutputPath NOTIFY lastOutputPathChanged)


public:
    explicit BuildJob(QObject *parent = nullptr);

    /*
     * fromJson / toJson : sérialisation pour la persistance (jobs.json)
     * fromJson est un constructeur statique qui lit un QJsonObject
     * et retourne un BuildJob* prêt à être ajouté au modèle.
     */
    static BuildJob* fromJson(const QJsonObject &obj, QObject *parent = nullptr);
    QJsonObject      toJson() const;

    // ── Getters (lecture depuis le QML ou le C++) ─────────────────
    QString     id()            const { return m_id; }
    QString     name()          const { return m_name; }
    QString     version()       const { return m_version; }
    QString     pluginPath()    const { return m_pluginPath; }
    QString     distPath()      const { return m_distPath; }
    QStringList ueVersions()    const { return m_ueVersions; }
    QStringList platforms()     const { return m_platforms; }
    QString     buildProfile()  const { return m_buildProfile; }
    QString     priority()      const { return m_priority; }
    bool        optFAB()        const { return m_optFAB; }
    bool        optZIP()        const { return m_optZIP; }
    bool        optCleanInter() const { return m_optCleanInter; }
    bool        optCleanBin()   const { return m_optCleanBin; }
    bool        optValidation() const { return m_optValidation; }
    QString     status()        const { return m_status; }
    int         progress()      const { return m_progress; }
    QString     message()       const { return m_message; }
    QString     lastOutputPath()const { return m_lastOutputPath; }

    // ── Setters (chaque setter émet son signal → QML se rafraîchit) ─
    void setName         (const QString &v);
    void setVersion      (const QString &v);
    void setPluginPath   (const QString &v);
    void setDistPath     (const QString &v);
    void setUeVersions   (const QStringList &v);
    void setPlatforms    (const QStringList &v);
    void setBuildProfile (const QString &v);
    void setPriority     (const QString &v);
    void setOptFAB       (bool v);
    void setOptZIP       (bool v);
    void setOptCleanInter(bool v);
    void setOptCleanBin  (bool v);
    void setOptValidation(bool v);
    void setStatus       (const QString &v);
    void setProgress     (int v);
    void setMessage      (const QString &v);
    void setLastOutputPath(const QString &v);

signals:
    /*
     * Ces signaux sont émis par les setters.
     * Qt les utilise pour notifier le QML qu'une propriété a changé,
     * ce qui déclenche le re-rendu automatique des bindings concernés.
     * Ex : si setStatus("building") est appelé, statusChanged() est émis,
     *      et tous les { text: job.status } dans le QML se mettent à jour.
     */
    void nameChanged();
    void versionChanged();
    void pluginPathChanged();
    void distPathChanged();
    void ueVersionsChanged();
    void platformsChanged();
    void buildProfileChanged();
    void priorityChanged();
    void optFABChanged();
    void optZIPChanged();
    void optCleanInterChanged();
    void optCleanBinChanged();
    void optValidationChanged();
    void statusChanged();
    void progressChanged();
    void messageChanged();
    void lastOutputPathChanged();

private:
    // ── Données membres ───────────────────────────────────────────
    // Les valeurs après { } sont les valeurs par défaut à la création
    QString     m_id;                       // Généré dans le constructeur via QUuid
    QString     m_name;
    QString     m_version       { "1.0" };
    QString     m_pluginPath;
    QString     m_distPath;
    QStringList m_ueVersions;
    QStringList m_platforms;
    QString     m_buildProfile  { "Production" };
    QString     m_priority      { "Normal" };
    bool        m_optFAB        { true };
    bool        m_optZIP        { true };
    bool        m_optCleanInter { true };
    bool        m_optCleanBin   { false };
    bool        m_optValidation { true };
    QString     m_status        { "queued" };
    int         m_progress      { 0 };
    QString     m_message       { "Waiting for worker" };
    QString     m_lastOutputPath;
};

#endif // BUILDJOB_H
