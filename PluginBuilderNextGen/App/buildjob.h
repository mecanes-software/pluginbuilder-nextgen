#ifndef BUILDJOB_H
#define BUILDJOB_H

/**
 * @file buildjob.h
 * @brief EN: Declares BuildJob, the data object that describes one build job.
 *        FR: Déclare BuildJob, l'objet de données qui décrit un job de build.
 *
 * EN: The class exposes every field as a Q_PROPERTY so QML can bind to it, and it
 *     persists itself through fromJson()/toJson().
 * FR: La classe expose chaque champ via Q_PROPERTY pour que le QML puisse s'y lier,
 *     et elle se persiste via fromJson()/toJson().
 */

#include <QObject>
#include <QJsonObject>
#include <QString>
#include <QStringList>

/**
 * @namespace JobStatus
 * @brief EN: String constants for the lifecycle states of a BuildJob.
 *        FR: Constantes chaînes décrivant les états du cycle de vie d'un BuildJob.
 *
 * EN: The values are stored as-is in jobs.json and consumed by QML, so they must
 *     remain stable across releases.
 * FR: Les valeurs sont stockées telles quelles dans jobs.json et consommées par le QML ;
 *     elles doivent donc rester stables d'une version à l'autre.
 */
namespace JobStatus {
inline constexpr auto Queued    = "queued";    ///< EN: Waiting in the queue, not started yet. / FR: En attente dans la file, pas encore démarré.
inline constexpr auto Building  = "building";  ///< EN: Currently being built by BuildRunner. / FR: En cours de compilation par BuildRunner.
inline constexpr auto Done      = "done";      ///< EN: Finished successfully for every target. / FR: Terminé avec succès pour toutes les cibles.
inline constexpr auto Failed    = "failed";    ///< EN: Finished with at least one fatal error. / FR: Terminé avec au moins une erreur fatale.
inline constexpr auto Cancelled = "cancelled"; ///< EN: Stopped by the user before completion. / FR: Arrêté par l'utilisateur avant la fin.
inline constexpr auto Partial   = "partial";   ///< EN: Restored from a previously partial build; editable and restartable. / FR: Restauré d'un build partiel précédent ; éditable et relançable.
}

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildJob — The record of a build job
 *  FR: BuildJob — La fiche d'un job de build
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: This is the raw data of a job: the plugin to build, its targets,
 *      its packaging options, and its current state (status / progress).
 *  FR: C'est la donnée brute d'un job : le plugin à builder, ses targets,
 *      ses options de packaging, et son état courant (status / progress).
 *
 *  EN: ROLE: store the information. No logic here.
 *  FR: RÔLE : stocker les infos. Pas de logique ici.
 *
 *  EN: WHO USES IT:
 *    - BuildJobModel  → to fill the list displayed in the sidebar
 *    - BuildQueue     → to create, modify and delete jobs
 *    - BuildRunner    → to read pluginPath, ueVersions, platforms...
 *    - JobStorage     → to serialize/deserialize to JSON
 *  FR: QUI L'UTILISE :
 *    - BuildJobModel  → pour remplir la liste affichée dans la sidebar
 *    - BuildQueue     → pour créer, modifier et supprimer des jobs
 *    - BuildRunner    → pour lire pluginPath, ueVersions, platforms...
 *    - JobStorage     → pour sérialiser/désérialiser en JSON
 *
 *  EN: LIFECYCLE:
 *    1. Created by BuildQueue::addJob()
 *    2. Added to BuildJobModel (QML list)
 *    3. Its status goes from "queued" → "building" → "done"/"failed"
 *       through the setters called by BuildRunner
 *    4. Removed via BuildQueue::removeJob()
 *    5. Saved/reloaded by JobStorage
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
 * @brief EN: Plain data object holding the configuration and runtime state of one build job.
 *        FR: Objet de données contenant la configuration et l'état d'exécution d'un job de build.
 *
 * EN: A BuildJob stores the plugin to build, its targets (UE versions and platforms),
 *     the packaging options, and the live status/progress/message updated by BuildRunner.
 *     It contains no build logic: its setters only validate, clamp and emit change
 *     signals so QML bindings refresh.
 * FR: Un BuildJob stocke le plugin à builder, ses cibles (versions UE et plateformes),
 *     les options de packaging, ainsi que l'état courant (status/progress/message) mis à jour
 *     par BuildRunner. Il ne contient aucune logique de build : ses setters se contentent de
 *     valider, borner et émettre les signaux de changement pour rafraîchir les bindings QML.
 *
 * EN: Ownership: BuildJobModel reparents every job it receives, so the model owns the
 *     instances and destroys them on removal or clear().
 * FR: Propriété : BuildJobModel reparente chaque job reçu ; le modèle est donc propriétaire
 *     des instances et les détruit lors d'un retrait ou d'un clear().
 *
 * @note EN: The Q_PROPERTY declarations below make each field readable/writable from QML.
 *       FR: Les déclarations Q_PROPERTY ci-dessous rendent chaque champ lisible/inscriptible depuis le QML.
 */
class BuildJob : public QObject
{
    Q_OBJECT

    /*
     * EN: Q_PROPERTY exposes the members to QML.
     *     Syntax: Q_PROPERTY(type qmlName READ getter WRITE setter NOTIFY signal)
     *
     *     QML can then write:
     *       text: job.name       ← reads through the getter
     *       job.name = "Foo"     ← writes through the setter, emits the signal
     * FR: Q_PROPERTY expose les membres au QML.
     *     Syntaxe : Q_PROPERTY(type nomQML READ getter WRITE setter NOTIFY signal)
     *
     *     Le QML peut alors écrire :
     *       text: job.name       ← lit via getter
     *       job.name = "Foo"     ← écrit via setter, émet le signal
     */

    // ── EN: Job identity ──────────────────────────────────────────
    // ── FR: Identité du job ───────────────────────────────────────
    // EN: id: unique UUID generated at creation — never changes.
    // FR: id : UUID unique généré à la création — ne change jamais
    /**
     * @brief EN: Unique job identifier, generated once at creation and never modified afterwards.
     *        FR: Identifiant unique du job, généré une fois à la création et jamais modifié ensuite.
     */
    Q_PROPERTY(QString id READ id CONSTANT)
    /**
     * @brief EN: Human-readable job name displayed in the queue list and on the job card.
     *        FR: Nom lisible du job, affiché dans la liste de la file et sur la carte du job.
     */
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    /**
     * @brief EN: Plugin version string shown on the card; defaults to "1.0".
     *        FR: Version du plugin affichée sur la carte ; vaut "1.0" par défaut.
     */
    Q_PROPERTY(QString version READ version WRITE setVersion NOTIFY versionChanged)
    // EN: pluginPath: path to the .uplugin file on disk.
    // FR: pluginPath : chemin vers le fichier .uplugin sur le disque
    /**
     * @brief EN: Absolute path to the .uplugin file on disk, cleaned with QDir::cleanPath().
     *        FR: Chemin absolu du fichier .uplugin sur le disque, nettoyé via QDir::cleanPath().
     */
    Q_PROPERTY(QString pluginPath READ pluginPath WRITE setPluginPath NOTIFY pluginPathChanged)
    // EN: distPath: output folder where artifacts will be copied.
    // FR: distPath : dossier de sortie où les artefacts seront copiés
    /**
     * @brief EN: Output folder where packaged artifacts are copied after a successful build.
     *        FR: Dossier de sortie où les artefacts packagés sont copiés après un build réussi.
     */
    Q_PROPERTY(QString distPath READ distPath WRITE setDistPath NOTIFY distPathChanged)

    // ── EN: Compilation targets ───────────────────────────────────
    // ── FR: Targets de compilation ────────────────────────────────
    // EN: ueVersions: list of UE versions to compile, e.g. ["5.3", "5.4"].
    // FR: ueVersions : liste des versions UE à compiler, ex: ["5.3", "5.4"]
    /**
     * @brief EN: Unreal Engine versions to compile, e.g. ["5.3", "5.4"]; sanitized and capped at 32 entries.
     *        FR: Versions d'Unreal Engine à compiler, ex. ["5.3", "5.4"] ; nettoyées et limitées à 32 entrées.
     */
    Q_PROPERTY(QStringList ueVersions READ ueVersions WRITE setUeVersions NOTIFY ueVersionsChanged)
    // EN: platforms: list of target platforms, e.g. ["Win64", "Linux"].
    // FR: platforms : liste des plateformes cibles, ex: ["Win64", "Linux"]
    /**
     * @brief EN: Target platforms, e.g. ["Win64", "Linux"]; sanitized and capped at 32 entries.
     *        FR: Plateformes cibles, ex. ["Win64", "Linux"] ; nettoyées et limitées à 32 entrées.
     */
    Q_PROPERTY(QStringList platforms READ platforms WRITE setPlatforms NOTIFY platformsChanged)

    // ── EN: Build settings ────────────────────────────────────────
    // ── FR: Paramètres de build ───────────────────────────────────
    // EN: buildProfile: "Production" or "Debug" — passed to UBT as an argument.
    // FR: buildProfile : "Production" ou "Debug" — passé à UBT comme argument
    /**
     * @brief EN: Build profile, either "Debug" or "Production"; forwarded to UnrealBuildTool.
     *        FR: Profil de build, "Debug" ou "Production" ; transmis à UnrealBuildTool.
     */
    Q_PROPERTY(QString buildProfile READ buildProfile WRITE setBuildProfile NOTIFY buildProfileChanged)
    // EN: priority: "Normal", "High", "Urgent" — controls the order in BuildQueue.
    // FR: priority : "Normal", "High", "Urgent" — gère l'ordre dans BuildQueue
    /**
     * @brief EN: Queue priority, one of "Normal", "High" or "Urgent"; drives the order in BuildQueue.
     *        FR: Priorité dans la file, parmi "Normal", "High" ou "Urgent" ; pilote l'ordre dans BuildQueue.
     */
    Q_PROPERTY(QString priority READ priority WRITE setPriority NOTIFY priorityChanged)

    // ── EN: Packaging options ─────────────────────────────────────
    // ── FR: Options de packaging ──────────────────────────────────
    // EN: These 5 options match the 5 checkboxes in the UI.
    // FR: Ces 5 options correspondent aux 5 checkboxes de l'UI
    /**
     * @brief EN: FAB preset flag; enabling it forces ZIP packaging and both clean options.
     *        FR: Indicateur du preset FAB ; l'activer force le packaging ZIP et les deux options de nettoyage.
     */
    Q_PROPERTY(bool optFAB READ optFAB WRITE setOptFAB NOTIFY optFABChanged)
    /**
     * @brief EN: Whether the produced artifacts are packaged into a ZIP archive.
     *        FR: Indique si les artefacts produits sont empaquetés dans une archive ZIP.
     */
    Q_PROPERTY(bool optZIP READ optZIP WRITE setOptZIP NOTIFY optZIPChanged)
    /**
     * @brief EN: Whether the Intermediate folder is deleted before building.
     *        FR: Indique si le dossier Intermediate est supprimé avant le build.
     */
    Q_PROPERTY(bool optCleanInter READ optCleanInter WRITE setOptCleanInter NOTIFY optCleanInterChanged)
    /**
     * @brief EN: Whether the Binaries folder is deleted before building.
     *        FR: Indique si le dossier Binaries est supprimé avant le build.
     */
    Q_PROPERTY(bool optCleanBin READ optCleanBin WRITE setOptCleanBin NOTIFY optCleanBinChanged)
    /**
     * @brief EN: Whether the validation step of the packaging pipeline is enabled.
     *        FR: Indique si l'étape de validation du pipeline de packaging est activée.
     */
    Q_PROPERTY(bool optValidation READ optValidation WRITE setOptValidation NOTIFY optValidationChanged)

    // ── EN: Runtime state (updated by BuildRunner during the build) ─
    // ── FR: État runtime (mis à jour par BuildRunner pendant le build) ─
    // EN: status  : "queued" | "building" | "done" | "failed" | "partial" | "cancelled"
    // FR: status   : "queued" | "building" | "done" | "failed" | "partial" | "cancelled"
    // EN: progress: 0 to 100, displayed in the card progress bar.
    // FR: progress : 0 à 100, affiché dans la progress bar de la card
    // EN: message : short text displayed under the bar, e.g. "Compiling...".
    // FR: message  : texte court affiché sous la barre, ex: "Compiling..."
    /**
     * @brief EN: Current lifecycle state; unknown values are coerced to "queued".
     *        FR: État courant du cycle de vie ; les valeurs inconnues sont ramenées à "queued".
     */
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY statusChanged)
    /**
     * @brief EN: Completion percentage, always clamped to the 0-100 range.
     *        FR: Pourcentage d'avancement, toujours borné à l'intervalle 0-100.
     */
    Q_PROPERTY(int progress READ progress WRITE setProgress NOTIFY progressChanged)
    /**
     * @brief EN: Short status text shown under the progress bar, e.g. "Compiling...".
     *        FR: Texte de statut court affiché sous la barre de progression, ex. "Compiling...".
     */
    Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged)


public:
    /**
     * @brief EN: Creates a job with default values and a freshly generated UUID.
     *        FR: Crée un job avec ses valeurs par défaut et un UUID nouvellement généré.
     *
     * @param parent EN: Optional Qt parent; ownership follows the usual Qt parent-child rule.
     *               FR: Parent Qt optionnel ; la propriété suit la règle parent-enfant habituelle de Qt.
     */
    explicit BuildJob(QObject *parent = nullptr);

    /*
     * EN: fromJson / toJson: serialization for persistence (jobs.json).
     *     fromJson is a static factory that reads a QJsonObject
     *     and returns a BuildJob* ready to be added to the model.
     * FR: fromJson / toJson : sérialisation pour la persistance (jobs.json)
     *     fromJson est un constructeur statique qui lit un QJsonObject
     *     et retourne un BuildJob* prêt à être ajouté au modèle.
     */
    /**
     * @brief EN: Rebuilds a BuildJob from JSON, validating and clamping every field defensively.
     *        FR: Reconstruit un BuildJob depuis du JSON en validant et bornant chaque champ de façon défensive.
     *
     * EN: Missing or malformed values fall back to safe defaults: an invalid UUID is regenerated,
     *     an empty name becomes "Untitled", unknown profiles/priorities/statuses are normalized,
     *     progress is clamped to 0-100 and lists are sanitized.
     * FR: Les valeurs absentes ou malformées retombent sur des défauts sûrs : un UUID invalide est
     *     régénéré, un nom vide devient "Untitled", les profils/priorités/statuts inconnus sont
     *     normalisés, la progression est bornée à 0-100 et les listes sont nettoyées.
     *
     * @param obj EN: JSON object previously produced by toJson(). / FR: Objet JSON précédemment produit par toJson().
     * @param parent EN: Optional Qt parent forwarded to the new BuildJob. / FR: Parent Qt optionnel transmis au nouveau BuildJob.
     * @return EN: A newly allocated BuildJob owned by the caller until it is added to a model. / FR: Un BuildJob alloué, possédé par l'appelant jusqu'à son ajout à un modèle.
     */
    static BuildJob* fromJson(const QJsonObject &obj, QObject *parent = nullptr);
    /**
     * @brief EN: Serializes the job into a JSON object suitable for jobs.json.
     *        FR: Sérialise le job dans un objet JSON destiné à jobs.json.
     *
     * @return EN: A JSON object containing every persisted field, including both target lists.
     *         FR: Un objet JSON contenant tous les champs persistés, y compris les deux listes de cibles.
     */
    QJsonObject      toJson() const;

    // EN: Checks that a status is known (used by deserialization).
    // FR: Vérifie qu'un statut est connu (utilisé par la désérialisation).
    /**
     * @brief EN: Tells whether a string is one of the six known lifecycle states.
     *        FR: Indique si une chaîne fait partie des six états de cycle de vie connus.
     *
     * @param status EN: Status string to test, typically read from a file. / FR: Chaîne de statut à tester, généralement lue depuis un fichier.
     * @return EN: true if the status is known, false otherwise. / FR: true si le statut est connu, sinon false.
     */
    static bool isKnownStatus(const QString &status);

    // EN: Replaces the generated UUID (de-duplication when loading a file).
    // FR: Remplace l'UUID généré (dédoublonnage lors du chargement d'un fichier).
    /**
     * @brief EN: Replaces the generated UUID with an existing one, used to avoid duplicates when loading.
     *        FR: Remplace l'UUID généré par un UUID existant, pour éviter les doublons au chargement.
     *
     * EN: Empty strings and malformed UUIDs are ignored, leaving the constructor-generated id intact.
     * FR: Les chaînes vides et les UUID malformés sont ignorés, laissant intact l'identifiant généré par le constructeur.
     *
     * @param id EN: UUID string to adopt. / FR: Chaîne UUID à adopter.
     */
    void assignId(const QString &id);

    // ── EN: Getters (read from QML or C++) ────────────────────────
    // ── FR: Getters (lecture depuis le QML ou le C++) ─────────────
    /** @brief EN: Returns the unique job UUID. / FR: Retourne l'UUID unique du job.
     *  @return EN: The UUID string. / FR: La chaîne UUID. */
    QString     id()            const { return m_id; }
    /** @brief EN: Returns the display name. / FR: Retourne le nom affiché.
     *  @return EN: The job name. / FR: Le nom du job. */
    QString     name()          const { return m_name; }
    /** @brief EN: Returns the plugin version string. / FR: Retourne la chaîne de version du plugin.
     *  @return EN: The version, e.g. "1.0". / FR: La version, ex. "1.0". */
    QString     version()       const { return m_version; }
    /** @brief EN: Returns the path to the .uplugin file. / FR: Retourne le chemin du fichier .uplugin.
     *  @return EN: The cleaned plugin path. / FR: Le chemin nettoyé du plugin. */
    QString     pluginPath()    const { return m_pluginPath; }
    /** @brief EN: Returns the artifact output folder. / FR: Retourne le dossier de sortie des artefacts.
     *  @return EN: The cleaned distribution path. / FR: Le chemin de distribution nettoyé. */
    QString     distPath()      const { return m_distPath; }
    /** @brief EN: Returns the list of UE versions to build. / FR: Retourne la liste des versions UE à compiler.
     *  @return EN: The sanitized version list. / FR: La liste nettoyée des versions. */
    QStringList ueVersions()    const { return m_ueVersions; }
    /** @brief EN: Returns the list of target platforms. / FR: Retourne la liste des plateformes cibles.
     *  @return EN: The sanitized platform list. / FR: La liste nettoyée des plateformes. */
    QStringList platforms()     const { return m_platforms; }
    /** @brief EN: Returns the build profile. / FR: Retourne le profil de build.
     *  @return EN: "Debug" or "Production". / FR: "Debug" ou "Production". */
    QString     buildProfile()  const { return m_buildProfile; }
    /** @brief EN: Returns the queue priority. / FR: Retourne la priorité dans la file.
     *  @return EN: "Normal", "High" or "Urgent". / FR: "Normal", "High" ou "Urgent". */
    QString     priority()      const { return m_priority; }
    /** @brief EN: Returns whether the FAB preset is enabled. / FR: Indique si le preset FAB est activé.
     *  @return EN: true when FAB is enabled. / FR: true lorsque FAB est activé. */
    bool        optFAB()        const { return m_optFAB; }
    /** @brief EN: Returns whether ZIP packaging is enabled. / FR: Indique si le packaging ZIP est activé.
     *  @return EN: true when a ZIP is produced. / FR: true lorsqu'un ZIP est produit. */
    bool        optZIP()        const { return m_optZIP; }
    /** @brief EN: Returns whether Intermediate is cleaned before building. / FR: Indique si Intermediate est nettoyé avant le build.
     *  @return EN: true when the Intermediate folder is removed. / FR: true lorsque le dossier Intermediate est supprimé. */
    bool        optCleanInter() const { return m_optCleanInter; }
    /** @brief EN: Returns whether Binaries is cleaned before building. / FR: Indique si Binaries est nettoyé avant le build.
     *  @return EN: true when the Binaries folder is removed. / FR: true lorsque le dossier Binaries est supprimé. */
    bool        optCleanBin()   const { return m_optCleanBin; }
    /** @brief EN: Returns whether the validation step is enabled. / FR: Indique si l'étape de validation est activée.
     *  @return EN: true when validation runs. / FR: true lorsque la validation s'exécute. */
    bool        optValidation() const { return m_optValidation; }
    /** @brief EN: Returns the current lifecycle status. / FR: Retourne l'état courant du cycle de vie.
     *  @return EN: One of the JobStatus constants. / FR: Une des constantes de JobStatus. */
    QString     status()        const { return m_status; }
    /** @brief EN: Returns the completion percentage. / FR: Retourne le pourcentage d'avancement.
     *  @return EN: A value between 0 and 100. / FR: Une valeur entre 0 et 100. */
    int         progress()      const { return m_progress; }
    /** @brief EN: Returns the short live status message. / FR: Retourne le court message de statut.
     *  @return EN: The message shown under the progress bar. / FR: Le message affiché sous la barre de progression. */
    QString     message()       const { return m_message; }

    // ── EN: Setters (each setter emits its signal → QML refreshes) ─
    // ── FR: Setters (chaque setter émet son signal → QML se rafraîchit) ─
    /**
     * @brief EN: Sets the name, trimmed and capped at 200 characters, then emits nameChanged().
     *        FR: Définit le nom, nettoyé et limité à 200 caractères, puis émet nameChanged().
     * @param v EN: New name; leading/trailing whitespace is removed. / FR: Nouveau nom ; les espaces de début et de fin sont retirés.
     */
    void setName         (const QString &v);
    /**
     * @brief EN: Sets the version, trimmed and capped at 64 characters, then emits versionChanged().
     *        FR: Définit la version, nettoyée et limitée à 64 caractères, puis émet versionChanged().
     * @param v EN: New version string. / FR: Nouvelle chaîne de version.
     */
    void setVersion      (const QString &v);
    /**
     * @brief EN: Sets the plugin path, trimmed, capped at 4096 chars and cleaned with QDir::cleanPath().
     *        FR: Définit le chemin du plugin, nettoyé, limité à 4096 caractères et normalisé via QDir::cleanPath().
     * @param v EN: Path to the .uplugin file; an empty string clears the value. / FR: Chemin du fichier .uplugin ; une chaîne vide efface la valeur.
     */
    void setPluginPath   (const QString &v);
    /**
     * @brief EN: Sets the output path, trimmed, capped at 4096 chars and cleaned with QDir::cleanPath().
     *        FR: Définit le chemin de sortie, nettoyé, limité à 4096 caractères et normalisé via QDir::cleanPath().
     * @param v EN: Output folder; an empty string clears the value. / FR: Dossier de sortie ; une chaîne vide efface la valeur.
     */
    void setDistPath     (const QString &v);
    /**
     * @brief EN: Sets the UE version list after trimming, de-duplicating and capping it at 32 entries.
     *        FR: Définit la liste des versions UE après nettoyage, déduplication et limitation à 32 entrées.
     * @param v EN: Raw version list. / FR: Liste brute des versions.
     */
    void setUeVersions   (const QStringList &v);
    /**
     * @brief EN: Sets the platform list after trimming, de-duplicating and capping it at 32 entries.
     *        FR: Définit la liste des plateformes après nettoyage, déduplication et limitation à 32 entrées.
     * @param v EN: Raw platform list. / FR: Liste brute des plateformes.
     */
    void setPlatforms    (const QStringList &v);
    /**
     * @brief EN: Sets the build profile; anything other than "Debug" becomes "Production".
     *        FR: Définit le profil de build ; toute valeur autre que "Debug" devient "Production".
     * @param v EN: Requested profile. / FR: Profil demandé.
     */
    void setBuildProfile (const QString &v);
    /**
     * @brief EN: Sets the priority; only "High" and "Urgent" are kept, anything else becomes "Normal".
     *        FR: Définit la priorité ; seules "High" et "Urgent" sont conservées, toute autre valeur devient "Normal".
     * @param v EN: Requested priority. / FR: Priorité demandée.
     */
    void setPriority     (const QString &v);
    /**
     * @brief EN: Sets the FAB preset; enabling it also forces ZIP, clean Intermediate and clean Binaries on.
     *        FR: Définit le preset FAB ; l'activer force aussi ZIP, le nettoyage d'Intermediate et celui de Binaries.
     * @param v EN: true to enable the preset. / FR: true pour activer le preset.
     */
    void setOptFAB       (bool v);
    /**
     * @brief EN: Enables or disables ZIP packaging and emits optZIPChanged() when the value changes.
     *        FR: Active ou désactive le packaging ZIP et émet optZIPChanged() lorsque la valeur change.
     * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
     */
    void setOptZIP       (bool v);
    /**
     * @brief EN: Enables or disables Intermediate cleanup and emits optCleanInterChanged() on change.
     *        FR: Active ou désactive le nettoyage d'Intermediate et émet optCleanInterChanged() en cas de changement.
     * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
     */
    void setOptCleanInter(bool v);
    /**
     * @brief EN: Enables or disables Binaries cleanup and emits optCleanBinChanged() on change.
     *        FR: Active ou désactive le nettoyage de Binaries et émet optCleanBinChanged() en cas de changement.
     * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
     */
    void setOptCleanBin  (bool v);
    /**
     * @brief EN: Enables or disables the validation step and emits optValidationChanged() on change.
     *        FR: Active ou désactive l'étape de validation et émet optValidationChanged() en cas de changement.
     * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
     */
    void setOptValidation(bool v);
    /**
     * @brief EN: Sets the lifecycle status; unknown strings fall back to "queued".
     *        FR: Définit l'état du cycle de vie ; les chaînes inconnues retombent sur "queued".
     * @param v EN: Requested status. / FR: Statut demandé.
     */
    void setStatus       (const QString &v);
    /**
     * @brief EN: Sets the completion percentage, clamped to 0-100, then emits progressChanged().
     *        FR: Définit le pourcentage d'avancement, borné à 0-100, puis émet progressChanged().
     * @param v EN: Requested progress value. / FR: Valeur d'avancement demandée.
     */
    void setProgress     (int v);
    /**
     * @brief EN: Sets the status message, truncated to 500 characters, then emits messageChanged().
     *        FR: Définit le message de statut, tronqué à 500 caractères, puis émet messageChanged().
     * @param v EN: New message text. / FR: Nouveau texte de message.
     */
    void setMessage      (const QString &v);

signals:
    /*
     * EN: These signals are emitted by the setters.
     *     Qt uses them to notify QML that a property changed,
     *     which triggers automatic re-rendering of the affected bindings.
     *     Example: if setStatus("building") is called, statusChanged() is emitted,
     *              and every { text: job.status } in QML updates.
     * FR: Ces signaux sont émis par les setters.
     *     Qt les utilise pour notifier le QML qu'une propriété a changé,
     *     ce qui déclenche le re-rendu automatique des bindings concernés.
     *     Ex : si setStatus("building") est appelé, statusChanged() est émis,
     *          et tous les { text: job.status } dans le QML se mettent à jour.
     */
    /** @brief EN: Emitted when the job name changes. / FR: Émis lorsque le nom du job change. */
    void nameChanged();
    /** @brief EN: Emitted when the plugin version changes. / FR: Émis lorsque la version du plugin change. */
    void versionChanged();
    /** @brief EN: Emitted when the plugin path changes. / FR: Émis lorsque le chemin du plugin change. */
    void pluginPathChanged();
    /** @brief EN: Emitted when the distribution path changes. / FR: Émis lorsque le chemin de distribution change. */
    void distPathChanged();
    /** @brief EN: Emitted when the UE version list changes. / FR: Émis lorsque la liste des versions UE change. */
    void ueVersionsChanged();
    /** @brief EN: Emitted when the platform list changes. / FR: Émis lorsque la liste des plateformes change. */
    void platformsChanged();
    /** @brief EN: Emitted when the build profile changes. / FR: Émis lorsque le profil de build change. */
    void buildProfileChanged();
    /** @brief EN: Emitted when the queue priority changes. / FR: Émis lorsque la priorité dans la file change. */
    void priorityChanged();
    /** @brief EN: Emitted when the FAB preset flag changes. / FR: Émis lorsque l'indicateur du preset FAB change. */
    void optFABChanged();
    /** @brief EN: Emitted when the ZIP packaging flag changes. / FR: Émis lorsque l'indicateur de packaging ZIP change. */
    void optZIPChanged();
    /** @brief EN: Emitted when the Intermediate cleanup flag changes. / FR: Émis lorsque l'indicateur de nettoyage d'Intermediate change. */
    void optCleanInterChanged();
    /** @brief EN: Emitted when the Binaries cleanup flag changes. / FR: Émis lorsque l'indicateur de nettoyage de Binaries change. */
    void optCleanBinChanged();
    /** @brief EN: Emitted when the validation flag changes. / FR: Émis lorsque l'indicateur de validation change. */
    void optValidationChanged();
    /** @brief EN: Emitted when the lifecycle status changes. / FR: Émis lorsque l'état du cycle de vie change. */
    void statusChanged();
    /** @brief EN: Emitted when the completion percentage changes. / FR: Émis lorsque le pourcentage d'avancement change. */
    void progressChanged();
    /** @brief EN: Emitted when the status message changes. / FR: Émis lorsque le message de statut change. */
    void messageChanged();

private:
    // ── EN: Member data ───────────────────────────────────────────
    // ── FR: Données membres ───────────────────────────────────────
    // EN: The values after { } are the defaults at creation.
    // FR: Les valeurs après { } sont les valeurs par défaut à la création
    QString     m_id;                       ///< EN: Unique identifier generated in the constructor via QUuid. / FR: Identifiant unique généré dans le constructeur via QUuid.
    QString     m_name;                     ///< EN: Display name; empty until set, replaced by "Untitled" when loading JSON. / FR: Nom affiché ; vide tant qu'il n'est pas défini, remplacé par "Untitled" au chargement JSON.
    QString     m_version       { "1.0" };  ///< EN: Plugin version string, default "1.0". / FR: Chaîne de version du plugin, "1.0" par défaut.
    QString     m_pluginPath;               ///< EN: Cleaned path to the .uplugin file. / FR: Chemin nettoyé du fichier .uplugin.
    QString     m_distPath;                 ///< EN: Cleaned output folder for packaged artifacts. / FR: Dossier de sortie nettoyé pour les artefacts packagés.
    QStringList m_ueVersions;               ///< EN: Sanitized list of UE versions to build. / FR: Liste nettoyée des versions UE à compiler.
    QStringList m_platforms;                ///< EN: Sanitized list of target platforms. / FR: Liste nettoyée des plateformes cibles.
    QString     m_buildProfile  { "Production" }; ///< EN: Build profile, "Production" by default. / FR: Profil de build, "Production" par défaut.
    QString     m_priority      { "Normal" };     ///< EN: Queue priority, "Normal" by default. / FR: Priorité dans la file, "Normal" par défaut.
    bool        m_optFAB        { false };        ///< EN: FAB preset flag, disabled by default. / FR: Indicateur du preset FAB, désactivé par défaut.
    bool        m_optZIP        { true };         ///< EN: ZIP packaging flag, enabled by default. / FR: Indicateur de packaging ZIP, activé par défaut.
    bool        m_optCleanInter { true };         ///< EN: Intermediate cleanup flag, enabled by default. / FR: Indicateur de nettoyage d'Intermediate, activé par défaut.
    bool        m_optCleanBin   { false };        ///< EN: Binaries cleanup flag, disabled by default. / FR: Indicateur de nettoyage de Binaries, désactivé par défaut.
    bool        m_optValidation { true };         ///< EN: Validation flag, enabled by default. / FR: Indicateur de validation, activé par défaut.
    QString     m_status        { JobStatus::Queued }; ///< EN: Lifecycle state, "queued" by default. / FR: État du cycle de vie, "queued" par défaut.
    int         m_progress      { 0 };            ///< EN: Completion percentage, 0 by default and always 0-100. / FR: Pourcentage d'avancement, 0 par défaut et toujours compris entre 0 et 100.
    QString     m_message       { "Waiting for worker" }; ///< EN: Status message, "Waiting for worker" by default. / FR: Message de statut, "Waiting for worker" par défaut.
};

#endif // BUILDJOB_H
