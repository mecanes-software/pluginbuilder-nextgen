#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <QVariantList>

/*
 * ════════════════════════════════════════════════════════════════════
 *  SettingsManager — Persistent application preferences
 * ════════════════════════════════════════════════════════════════════
 *
 * EN:
 *  Manages two kinds of data:
 *    1. The UBT paths per Unreal Engine version
 *       → used by BuildRunner to locate RunUBT.bat
 *    2. The general preferences (default output folder...)
 *
 *  PERSISTENCE:
 *    Uses QSettings, which writes to the Windows registry or to an .ini
 *    file depending on the OS. No JSON here, QSettings handles everything.
 *
 *  EXPOSED TO QML:
 *    engine.rootContext()->setContextProperty("settingsManager", settings);
 *
 *  USED IN QML BY:
 *    - The Settings dialog (App.qml) → reads/writes the UBT paths
 *    - The "UBT ready" badges in the topbar → isVersionConfigured()
 *
 *  USED IN C++ BY:
 *    - BuildRunner → ubtPathForVersion("5.3") to build the command line
 *    - BuildQueue  → defaultDistPath() when the user did not specify one
 *
 * FR:
 *  Gère deux types de données :
 *    1. Les chemins UBT par version d'Unreal Engine
 *       → Utilisés par BuildRunner pour savoir où trouver RunUBT.bat
 *    2. Les préférences générales (dossier de sortie par défaut...)
 *
 *  PERSISTANCE :
 *    Utilise QSettings, qui écrit dans le registre Windows ou un fichier
 *    .ini selon l'OS. Pas de JSON ici, QSettings gère tout.
 *
 *  EXPOSÉ AU QML :
 *    engine.rootContext()->setContextProperty("settingsManager", settings);
 *
 *  UTILISÉ DANS LE QML PAR :
 *    - Le dialog Settings (App.qml) → lit/écrit les chemins UBT
 *    - Les badges "UBT ready" dans la topbar → isVersionConfigured()
 *
 *  UTILISÉ EN C++ PAR :
 *    - BuildRunner → ubtPathForVersion("5.3") pour construire la commande
 *    - BuildQueue  → defaultDistPath() si l'utilisateur n'en a pas spécifié
 * ════════════════════════════════════════════════════════════════════
 */


/**
 * @class SettingsManager
 * @brief EN: Persistent application preferences, exposed to QML as `settingsManager`.
 *        FR: Préférences persistantes de l'application, exposées au QML sous
 *        `settingsManager`.
 *
 * EN: Owns two families of data: the UnrealBuildTool path for each supported Unreal
 *     Engine version (used by BuildRunner to locate RunUBT.bat), and a few general
 *     preferences such as the default distribution folder. Storage is delegated to
 *     QSettings, so the backend is the Windows registry, an INI file or a plist
 *     depending on the platform; there is no JSON file of our own.
 * FR: Gère deux familles de données : le chemin d'UnrealBuildTool pour chaque version
 *     d'Unreal Engine supportée (utilisé par BuildRunner pour localiser RunUBT.bat),
 *     et quelques préférences générales comme le dossier de distribution par défaut.
 *     Le stockage est délégué à QSettings : le backend est donc le registre Windows,
 *     un fichier INI ou un plist selon la plateforme ; aucun fichier JSON propre.
 *
 * EN: The API is deliberately both property-based (one Q_PROPERTY per version for QML
 *     bindings) and map-based (m_ubtPaths for generic C++ code such as auto-detection
 *     and BuildRunner). Every mutation calls save(), so the preferences survive a
 *     crash without an explicit commit from the UI.
 * FR: L'API est volontairement à la fois orientée propriétés (une Q_PROPERTY par
 *     version pour les bindings QML) et orientée map (m_ubtPaths pour le code C++
 *     générique comme l'auto-détection et BuildRunner). Chaque mutation appelle save(),
 *     les préférences survivent donc à un crash sans validation explicite de l'UI.
 *
 * EN: Legacy compatibility: older releases stored a JSON document under the
 *     `unreal/installs` key. load() reads it as a fallback and save() rewrites it, so
 *     an old installation and a new one can share the same settings.
 * FR: Compatibilité héritée : les anciennes versions stockaient un document JSON sous
 *     la clé `unreal/installs`. load() le lit en secours et save() le réécrit, une
 *     ancienne installation et une nouvelle peuvent donc partager les mêmes réglages.
 */
class SettingsManager : public QObject
{
    Q_OBJECT

    /*
     * EN: One Q_PROPERTY per UE version.
     *     The Settings dialog in App.qml binds directly:
     *       text: settingsManager.ubtPath53
     *       onTextChanged: settingsManager.ubtPath53 = text
     *
     *     Each setter calls save() automatically.
     * FR: Un Q_PROPERTY par version UE.
     * Le dialog Settings dans App.qml bind directement :
     *   text: settingsManager.ubtPath53
     *   onTextChanged: settingsManager.ubtPath53 = text
     *
     * Chaque setter appelle save() automatiquement.
     */
    /**
     * @brief EN: UBT path for UE 5.1, bound directly by the settings dialog.
     *        FR: Chemin UBT pour UE 5.1, lié directement par le dialogue de réglages.
     */
    Q_PROPERTY(QString ubtPath51 READ ubtPath51 WRITE setUbtPath51 NOTIFY ubtPath51Changed)
    /**
     * @brief EN: UBT path for UE 5.2. / FR: Chemin UBT pour UE 5.2.
     */
    Q_PROPERTY(QString ubtPath52 READ ubtPath52 WRITE setUbtPath52 NOTIFY ubtPath52Changed)
    /**
     * @brief EN: UBT path for UE 5.3. / FR: Chemin UBT pour UE 5.3.
     */
    Q_PROPERTY(QString ubtPath53 READ ubtPath53 WRITE setUbtPath53 NOTIFY ubtPath53Changed)
    /**
     * @brief EN: UBT path for UE 5.4. / FR: Chemin UBT pour UE 5.4.
     */
    Q_PROPERTY(QString ubtPath54 READ ubtPath54 WRITE setUbtPath54 NOTIFY ubtPath54Changed)
    /**
     * @brief EN: UBT path for UE 5.5. / FR: Chemin UBT pour UE 5.5.
     */
    Q_PROPERTY(QString ubtPath55 READ ubtPath55 WRITE setUbtPath55 NOTIFY ubtPath55Changed)
    /**
     * @brief EN: UBT path for UE 5.6. / FR: Chemin UBT pour UE 5.6.
     */
    Q_PROPERTY(QString ubtPath56 READ ubtPath56 WRITE setUbtPath56 NOTIFY ubtPath56Changed)
    /**
     * @brief EN: UBT path for UE 5.7. / FR: Chemin UBT pour UE 5.7.
     */
    Q_PROPERTY(QString ubtPath57 READ ubtPath57 WRITE setUbtPath57 NOTIFY ubtPath57Changed)
    /**
     * @brief EN: UBT path for UE 5.8. / FR: Chemin UBT pour UE 5.8.
     */
    Q_PROPERTY(QString ubtPath58 READ ubtPath58 WRITE setUbtPath58 NOTIFY ubtPath58Changed)

    /*
     * EN: Default output folder.
     *     Pre-fills the "Distribution folder" field when the user creates a
     *     new job without specifying one.
     * FR: Dossier de sortie par défaut.
     * Pré-remplit le champ "Distribution folder" quand l'utilisateur
     * crée un nouveau job sans en spécifier un.
     */
    /**
     * @brief EN: Default distribution folder used to pre-fill new jobs.
     *        FR: Dossier de distribution par défaut utilisé pour pré-remplir les
     *        nouveaux jobs.
     *
     * EN: Empty means "let the job dialog decide"; BuildQueue falls back to
     *     defaultDistPath() only when the user left the field untouched.
     * FR: Vide signifie "laisser le dialogue du job décider" ; BuildQueue ne se rabat
     *     sur defaultDistPath() que si l'utilisateur n'a pas touché au champ.
     */
    Q_PROPERTY(QString defaultDistPath READ defaultDistPath WRITE setDefaultDistPath NOTIFY defaultDistPathChanged)

    /**
     * @brief EN: Whether the update check runs automatically at startup.
     *        FR: Indique si la vérification des mises à jour se lance au démarrage.
     *
     * EN: Persisted under `general/checkUpdatesOnStartup` and defaults to true.
     * FR: Persisté sous `general/checkUpdatesOnStartup` et vaut true par défaut.
     */
    Q_PROPERTY(bool checkUpdatesOnStartup READ checkUpdatesOnStartup WRITE setCheckUpdatesOnStartup NOTIFY checkUpdatesOnStartupChanged)

    // EN: Incremented on every path change: lets QML Repeaters refresh the dynamically built rows.
    // FR: Incrémenté à chaque modification des chemins : permet aux Repeater QML
    //     de rafraîchir les lignes construites dynamiquement.
    /**
     * @brief EN: Monotonic counter bumped on every settings change.
     *        FR: Compteur monotone incrémenté à chaque changement de réglages.
     *
     * EN: QML Repeaters cannot observe a QMap, so they bind to `revision` (or to
     *     `supportedVersions` / `configuredVersions`, which notify the same signal) to
     *     rebuild dynamically created rows.
     * FR: Les Repeater QML ne peuvent pas observer une QMap ; ils se lient donc à
     *     `revision` (ou à `supportedVersions` / `configuredVersions`, qui notifient
     *     le même signal) pour reconstruire les lignes créées dynamiquement.
     */
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    /**
     * @brief EN: Sorted list of every version the UI should offer (base list plus any
     *        extra configured version).
     *        FR: Liste triée de toutes les versions que l'UI doit proposer (liste de
     *        base plus toute version configurée supplémentaire).
     */
    Q_PROPERTY(QStringList supportedVersions READ supportedUeVersions NOTIFY revisionChanged)
    /**
     * @brief EN: Sorted list of versions that actually have a path configured.
     *        FR: Liste triée des versions qui ont réellement un chemin configuré.
     */
    Q_PROPERTY(QStringList configuredVersions READ configuredVersions NOTIFY revisionChanged)


public:
    /**
     * @brief EN: Creates the manager and immediately loads persisted settings.
     *        FR: Crée le gestionnaire et charge immédiatement les réglages persistés.
     *
     * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
     */
    explicit SettingsManager(QObject *parent = nullptr);

    /**
     * @brief EN: Returns the stored UBT path for a given UE version, or an empty
     *        string when that version is not configured.
     *        FR: Retourne le chemin UBT stocké pour une version UE donnée, ou une
     *        chaîne vide si cette version n'est pas configurée.
     *
     * EN: Primary entry point for BuildRunner, which converts a job's "5.3" tag into
     *     the actual executable path. The value is returned as stored (no existence
     *     check); use isVersionConfigured() before launching a build.
     * FR: Point d'entrée principal pour BuildRunner, qui convertit l'étiquette "5.3"
     *     d'un job en chemin réel de l'exécutable. La valeur est renvoyée telle que
     *     stockée (sans test d'existence) ; utilisez isVersionConfigured() avant de
     *     lancer un build.
     *
     * @param ueVersion EN: Version tag such as "5.3". / FR: Étiquette de version comme "5.3".
     * @return EN: The path, possibly empty. / FR: Le chemin, éventuellement vide.
     */
    /*
     * EN: ubtPathForVersion — entry point for BuildRunner.
     *     Converts "5.3" → the path stored internally.
     *     If the version is not configured, returns "".
     *     BuildRunner must check with isVersionConfigured() before calling.
     *
     *     Ex: ubtPathForVersion("5.3") → "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     * FR: ubtPathForVersion : point d'entrée pour BuildRunner.
     * Convertit "5.3" → le chemin stocké en interne.
     * Si la version n'est pas configurée, retourne "".
     * BuildRunner doit vérifier avec isVersionConfigured() avant d'appeler.
     *
     * Ex: ubtPathForVersion("5.3") → "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     */
    Q_INVOKABLE QString ubtPathForVersion  (const QString &ueVersion) const;

    /**
     * @brief EN: Tells whether a usable UBT executable is configured for a version.
     *        FR: Indique si un exécutable UBT utilisable est configuré pour une version.
     *
     * EN: Stricter than "non-empty": the path must also exist on disk as a file, so a
     *     moved or unmounted engine correctly reports as not configured.
     * FR: Plus strict que "non vide" : le chemin doit aussi exister sur le disque en
     *     tant que fichier, un moteur déplacé ou démonté est donc correctement signalé
     *     comme non configuré.
     *
     * @param ueVersion EN: Version tag. / FR: Étiquette de version.
     * @return EN: true when the path is set and points to an existing file.
     *         FR: true si le chemin est défini et pointe vers un fichier existant.
     */
    /*
     * EN: isVersionConfigured — returns true if a path is defined for this version.
     *     Used by the "UBT ready" badge in the topbar and to validate that a
     *     build can be launched on a given version.
     * FR: isVersionConfigured : retourne true si un chemin est défini pour cette version.
     * Utilisé par le badge "UBT ready" dans la topbar et pour valider
     * qu'on peut lancer un build sur une version donnée.
     */
    Q_INVOKABLE bool    isVersionConfigured(const QString &ueVersion) const;

    /**
     * @brief EN: Returns the versions the UI must offer, sorted numerically.
     *        FR: Retourne les versions que l'UI doit proposer, triées numériquement.
     *
     * EN: Union of the fixed base list (5.1 to 5.8) and any extra version found in
     *     m_ubtPaths, so a manually added future engine still shows up in the dialog.
     * FR: Union de la liste de base fixe (5.1 à 5.8) et de toute version supplémentaire
     *     présente dans m_ubtPaths, afin qu'un moteur futur ajouté à la main apparaisse
     *     tout de même dans le dialogue.
     *
     * @return EN: Sorted, duplicate-free version list.
     *         FR: Liste de versions triée et sans doublon.
     */
    // EN: Unique list of supported versions, used by QML to generate the chips and the Unreal Engine dialog rows.
    // FR: Liste unique des versions supportées, utilisée par le QML pour générer
    //     les chips et les lignes du dialogue Unreal Engine.
    Q_INVOKABLE QStringList supportedUeVersions() const;

    /**
     * @brief EN: Scans the machine for installed Unreal Engine builds.
     *        FR: Scanne la machine à la recherche de builds Unreal Engine installés.
     *
     * EN: Three sources are merged: the Epic Games registry keys (HKLM/HKCU, including
     *     the WOW6432Node view), the launcher manifests under
     *     C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests, and the usual install
     *     roots (Program Files, D:/Epic Games, ...). Only engines whose UBT executable
     *     really exists are kept, and each version appears once.
     * FR: Trois sources sont fusionnées : les clés de registre Epic Games (HKLM/HKCU,
     *     vue WOW6432Node incluse), les manifests du launcher sous
     *     C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests, et les racines
     *     d'installation usuelles (Program Files, D:/Epic Games, ...). Seuls les
     *     moteurs dont l'exécutable UBT existe réellement sont conservés, et chaque
     *     version n'apparaît qu'une fois.
     *
     * @return EN: One map per engine with keys `version`, `installPath`, `ubtPath`
     *             and `configured`.
     *         FR: Une map par moteur avec les clés `version`, `installPath`, `ubtPath`
     *             et `configured`.
     */
    // EN: Detects UE installations (Epic registry, launcher manifests, common folders).
    //     Each entry contains version, installPath, ubtPath and configured.
    // FR: Détecte les installations UE (registre Epic, manifests du launcher,
    //     dossiers courants). Chaque entrée contient version, installPath,
    //     ubtPath et configured.
    Q_INVOKABLE QVariantList detectedEngines() const;

    /**
     * @brief EN: Fills every missing or invalid UBT path from the detected engines.
     *        FR: Remplit chaque chemin UBT manquant ou invalide depuis les moteurs
     *        détectés.
     *
     * EN: Existing valid user choices are never overwritten; only empty paths or paths
     *     whose file disappeared are replaced. A single save() is performed at the end,
     *     then the affected properties and the revision counter are notified.
     * FR: Les choix valides de l'utilisateur ne sont jamais écrasés ; seuls les chemins
     *     vides ou dont le fichier a disparu sont remplacés. Un seul save() est effectué
     *     à la fin, puis les propriétés concernées et le compteur de révision sont
     *     notifiés.
     *
     * @return EN: Number of paths that were actually (re)configured.
     *         FR: Nombre de chemins réellement (re)configurés.
     */
    // EN: Automatically fills missing/invalid UBT paths from the detected installations.
    //     Returns the number of configured paths.
    // FR: Remplit automatiquement les chemins UBT manquants/invalides à partir
    //     des installations détectées. Retourne le nombre de chemins configurés.
    Q_INVOKABLE int autoCompleteUbtPaths();

    /**
     * @brief EN: Returns only the versions whose stored path is non-empty, sorted.
     *        FR: Retourne uniquement les versions dont le chemin stocké est non vide,
     *        triées.
     *
     * EN: Softer than isVersionConfigured(): no disk access, so it is cheap enough to
     *     call from a QML binding.
     * FR: Plus permissif que isVersionConfigured() : aucun accès disque, l'appel reste
     *     donc assez léger pour un binding QML.
     *
     * @return EN: Sorted list of configured version tags.
     *         FR: Liste triée des étiquettes de version configurées.
     */
    // EN: Versions that actually have a configured path (non-empty).
    // FR: Versions ayant réellement un chemin configuré (non vide).
    Q_INVOKABLE QStringList configuredVersions() const;

    /**
     * @brief EN: Forgets the configuration of one version (Delete button in the popup).
     *        FR: Oublie la configuration d'une version (bouton Delete du popup).
     *
     * EN: Removes the entry from the map, persists immediately (which also drops the
     *     QSettings key and the legacy JSON entry), then notifies QML.
     * FR: Retire l'entrée de la map, persiste immédiatement (ce qui supprime aussi la
     *     clé QSettings et l'entrée JSON héritée), puis notifie le QML.
     *
     * @param version EN: Version tag to remove; unknown tags are ignored.
     *                FR: Étiquette de version à retirer ; les étiquettes inconnues sont
     *                ignorées.
     */
    // EN: Removes the configuration of one version (Delete button in the popup).
    // FR: Supprime la configuration d'une version (bouton Delete du popup).
    Q_INVOKABLE void removeUbtPath(const QString &version);

    /**
     * @brief EN: Returns the current revision counter.
     *        FR: Retourne le compteur de révision courant.
     *
     * @return EN: Monotonic value, incremented by bumpRevision().
     *         FR: Valeur monotone, incrémentée par bumpRevision().
     */
    int revision() const { return m_revision; }

    /**
     * @brief EN: Writes every managed value to QSettings and flushes it.
     *        FR: Écrit toutes les valeurs gérées dans QSettings et synchronise.
     *
     * EN: Called automatically by every setter; can also be invoked from QML before a
     *     long operation. Orphaned keys are pruned so a removed version does not come
     *     back on the next load, and the legacy `unreal/installs` document is merged
     *     rather than overwritten.
     * FR: Appelé automatiquement par chaque setter ; peut aussi être invoqué depuis le
     *     QML avant une opération longue. Les clés orphelines sont élaguées pour qu'une
     *     version supprimée ne réapparaisse pas au chargement suivant, et le document
     *     hérité `unreal/installs` est fusionné plutôt qu'écrasé.
     */
    /*
     * EN: save / load / reset — preferences lifecycle management.
     *     save  : writes to QSettings (called automatically by the setters)
     *     load  : reads from QSettings (called in the constructor)
     *     reset : clears everything (Reset button in the Settings dialog)
     * FR: save / load / reset : gestion du cycle de vie des préférences.
     * save  : écrit dans QSettings (appelé automatiquement par les setters)
     * load  : lit depuis QSettings (appelé dans le constructeur)
     * reset : remet tout à vide (bouton Reset dans le dialog Settings)
     */
    Q_INVOKABLE void save ();
    /**
     * @brief EN: Reloads every value from QSettings, replacing the in-memory state.
     *        FR: Recharge toutes les valeurs depuis QSettings, en remplaçant l'état
     *        en mémoire.
     *
     * EN: Also migrates the legacy `unreal/installs` JSON when a version has no
     *     `ubt/pathXX` key yet, then notifies all properties and bumps the revision so
     *     an already-built QML view refreshes.
     * FR: Migre aussi le JSON hérité `unreal/installs` lorsqu'une version n'a pas encore
     *     de clé `ubt/pathXX`, puis notifie toutes les propriétés et incrémente la
     *     révision pour qu'une vue QML déjà construite se rafraîchisse.
     */
    Q_INVOKABLE void load ();
    /**
     * @brief EN: Clears the whole QSettings scope and restores defaults.
     *        FR: Efface tout le périmètre QSettings et restaure les valeurs par défaut.
     *
     * EN: Every path is dropped, defaultDistPath becomes empty and the startup update
     *     check returns to true; notifications are emitted like after load().
     * FR: Tous les chemins sont supprimés, defaultDistPath devient vide et la
     *     vérification des mises à jour au démarrage revient à true ; les notifications
     *     sont émises comme après load().
     */
    Q_INVOKABLE void reset();

    /**
     * @brief EN: Opens a native file picker to choose RunUBT for a version.
     *        FR: Ouvre un sélecteur de fichier natif pour choisir RunUBT d'une version.
     *
     * EN: Starts in the currently configured path, filters batch files, and stores the
     *     selection through setPath(). ubtPathPicked() is emitted so QML can update its
     *     display without a two-way binding. Cancelling changes nothing.
     * FR: Démarre dans le chemin actuellement configuré, filtre les fichiers batch et
     *     enregistre la sélection via setPath(). ubtPathPicked() est émis pour que le
     *     QML mette à jour son affichage sans binding bidirectionnel. Une annulation ne
     *     change rien.
     *
     * @param ueVersion EN: Version whose UBT is being chosen. / FR: Version dont on choisit l'UBT.
     */
    /*
     * EN: browseUbtPath / browseDefaultDistPath:
     *     Open a native QFileDialog to choose a path.
     *     Called by the "Browse" buttons in the Settings dialog.
     *     Emit ubtPathPicked() with the selected path, which QML can listen
     *     to in order to refresh the display.
     * FR: browseUbtPath / browseDefaultDistPath :
     * Ouvrent une QFileDialog native pour choisir un chemin.
     * Appelées par les boutons "Browse" dans le dialog Settings.
     * Émettent ubtPathPicked() avec le chemin sélectionné,
     * que le QML peut écouter pour mettre à jour l'affichage.
     */
    Q_INVOKABLE void browseUbtPath       (const QString &ueVersion);
    /**
     * @brief EN: Opens a native directory picker for the default distribution folder.
     *        FR: Ouvre un sélecteur de dossier natif pour le dossier de distribution
     *        par défaut.
     *
     * EN: Starts in the current value; a non-empty selection goes through
     *     setDefaultDistPath(), which saves and notifies. Cancelling is a no-op.
     * FR: Démarre sur la valeur courante ; une sélection non vide passe par
     *     setDefaultDistPath(), qui sauvegarde et notifie. Une annulation est sans effet.
     */
    Q_INVOKABLE void browseDefaultDistPath();

    // ── EN: Getters / Setters ─────────────────────────────────────
    // ── FR: Getters / Setters ─────────────────────────────────────
    // EN: Implemented in the .cpp; each setter calls save() and emits its signal.
    // FR: Implémentés dans le .cpp, chaque setter appelle save() et émet son signal
    /**
     * @brief EN: Thin accessors over m_ubtPaths, one pair per version, kept only so QML
     *        properties and NOTIFY signals can exist.
     *        FR: Accesseurs fins sur m_ubtPaths, une paire par version, présents
     *        uniquement pour permettre les propriétés QML et les signaux NOTIFY.
     *
     * EN: All eight setters funnel into setPath(), which deduplicates, saves, notifies
     *     and bumps the revision. The getters return an empty string for an unknown
     *     version because QMap::value() has a default-constructed fallback.
     * FR: Les huit setters convergent vers setPath(), qui déduplique, sauvegarde,
     *     notifie et incrémente la révision. Les getters retournent une chaîne vide
     *     pour une version inconnue, QMap::value() ayant un défaut construit.
     */
    QString ubtPath51() const;    void setUbtPath51(const QString &v); ///< EN: UE 5.1 accessors. / FR: Accesseurs UE 5.1.
    QString ubtPath52() const;    void setUbtPath52(const QString &v); ///< EN: UE 5.2 accessors. / FR: Accesseurs UE 5.2.
    QString ubtPath53() const;    void setUbtPath53(const QString &v); ///< EN: UE 5.3 accessors. / FR: Accesseurs UE 5.3.
    QString ubtPath54() const;    void setUbtPath54(const QString &v); ///< EN: UE 5.4 accessors. / FR: Accesseurs UE 5.4.
    QString ubtPath55() const;    void setUbtPath55(const QString &v); ///< EN: UE 5.5 accessors. / FR: Accesseurs UE 5.5.
    QString ubtPath56() const;    void setUbtPath56(const QString &v); ///< EN: UE 5.6 accessors. / FR: Accesseurs UE 5.6.
    QString ubtPath57() const;    void setUbtPath57(const QString &v); ///< EN: UE 5.7 accessors. / FR: Accesseurs UE 5.7.
    QString ubtPath58() const;    void setUbtPath58(const QString &v); ///< EN: UE 5.8 accessors. / FR: Accesseurs UE 5.8.
    /**
     * @brief EN: Accessors for the default distribution folder.
     *        FR: Accesseurs du dossier de distribution par défaut.
     */
    QString defaultDistPath()       const;   void setDefaultDistPath(const QString &v);
    /**
     * @brief EN: Accessors for the startup update-check flag.
     *        FR: Accesseurs du drapeau de vérification des mises à jour au démarrage.
     */
    bool    checkUpdatesOnStartup() const;   void setCheckUpdatesOnStartup(bool v);

signals:
    /**
     * @brief EN: One NOTIFY signal per version path, wired to its Q_PROPERTY.
     *        FR: Un signal NOTIFY par chemin de version, relié à sa Q_PROPERTY.
     *
     * EN: Emitted whenever the corresponding path changes, whether through the setter,
     *     load(), reset(), removeUbtPath() or autoCompleteUbtPaths().
     * FR: Émis dès que le chemin correspondant change, que ce soit via le setter,
     *     load(), reset(), removeUbtPath() ou autoCompleteUbtPaths().
     */
    void ubtPath51Changed(); ///< EN: ubtPath51 changed. / FR: ubtPath51 a changé.
    void ubtPath52Changed(); ///< EN: ubtPath52 changed. / FR: ubtPath52 a changé.
    void ubtPath53Changed(); ///< EN: ubtPath53 changed. / FR: ubtPath53 a changé.
    void ubtPath54Changed(); ///< EN: ubtPath54 changed. / FR: ubtPath54 a changé.
    void ubtPath55Changed(); ///< EN: ubtPath55 changed. / FR: ubtPath55 a changé.
    void ubtPath56Changed(); ///< EN: ubtPath56 changed. / FR: ubtPath56 a changé.
    void ubtPath57Changed(); ///< EN: ubtPath57 changed. / FR: ubtPath57 a changé.
    void ubtPath58Changed(); ///< EN: ubtPath58 changed. / FR: ubtPath58 a changé.
    /**
     * @brief EN: Emitted when the default distribution folder changes.
     *        FR: Émis quand le dossier de distribution par défaut change.
     */
    void defaultDistPathChanged();
    /**
     * @brief EN: Emitted when the startup update-check preference changes.
     *        FR: Émis quand la préférence de vérification des mises à jour change.
     */
    void checkUpdatesOnStartupChanged();
    /**
     * @brief EN: Emitted once per batch of settings changes, after the specific signals.
     *        FR: Émis une fois par lot de changements, après les signaux spécifiques.
     *
     * EN: QML uses it as a coarse "something changed, rebuild the list" notification.
     * FR: Le QML l'utilise comme notification grossière "quelque chose a changé,
     *     reconstruis la liste".
     */
    void revisionChanged();

    /**
     * @brief EN: Emitted after browseUbtPath() stored a new path.
     *        FR: Émis après que browseUbtPath() a enregistré un nouveau chemin.
     *
     * EN: Lets QML refresh the field it just asked the user to fill, without a
     *     two-way binding loop.
     * FR: Permet au QML de rafraîchir le champ que l'utilisateur vient de remplir, sans
     *     boucle de binding bidirectionnel.
     *
     * @param ueVersion EN: Version that was edited. / FR: Version qui a été éditée.
     * @param path      EN: Newly selected path. / FR: Chemin nouvellement choisi.
     */
    /*
     * EN: ubtPathPicked — emitted by browseUbtPath() when the user has selected
     *     a folder in the native dialog. QML listens to this signal to refresh
     *     the field display without a complex two-way binding.
     * FR: ubtPathPicked : émis par browseUbtPath() quand l'utilisateur
     * a sélectionné un dossier dans la boîte de dialogue native.
     * Le QML écoute ce signal pour mettre à jour l'affichage du champ
     * sans avoir à faire de binding bidirectionnel complexe.
     */
    void ubtPathPicked(const QString &ueVersion, const QString &path);

private:
    /// EN: Version tag ("5.1") to UBT executable path; the single source of truth for every accessor.
    /// FR: Étiquette de version ("5.1") vers chemin de l'exécutable UBT ; unique source de vérité pour tous les accesseurs.
    // EN: Internal map: "5.1" → path, "5.2" → path, etc. More convenient than one member per version for the generic methods.
    // FR: Map interne : "5.1" → chemin, "5.2" → chemin, etc. Plus pratique qu'un membre par version pour les méthodes génériques.
    QMap<QString, QString> m_ubtPaths;

    /// EN: Cached value of the `general/defaultDistPath` setting (may be empty).
    /// FR: Valeur en cache du réglage `general/defaultDistPath` (peut être vide).
    QString m_defaultDistPath;
    /// EN: Cached value of `general/checkUpdatesOnStartup`, true by default.
    /// FR: Valeur en cache de `general/checkUpdatesOnStartup`, true par défaut.
    bool    m_checkUpdatesOnStartup { true };
    /// EN: Change counter used as a coarse NOTIFY source for list-valued properties.
    /// FR: Compteur de changements utilisé comme source NOTIFY grossière pour les propriétés listes.
    int     m_revision { 0 };

    /**
     * @brief EN: Emits the NOTIFY signal matching a version tag.
     *        FR: Émet le signal NOTIFY correspondant à une étiquette de version.
     *
     * EN: Versions outside 5.1..5.8 have no dedicated property, so they only bump the
     *     revision; this is why m_ubtPaths can hold newer engines safely.
     * FR: Les versions hors 5.1..5.8 n'ont pas de propriété dédiée ; elles n'incrémentent
     *     donc que la révision, ce qui permet de stocker sans risque des moteurs plus récents.
     *
     * @param version EN: Version tag to advertise. / FR: Étiquette de version à annoncer.
     */
    void notifyVersionChanged(const QString &version);
    /**
     * @brief EN: Increments m_revision and emits revisionChanged().
     *        FR: Incrémente m_revision et émet revisionChanged().
     */
    void bumpRevision();
    /**
     * @brief EN: Single mutation point for m_ubtPaths: deduplicates, saves, notifies.
     *        FR: Point de mutation unique de m_ubtPaths : déduplique, sauvegarde, notifie.
     *
     * EN: Writing the same value twice is a no-op, which avoids a QSettings sync storm
     *     while the user edits a field character by character.
     * FR: Écrire deux fois la même valeur est sans effet, ce qui évite une tempête de
     *     synchronisations QSettings pendant que l'utilisateur édite un champ caractère
     *     par caractère.
     *
     * @param version EN: Version tag. / FR: Étiquette de version.
     * @param path    EN: New path, empty to clear. / FR: Nouveau chemin, vide pour effacer.
     */
    void setPath(const QString &version, const QString &path);
};

#endif // SETTINGSMANAGER_H
