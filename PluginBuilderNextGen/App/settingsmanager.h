#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include "core/config/UnrealInstallRegistry.h"

#include <QObject>
#include <QString>
#include <QStringList>

/*
 * ════════════════════════════════════════════════════════════════════
 *  SettingsManager — Preferences persistantes
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Engine installations are no longer five hard-coded properties. They
 *      live in an UnrealInstallRegistry, so any version can be added at
 *      runtime -- UE 5.6, 5.7 and 5.8 were installed on the developer's
 *      machine and simply unreachable before, because the code only knew
 *      about 5.1 to 5.5.
 *
 *      The ubtPath51..ubtPath55 properties are kept as thin shims over the
 *      registry so the existing Settings dialog in App.qml keeps working
 *      unchanged while the QML catches up. They are deprecated: new code
 *      should use the registry API.
 *
 *  FR: Les installations d engine ne sont plus cinq proprietes codees en dur.
 *      Elles vivent dans un UnrealInstallRegistry, donc n importe quelle
 *      version peut etre ajoutee a l execution -- UE 5.6, 5.7 et 5.8 etaient
 *      installes sur la machine et simplement inatteignables, le code ne
 *      connaissant que 5.1 a 5.5.
 *
 *      Les proprietes ubtPath51..ubtPath55 sont conservees comme fines
 *      passerelles vers le registre, afin que le dialogue de reglages actuel
 *      d App.qml continue de fonctionner tel quel en attendant que le QML
 *      rattrape. Elles sont depreciees : le nouveau code doit passer par
 *      l API du registre.
 * ════════════════════════════════════════════════════════════════════
 */
/**
 * @class SettingsManager
 * @brief EN: Persisted preferences and the registry of Unreal Engine installations.
 *        FR: Préférences persistantes et registre des installations d'Unreal Engine.
 *
 * EN: Exposed to QML as "settingsManager". Every setter saves through QSettings immediately,
 *     and the engine registry is serialized as one compact JSON value.
 * FR: Exposé au QML sous "settingsManager". Chaque setter sauvegarde immédiatement via
 *     QSettings, et le registre des engines est sérialisé en une seule valeur JSON compacte.
 */
class SettingsManager : public QObject
{
    Q_OBJECT

    // ── EN: Deprecated compatibility shims / FR: Passerelles de compatibilité dépréciées ──
    // EN: Backed by the registry; kept so the current QML keeps working.
    // FR: Adossées au registre ; conservées pour que le QML actuel continue de fonctionner.
    Q_PROPERTY(QString ubtPath51 READ ubtPath51 WRITE setUbtPath51 NOTIFY ubtPath51Changed) ///< EN: Legacy UE 5.1 engine path. / FR: Chemin d'engine UE 5.1 historique.
    Q_PROPERTY(QString ubtPath52 READ ubtPath52 WRITE setUbtPath52 NOTIFY ubtPath52Changed) ///< EN: Legacy UE 5.2 engine path. / FR: Chemin d'engine UE 5.2 historique.
    Q_PROPERTY(QString ubtPath53 READ ubtPath53 WRITE setUbtPath53 NOTIFY ubtPath53Changed) ///< EN: Legacy UE 5.3 engine path. / FR: Chemin d'engine UE 5.3 historique.
    Q_PROPERTY(QString ubtPath54 READ ubtPath54 WRITE setUbtPath54 NOTIFY ubtPath54Changed) ///< EN: Legacy UE 5.4 engine path. / FR: Chemin d'engine UE 5.4 historique.
    Q_PROPERTY(QString ubtPath55 READ ubtPath55 WRITE setUbtPath55 NOTIFY ubtPath55Changed) ///< EN: Legacy UE 5.5 engine path. / FR: Chemin d'engine UE 5.5 historique.

    Q_PROPERTY(QString defaultDistPath READ defaultDistPath WRITE setDefaultDistPath NOTIFY defaultDistPathChanged) ///< EN: Default output folder for new jobs. / FR: Dossier de sortie par défaut des nouveaux jobs.

    /**
     * @brief EN: How many builds may run at the same time.
     *        FR: Combien de builds peuvent tourner en même temps.
     *
     * EN: 2 by default: UAT already saturates several cores, so beyond two or
     *     three concurrent builds the gain collapses under disk and RAM
     *     contention.
     * FR: 2 par defaut : UAT sature deja plusieurs coeurs, donc au-dela de deux ou
     *     trois builds simultanes le gain s effondre sous la contention disque et RAM.
     */
    Q_PROPERTY(int maxParallelJobs READ maxParallelJobs WRITE setMaxParallelJobs NOTIFY maxParallelJobsChanged)

    Q_PROPERTY(bool checkUpdatesOnStartup READ checkUpdatesOnStartup WRITE setCheckUpdatesOnStartup NOTIFY checkUpdatesOnStartupChanged) ///< EN: Check GitHub for a newer release at startup. / FR: Vérifie sur GitHub une version plus récente au démarrage.

    /**
     * @brief EN: Where build logs are written; empty means the default.
     *        FR: Où sont écrits les journaux de build ; vide signifie le défaut.
     *
     * EN: Empty is stored rather than the resolved path so that the default
     *     keeps following the platform. Writing an absolute path in would
     *     freeze today's AppData location into the settings file forever.
     * FR: On stocke vide plutot que le chemin resolu, pour que le defaut continue de
     *     suivre la plateforme. Ecrire un chemin absolu figerait l emplacement AppData
     *     du jour dans le fichier de reglages pour toujours.
     */
    Q_PROPERTY(QString logsPath READ logsPath WRITE setLogsPath NOTIFY logsPathChanged)

    //! EN: True while an engine detection is running. / FR: Vrai pendant qu'une détection d'engine est en cours.
    Q_PROPERTY(bool detecting READ isDetecting NOTIFY detectingChanged)

    //! EN: Versions that can be selected for a build, newest last. / FR: Versions sélectionnables pour un build, la plus récente en dernier.
    Q_PROPERTY(QStringList availableUeVersions READ availableUeVersions NOTIFY unrealInstallsChanged)

public:
    /**
     * @brief EN: Loads the settings and, on a first run, detects installed engines.
     *        FR: Charge les réglages et, au premier lancement, détecte les engines installés.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit SettingsManager(QObject *parent = nullptr);

    // ── EN: Engine installations / FR: Installations d'engine ─────

    /// @brief EN: Returns the engine registry, owned by this manager. / FR: Retourne le registre des engines, possédé par ce gestionnaire.
    pb::UnrealInstallRegistry* registry() { return &m_registry; }
    //! EN: Engine root for @a ueVersion, or empty when not configured. / FR: Racine d'engine pour @a ueVersion, ou vide si non configurée.
    Q_INVOKABLE QString enginePathForVersion(const QString &ueVersion) const;

    /// @brief EN: True when the version has a non-empty engine path. / FR: Vrai lorsque la version possède un chemin d'engine non vide.
    Q_INVOKABLE bool isVersionConfigured(const QString &ueVersion) const;

    //! EN: Version labels that are usable and not obsolete. / FR: Libellés de version utilisables et non obsolètes.
    QStringList availableUeVersions() const;

    //! EN: Display names paired with availableUeVersions(), for the UI. / FR: Noms affichés, alignés sur availableUeVersions(), pour l'UI.
    Q_INVOKABLE QStringList availableUeDisplayNames() const;

    /// @brief EN: Adds or updates an engine installation; returns true when the registry changed. / FR: Ajoute ou met à jour une installation d'engine ; retourne true si le registre a changé.
    Q_INVOKABLE bool addUnrealInstall(const QString &version, const QString &enginePath);
    /// @brief EN: Removes an engine installation; returns true when it existed. / FR: Retire une installation d'engine ; retourne true si elle existait.
    Q_INVOKABLE bool removeUnrealInstall(const QString &version);
    /// @brief EN: Marks an installation obsolete so it is hidden from new builds. / FR: Marque une installation obsolète pour la masquer des nouveaux builds.
    Q_INVOKABLE bool setUnrealInstallObsolete(const QString &version, bool obsolete);

    /**
     * @brief EN: Picks an engine folder and registers it.
     *        FR: Choisit un dossier d'engine et l'enregistre.
     *
     * EN: The version is derived from the folder name when possible, so a user
     *     choosing ".../UE_5.7" does not have to type "5.7" as well.
     * FR: La version est deduite du nom de dossier quand c'est possible, pour qu'un
     *     utilisateur choisissant ".../UE_5.7" n'ait pas a saisir "5.7" en plus.
     */
    Q_INVOKABLE void browseUnrealInstall();

    /**
     * @brief EN: Finds engines already installed and adds the missing ones.
     *        FR: Trouve les engines déjà installés et ajoute ceux qui manquent.
     * @return EN: How many installations were added. / FR: Combien d'installations ont été ajoutées.
     */
    Q_INVOKABLE int detectUnrealInstalls();

    /**
     * @brief EN: Detects engines while the interface shows it is working.
     *        FR: Détecte les engines pendant que l'interface montre qu'elle travaille.
     *
     * EN: detectUnrealInstalls() reads the registry and Epic's manifest and
     *     then walks the folders it finds, which is quick but not instant. Run
     *     straight from a click it blocks the event loop, so the button never
     *     repaints and the versions appear as if by magic -- with nothing to
     *     tell a slow machine from a broken button.
     * FR: detectUnrealInstalls() lit le registre et le manifeste d Epic puis
     *     parcourt les dossiers trouves : c est rapide, pas instantane. Lance
     *     directement depuis un clic, cela bloque la boucle d evenements, si
     *     bien que le bouton ne se redessine jamais et que les versions
     *     apparaissent comme par magie -- sans rien pour distinguer une machine
     *     lente d un bouton casse.
     *
     * EN: This raises `detecting`, lets the interface paint, then does the work. The busy
     *     state is held briefly afterwards: a detection that finishes in five milliseconds
     *     would otherwise flash and read as a glitch.
     * FR: Ceci leve `detecting`, laisse l interface se peindre, puis travaille.
     *     L etat occupe est ensuite maintenu un instant : une detection bouclee
     *     en cinq millisecondes clignoterait et passerait pour un raté.
     */
    Q_INVOKABLE void detectUnrealInstallsAsync();

    //! EN: Picks the logs folder. Does nothing when the dialog is cancelled. / FR: Choisit le dossier des journaux. Ne fait rien si le dialogue est annulé.
    Q_INVOKABLE void browseLogsPath();

    //! EN: Puts the logs back in the default location. / FR: Remet les journaux à l'emplacement par défaut.
    Q_INVOKABLE void resetLogsPath();

    //! EN: The folder logs are actually written to, default resolved. / FR: Le dossier où les journaux sont réellement écrits, défaut résolu.
    Q_INVOKABLE QString effectiveLogsPath() const;

    /// @brief EN: True while a detection is in flight. / FR: Vrai pendant qu'une détection est en cours.
    bool isDetecting() const { return m_detecting; }

    // ── EN: Lifecycle / FR: Cycle de vie ───────────────────────────
    /// @brief EN: Writes every preference to QSettings. / FR: Écrit toutes les préférences dans QSettings.
    Q_INVOKABLE void save();
    /// @brief EN: Reads QSettings, migrating the legacy layout when needed. / FR: Lit QSettings, en migrant l'ancienne disposition si besoin.
    Q_INVOKABLE void load();
    /// @brief EN: Clears QSettings, resets the members and re-detects engines. / FR: Efface QSettings, réinitialise les membres et relance la détection des engines.
    Q_INVOKABLE void reset();

    // ── EN: Deprecated shims / FR: Passerelles dépréciées ─────────
    //! @deprecated EN: Use enginePathForVersion(). / FR: Utiliser enginePathForVersion().
    Q_INVOKABLE QString ubtPathForVersion(const QString &ueVersion) const;
    //! @deprecated EN: Use browseUnrealInstall(). / FR: Utiliser browseUnrealInstall().
    Q_INVOKABLE void browseUbtPath(const QString &ueVersion);
    Q_INVOKABLE void browseDefaultDistPath(); ///< EN: Picks the default output folder. / FR: Choisit le dossier de sortie par défaut.

    QString ubtPath51() const;    void setUbtPath51(const QString &v); ///< EN: Legacy UE 5.1 accessors. / FR: Accesseurs historiques UE 5.1.
    QString ubtPath52() const;    void setUbtPath52(const QString &v); ///< EN: Legacy UE 5.2 accessors. / FR: Accesseurs historiques UE 5.2.
    QString ubtPath53() const;    void setUbtPath53(const QString &v); ///< EN: Legacy UE 5.3 accessors. / FR: Accesseurs historiques UE 5.3.
    QString ubtPath54() const;    void setUbtPath54(const QString &v); ///< EN: Legacy UE 5.4 accessors. / FR: Accesseurs historiques UE 5.4.
    QString ubtPath55() const;    void setUbtPath55(const QString &v); ///< EN: Legacy UE 5.5 accessors. / FR: Accesseurs historiques UE 5.5.

    QString defaultDistPath()       const;   void setDefaultDistPath(const QString &v); ///< EN: Default output folder accessors. / FR: Accesseurs du dossier de sortie par défaut.
    QString logsPath()              const;   void setLogsPath(const QString &v);        ///< EN: Configured logs folder accessors. / FR: Accesseurs du dossier de journaux configuré.
    int     maxParallelJobs()       const;   void setMaxParallelJobs(int v);            ///< EN: Parallelism accessors, clamped to 1..8. / FR: Accesseurs du parallélisme, borné à 1..8.
    bool    checkUpdatesOnStartup() const;   void setCheckUpdatesOnStartup(bool v);     ///< EN: Startup update check accessors. / FR: Accesseurs de la vérification de mise à jour au démarrage.

signals:
    void ubtPath51Changed(); ///< EN: Legacy UE 5.1 path changed. / FR: Le chemin historique UE 5.1 a changé.
    void ubtPath52Changed(); ///< EN: Legacy UE 5.2 path changed. / FR: Le chemin historique UE 5.2 a changé.
    void ubtPath53Changed(); ///< EN: Legacy UE 5.3 path changed. / FR: Le chemin historique UE 5.3 a changé.
    void ubtPath54Changed(); ///< EN: Legacy UE 5.4 path changed. / FR: Le chemin historique UE 5.4 a changé.
    void ubtPath55Changed(); ///< EN: Legacy UE 5.5 path changed. / FR: Le chemin historique UE 5.5 a changé.
    void defaultDistPathChanged(); ///< EN: The default output folder changed. / FR: Le dossier de sortie par défaut a changé.
    void logsPathChanged();        ///< EN: The logs folder changed. / FR: Le dossier des journaux a changé.
    void detectingChanged();       ///< EN: A detection started or ended. / FR: Une détection a démarré ou s'est terminée.

    //! EN: Emitted once a detection started by detectUnrealInstallsAsync() ends. / FR: Émis lorsqu'une détection lancée par detectUnrealInstallsAsync() se termine.
    void detectionFinished(int added);
    void maxParallelJobsChanged();     ///< EN: The parallelism setting changed. / FR: Le réglage de parallélisme a changé.
    void checkUpdatesOnStartupChanged(); ///< EN: The startup update check setting changed. / FR: Le réglage de vérification au démarrage a changé.

    //! EN: Emitted whenever the set of engine installations changes. / FR: Émis dès que l'ensemble des installations d'engine change.
    void unrealInstallsChanged();

    void ubtPathPicked(const QString &ueVersion, const QString &path); ///< EN: A folder was picked for a version. / FR: Un dossier a été choisi pour une version.

private:
    //! EN: Emit the shim signal matching @a version, if there is one. / FR: Émet le signal de passerelle correspondant à @a version, s'il existe.
    void emitLegacyShimSignal(const QString &version);

    pb::UnrealInstallRegistry m_registry; ///< EN: All known engine installations. / FR: Toutes les installations d'engine connues.

    QString m_defaultDistPath;            ///< EN: Default output folder, may be empty. / FR: Dossier de sortie par défaut, peut être vide.
    QString m_logsPath;      //!< EN: Empty means "use the default location". / FR: Vide signifie "utiliser l'emplacement par défaut".
    bool    m_detecting { false };         ///< EN: True while a detection runs. / FR: Vrai pendant qu'une détection tourne.
    int     m_maxParallelJobs       { 2 }; ///< EN: Allowed concurrent builds. / FR: Builds simultanés autorisés.
    bool    m_checkUpdatesOnStartup { true }; ///< EN: Check for updates at startup. / FR: Vérifier les mises à jour au démarrage.
};

#endif // SETTINGSMANAGER_H
