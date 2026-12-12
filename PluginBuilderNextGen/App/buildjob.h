#ifndef BUILDJOB_H
#define BUILDJOB_H

#include <QObject>
#include <QString>
#include <QStringList>

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildJob — The record of one build job
 *  FR: BuildJob — La fiche d'un job de build
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: The raw data of a job: the plugin to build, its targets, its
 *      packaging options and its current state (status / progress).
 *  FR: C'est la donnée brute d'un job : le plugin à builder, ses targets,
 *      ses options de packaging, et son état courant (status / progress).
 *
 *  EN: ROLE: store the information. No logic lives here.
 *  FR: RÔLE : stocker les infos. Pas de logique ici.
 *
 *  EN: WHO USES IT:
 *    - BuildJobModel  -> to fill the list displayed in the sidebar
 *    - BuildQueue     -> to create, edit and remove jobs
 *    - BuildRunner    -> to read pluginPath, ueVersions, platforms...
 *    - JobStorage     -> to serialize/deserialize it to JSON
 *  FR: QUI L'UTILISE :
 *    - BuildJobModel  → pour remplir la liste affichée dans la sidebar
 *    - BuildQueue     → pour créer, modifier et supprimer des jobs
 *    - BuildRunner    → pour lire pluginPath, ueVersions, platforms...
 *    - JobStorage     → pour sérialiser/désérialiser en JSON
 *
 *  EN: LIFECYCLE:
 *    1. Created by BuildQueue::addJob()
 *    2. Added to BuildJobModel (the QML list)
 *    3. Its status moves from "queued" -> "building" -> "done"/"failed"
 *       through the setters called by BuildRunner
 *    4. Removed through BuildQueue::removeJob()
 *    5. Saved and reloaded by JobStorage
 *  FR: CYCLE DE VIE :
 *    1. Créé par BuildQueue::addJob()
 *    2. Ajouté à BuildJobModel (liste QML)
 *    3. Son status passe de "queued" → "building" → "done"/"failed"
 *       via les setters appelés par BuildRunner
 *    4. Supprimé via BuildQueue::removeJob()
 *    5. Sauvegardé/rechargé par JobStorage
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @class BuildJob
 * @brief EN: Plain data object describing one build request and its live status.
 *        FR: Objet de données décrivant une requête de build et son état courant.
 *
 * EN: Every field is a Q_PROPERTY so QML can bind to it directly. The class never starts
 *     a build: it only holds values, emits one change signal per setter, and knows how to
 *     serialize itself for JobStorage.
 * FR: Chaque champ est une Q_PROPERTY pour que le QML puisse s'y lier directement. La classe
 *     ne lance jamais de build : elle stocke des valeurs, émet un signal par setter et sait
 *     se sérialiser pour JobStorage.
 */
class BuildJob : public QObject
{
    Q_OBJECT

    /*
     * EN: Q_PROPERTY exposes the members to QML.
     *     Syntax: Q_PROPERTY(type qmlName READ getter WRITE setter NOTIFY signal)
     * FR: Q_PROPERTY expose les membres au QML.
     *     Syntaxe : Q_PROPERTY(type nomQML READ getter WRITE setter NOTIFY signal)
     *
     * EN: QML can then write:
     *       text: job.name       <- reads through the getter
     *       job.name = "Foo"     <- writes through the setter, emits the signal
     * FR: Le QML peut alors écrire :
     *       text: job.name       ← lit via getter
     *       job.name = "Foo"     ← écrit via setter, émet le signal
     */

    // ── EN: Job identity / FR: Identité du job ────────────────────
    // EN: id: unique UUID generated at creation -- never changes.
    // FR: id : UUID unique généré à la création — ne change jamais
    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(QString version READ version WRITE setVersion NOTIFY versionChanged)
    // EN: pluginPath: path to the .uplugin file on disk.
    // FR: pluginPath : chemin vers le fichier .uplugin sur le disque
    Q_PROPERTY(QString pluginPath READ pluginPath WRITE setPluginPath NOTIFY pluginPathChanged)
    // EN: distPath: output folder where the artifacts will be copied.
    // FR: distPath : dossier de sortie où les artefacts seront copiés
    Q_PROPERTY(QString distPath READ distPath WRITE setDistPath NOTIFY distPathChanged)

    // ── EN: Build targets / FR: Targets de compilation ────────────
    // EN: ueVersions: UE versions to compile, e.g. ["5.3", "5.4"].
    // FR: ueVersions : liste des versions UE à compiler, ex: ["5.3", "5.4"]
    Q_PROPERTY(QStringList ueVersions READ ueVersions WRITE setUeVersions NOTIFY ueVersionsChanged)
    // EN: platforms: target platforms, e.g. ["Win64", "Linux"].
    // FR: platforms : liste des plateformes cibles, ex: ["Win64", "Linux"]
    Q_PROPERTY(QStringList platforms READ platforms WRITE setPlatforms NOTIFY platformsChanged)

    // ── EN: Build settings / FR: Paramètres de build ──────────────
    // EN: buildProfile: "Production" or "Debug" -- passed to UBT as an argument.
    // FR: buildProfile : "Production" ou "Debug" — passé à UBT comme argument
    Q_PROPERTY(QString buildProfile READ buildProfile WRITE setBuildProfile NOTIFY buildProfileChanged)
    // EN: priority: "Normal", "High", "Urgent" -- drives the ordering inside BuildQueue.
    // FR: priority : "Normal", "High", "Urgent" — gère l'ordre dans BuildQueue
    Q_PROPERTY(QString priority READ priority WRITE setPriority NOTIFY priorityChanged)

    // ── EN: Packaging options / FR: Options de packaging ──────────
    // EN: These 5 options match the 5 checkboxes of the UI.
    // FR: Ces 5 options correspondent aux 5 checkboxes de l'UI
    Q_PROPERTY(bool optFAB READ optFAB WRITE setOptFAB NOTIFY optFABChanged)
    Q_PROPERTY(bool optZIP READ optZIP WRITE setOptZIP NOTIFY optZIPChanged)
    Q_PROPERTY(bool optCleanInter READ optCleanInter WRITE setOptCleanInter NOTIFY optCleanInterChanged)
    Q_PROPERTY(bool optCleanBin READ optCleanBin WRITE setOptCleanBin NOTIFY optCleanBinChanged)
    Q_PROPERTY(bool optValidation READ optValidation WRITE setOptValidation NOTIFY optValidationChanged)

    // ── EN: Runtime state (updated by BuildRunner during the build) / FR: État runtime (mis à jour par BuildRunner pendant le build) ─
    // EN: status  : "queued" | "building" | "done" | "failed"
    //     progress: 0 to 100, shown in the card's progress bar
    //     message : short text under the bar, e.g. "Compiling..."
    // FR: status   : "queued" | "building" | "done" | "failed"
    //     progress : 0 à 100, affiché dans la progress bar de la card
    //     message  : texte court affiché sous la barre, ex: "Compiling..."
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY statusChanged)
    Q_PROPERTY(int progress READ progress WRITE setProgress NOTIFY progressChanged)
    Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged)

    // EN: lastOutputPath: path of the archive or folder produced by the last
    //     successful build. Lets the context menu open the result directly,
    //     without the user having to find the folder by hand.
    // FR: lastOutputPath : chemin de l archive ou du dossier produit par le
    // dernier build reussi. Permet au menu contextuel d ouvrir directement le
    // resultat, sans que l utilisateur ait a retrouver le dossier a la main.
    Q_PROPERTY(QString lastOutputPath READ lastOutputPath WRITE setLastOutputPath NOTIFY lastOutputPathChanged)


public:
    /**
     * @brief EN: Creates an empty job with a fresh UUID and the default values.
     *        FR: Crée un job vide avec un UUID neuf et les valeurs par défaut.
     * @param parent EN: Optional Qt parent; the model or the queue usually owns the job. / FR: Parent Qt optionnel ; le modèle ou la queue possède généralement le job.
     */
    explicit BuildJob(QObject *parent = nullptr);

    /*
     * EN: fromJson / toJson: serialization for persistence (jobs.json).
     *     fromJson is a static factory that reads a QJsonObject and returns a
     *     BuildJob* ready to be added to the model.
     * FR: fromJson / toJson : sérialisation pour la persistance (jobs.json).
     *     fromJson est un constructeur statique qui lit un QJsonObject
     *     et retourne un BuildJob* prêt à être ajouté au modèle.
     */
    /**
     * @brief EN: Rebuilds a job from the JSON object stored by JobStorage.
     *        FR: Reconstruit un job depuis l'objet JSON stocké par JobStorage.
     * @param obj EN: JSON object produced by toJson(). / FR: Objet JSON produit par toJson().
     * @param parent EN: Optional Qt parent of the new job. / FR: Parent Qt optionnel du nouveau job.
     * @return EN: A newly allocated job, owned by the caller. / FR: Un job nouvellement alloué, possédé par l'appelant.
     */
    static BuildJob* fromJson(const QJsonObject &obj, QObject *parent = nullptr);
    /**
     * @brief EN: Serializes every field of this job into a JSON object.
     *        FR: Sérialise chaque champ de ce job dans un objet JSON.
     * @return EN: The JSON representation written to jobs.json. / FR: La représentation JSON écrite dans jobs.json.
     */
    QJsonObject      toJson() const;

    // ── EN: Getters (read from QML or C++) / FR: Getters (lecture depuis le QML ou le C++) ──
    QString     id()            const { return m_id; }            ///< EN: Returns the job UUID. / FR: Retourne l'UUID du job.
    QString     name()          const { return m_name; }          ///< EN: Returns the display name. / FR: Retourne le nom affiché.
    QString     version()       const { return m_version; }       ///< EN: Returns the plugin version. / FR: Retourne la version du plugin.
    QString     pluginPath()    const { return m_pluginPath; }    ///< EN: Returns the .uplugin path. / FR: Retourne le chemin du .uplugin.
    QString     distPath()      const { return m_distPath; }      ///< EN: Returns the output folder. / FR: Retourne le dossier de sortie.
    QStringList ueVersions()    const { return m_ueVersions; }    ///< EN: Returns the selected UE versions. / FR: Retourne les versions UE sélectionnées.
    QStringList platforms()     const { return m_platforms; }     ///< EN: Returns the target platforms. / FR: Retourne les plateformes cibles.
    QString     buildProfile()  const { return m_buildProfile; }  ///< EN: Returns the build profile. / FR: Retourne le profil de build.
    QString     priority()      const { return m_priority; }      ///< EN: Returns the queue priority. / FR: Retourne la priorité dans la file.
    bool        optFAB()        const { return m_optFAB; }        ///< EN: Returns the FAB preset flag. / FR: Retourne l'indicateur du preset FAB.
    bool        optZIP()        const { return m_optZIP; }        ///< EN: Returns the ZIP packaging flag. / FR: Retourne l'indicateur de packaging ZIP.
    bool        optCleanInter() const { return m_optCleanInter; } ///< EN: Returns the Intermediate cleanup flag. / FR: Retourne l'indicateur de nettoyage d'Intermediate.
    bool        optCleanBin()   const { return m_optCleanBin; }   ///< EN: Returns the Binaries cleanup flag. / FR: Retourne l'indicateur de nettoyage de Binaries.
    bool        optValidation() const { return m_optValidation; } ///< EN: Returns the validation flag. / FR: Retourne l'indicateur de validation.
    QString     status()        const { return m_status; }        ///< EN: Returns the lifecycle status. / FR: Retourne l'état du cycle de vie.
    int         progress()      const { return m_progress; }      ///< EN: Returns the completion percentage. / FR: Retourne le pourcentage d'avancement.
    QString     message()       const { return m_message; }       ///< EN: Returns the status message. / FR: Retourne le message de statut.
    QString     lastOutputPath()const { return m_lastOutputPath; }///< EN: Returns the last produced output path. / FR: Retourne le dernier chemin de sortie produit.

    // ── EN: Setters (each setter emits its signal -> QML refreshes) / FR: Setters (chaque setter émet son signal → QML se rafraîchit) ─
    void setName         (const QString &v);  ///< EN: Sets the display name. / FR: Définit le nom affiché.
    void setVersion      (const QString &v);  ///< EN: Sets the plugin version. / FR: Définit la version du plugin.
    void setPluginPath   (const QString &v);  ///< EN: Sets the .uplugin path. / FR: Définit le chemin du .uplugin.
    void setDistPath     (const QString &v);  ///< EN: Sets the output folder. / FR: Définit le dossier de sortie.
    void setUeVersions   (const QStringList &v); ///< EN: Sets the UE versions to build. / FR: Définit les versions UE à compiler.
    void setPlatforms    (const QStringList &v); ///< EN: Sets the target platforms. / FR: Définit les plateformes cibles.
    void setBuildProfile (const QString &v);  ///< EN: Sets the build profile. / FR: Définit le profil de build.
    void setPriority     (const QString &v);  ///< EN: Sets the queue priority. / FR: Définit la priorité dans la file.
    void setOptFAB       (bool v);            ///< EN: Sets the FAB preset flag. / FR: Définit l'indicateur du preset FAB.
    void setOptZIP       (bool v);            ///< EN: Sets the ZIP packaging flag. / FR: Définit l'indicateur de packaging ZIP.
    void setOptCleanInter(bool v);            ///< EN: Sets the Intermediate cleanup flag. / FR: Définit l'indicateur de nettoyage d'Intermediate.
    void setOptCleanBin  (bool v);            ///< EN: Sets the Binaries cleanup flag. / FR: Définit l'indicateur de nettoyage de Binaries.
    void setOptValidation(bool v);            ///< EN: Sets the validation flag. / FR: Définit l'indicateur de validation.
    void setStatus       (const QString &v);  ///< EN: Sets the lifecycle status. / FR: Définit l'état du cycle de vie.
    void setProgress     (int v);             ///< EN: Sets the completion percentage. / FR: Définit le pourcentage d'avancement.
    void setMessage      (const QString &v);  ///< EN: Sets the status message. / FR: Définit le message de statut.
    void setLastOutputPath(const QString &v); ///< EN: Sets the last produced output path. / FR: Définit le dernier chemin de sortie produit.

signals:
    /*
     * EN: These signals are emitted by the setters.
     *     Qt uses them to notify QML that a property changed, which triggers
     *     the automatic re-evaluation of the affected bindings.
     * FR: Ces signaux sont émis par les setters.
     *     Qt les utilise pour notifier le QML qu'une propriété a changé,
     *     ce qui déclenche le re-rendu automatique des bindings concernés.
     *
     * EN: Example: if setStatus("building") is called, statusChanged() is emitted and
     *     every { text: job.status } in QML refreshes.
     * FR: Ex : si setStatus("building") est appelé, statusChanged() est émis,
     *     et tous les { text: job.status } dans le QML se mettent à jour.
     */
    void nameChanged();             ///< EN: The name changed. / FR: Le nom a changé.
    void versionChanged();          ///< EN: The version changed. / FR: La version a changé.
    void pluginPathChanged();       ///< EN: The .uplugin path changed. / FR: Le chemin du .uplugin a changé.
    void distPathChanged();         ///< EN: The output folder changed. / FR: Le dossier de sortie a changé.
    void ueVersionsChanged();       ///< EN: The UE version list changed. / FR: La liste des versions UE a changé.
    void platformsChanged();        ///< EN: The platform list changed. / FR: La liste des plateformes a changé.
    void buildProfileChanged();     ///< EN: The build profile changed. / FR: Le profil de build a changé.
    void priorityChanged();         ///< EN: The priority changed. / FR: La priorité a changé.
    void optFABChanged();           ///< EN: The FAB flag changed. / FR: L'indicateur FAB a changé.
    void optZIPChanged();           ///< EN: The ZIP flag changed. / FR: L'indicateur ZIP a changé.
    void optCleanInterChanged();    ///< EN: The Intermediate cleanup flag changed. / FR: L'indicateur de nettoyage d'Intermediate a changé.
    void optCleanBinChanged();      ///< EN: The Binaries cleanup flag changed. / FR: L'indicateur de nettoyage de Binaries a changé.
    void optValidationChanged();    ///< EN: The validation flag changed. / FR: L'indicateur de validation a changé.
    void statusChanged();           ///< EN: The lifecycle status changed. / FR: L'état du cycle de vie a changé.
    void progressChanged();         ///< EN: The progress value changed. / FR: La valeur de progression a changé.
    void messageChanged();          ///< EN: The status message changed. / FR: Le message de statut a changé.
    void lastOutputPathChanged();   ///< EN: The last output path changed. / FR: Le dernier chemin de sortie a changé.

private:
    // ── EN: Member data / FR: Données membres ─────────────────────
    // EN: The values after { } are the defaults applied at creation.
    // FR: Les valeurs après { } sont les valeurs par défaut à la création
    QString     m_id;                       ///< EN: Unique id generated in the constructor. / FR: Généré dans le constructeur via QUuid.
    QString     m_name;                     ///< EN: Display name of the job. / FR: Nom affiché du job.
    QString     m_version       { "1.0" };  ///< EN: Plugin version. / FR: Version du plugin.
    QString     m_pluginPath;               ///< EN: Path of the .uplugin file. / FR: Chemin du fichier .uplugin.
    QString     m_distPath;                 ///< EN: Output folder for the artifacts. / FR: Dossier de sortie des artefacts.
    QStringList m_ueVersions;               ///< EN: UE versions to compile. / FR: Versions UE à compiler.
    QStringList m_platforms;                ///< EN: Target platforms. / FR: Plateformes cibles.
    QString     m_buildProfile  { "Production" }; ///< EN: UBT build profile. / FR: Profil de build UBT.
    QString     m_priority      { "Normal" };     ///< EN: Queue priority. / FR: Priorité dans la file.
    bool        m_optFAB        { true };   ///< EN: FAB preset. / FR: Preset FAB.
    bool        m_optZIP        { true };   ///< EN: ZIP packaging. / FR: Packaging ZIP.
    bool        m_optCleanInter { true };   ///< EN: Intermediate cleanup. / FR: Nettoyage d'Intermediate.
    bool        m_optCleanBin   { false };  ///< EN: Binaries cleanup. / FR: Nettoyage de Binaries.
    bool        m_optValidation { true };   ///< EN: Output validation. / FR: Validation de la sortie.
    QString     m_status        { "queued" }; ///< EN: Lifecycle status. / FR: État du cycle de vie.
    int         m_progress      { 0 };      ///< EN: Completion percentage. / FR: Pourcentage d'avancement.
    QString     m_message       { "Waiting for worker" }; ///< EN: Status message. / FR: Message de statut.
    QString     m_lastOutputPath;           ///< EN: Output of the last successful build. / FR: Sortie du dernier build réussi.
};

#endif // BUILDJOB_H
