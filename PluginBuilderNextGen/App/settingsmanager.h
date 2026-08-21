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
class SettingsManager : public QObject
{
    Q_OBJECT

    // ── Deprecated compatibility shims ────────────────────────────
    // Backed by the registry; kept so the current QML keeps working.
    Q_PROPERTY(QString ubtPath51 READ ubtPath51 WRITE setUbtPath51 NOTIFY ubtPath51Changed)
    Q_PROPERTY(QString ubtPath52 READ ubtPath52 WRITE setUbtPath52 NOTIFY ubtPath52Changed)
    Q_PROPERTY(QString ubtPath53 READ ubtPath53 WRITE setUbtPath53 NOTIFY ubtPath53Changed)
    Q_PROPERTY(QString ubtPath54 READ ubtPath54 WRITE setUbtPath54 NOTIFY ubtPath54Changed)
    Q_PROPERTY(QString ubtPath55 READ ubtPath55 WRITE setUbtPath55 NOTIFY ubtPath55Changed)

    Q_PROPERTY(QString defaultDistPath READ defaultDistPath WRITE setDefaultDistPath NOTIFY defaultDistPathChanged)

    /*
     * maxParallelJobs : how many builds may run at the same time.
     * 2 by default: UAT already saturates several cores, so beyond two or
     * three concurrent builds the gain collapses under disk and RAM
     * contention.
     */
    Q_PROPERTY(int maxParallelJobs READ maxParallelJobs WRITE setMaxParallelJobs NOTIFY maxParallelJobsChanged)

    Q_PROPERTY(bool checkUpdatesOnStartup READ checkUpdatesOnStartup WRITE setCheckUpdatesOnStartup NOTIFY checkUpdatesOnStartupChanged)

    /*!
     * \brief Where build logs are written; empty means the default.
     *
     * Empty is stored rather than the resolved path so that the default
     * keeps following the platform. Writing an absolute path in would
     * freeze today's AppData location into the settings file forever.
     */
    Q_PROPERTY(QString logsPath READ logsPath WRITE setLogsPath NOTIFY logsPathChanged)

    //! True while an engine detection is running.
    Q_PROPERTY(bool detecting READ isDetecting NOTIFY detectingChanged)

    //! Versions that can be selected for a build, newest last.
    Q_PROPERTY(QStringList availableUeVersions READ availableUeVersions NOTIFY unrealInstallsChanged)

public:
    explicit SettingsManager(QObject *parent = nullptr);

    // ── Engine installations ──────────────────────────────────────

    pb::UnrealInstallRegistry* registry() { return &m_registry; }

    //! Engine root for \a ueVersion, or empty when not configured.
    Q_INVOKABLE QString enginePathForVersion(const QString &ueVersion) const;

    Q_INVOKABLE bool isVersionConfigured(const QString &ueVersion) const;

    //! Version labels that are usable and not obsolete.
    QStringList availableUeVersions() const;

    //! Display names paired with availableUeVersions(), for the UI.
    Q_INVOKABLE QStringList availableUeDisplayNames() const;

    Q_INVOKABLE bool addUnrealInstall(const QString &version, const QString &enginePath);
    Q_INVOKABLE bool removeUnrealInstall(const QString &version);
    Q_INVOKABLE bool setUnrealInstallObsolete(const QString &version, bool obsolete);

    /*!
     * \brief Pick an engine folder and register it.
     *
     * The version is derived from the folder name when possible, so a user
     * choosing ".../UE_5.7" does not have to type "5.7" as well.
     */
    Q_INVOKABLE void browseUnrealInstall();

    /*!
     * \brief Find engines already installed and add the missing ones.
     * \return how many were added.
     */
    Q_INVOKABLE int detectUnrealInstalls();

    /*!
     * \brief Detect engines while the interface shows it is working.
     *
     * EN: detectUnrealInstalls() reads the registry and Epic's manifest and
     *     then walks the folders it finds, which is quick but not instant. Run
     *     straight from a click it blocks the event loop, so the button never
     *     repaints and the versions appear as if by magic -- with nothing to
     *     tell a slow machine from a broken button.
     *
     *     This sets `detecting`, lets the interface paint, then does the work.
     *     The busy state is held briefly afterwards: a detection that finishes
     *     in five milliseconds would otherwise flash and read as a glitch.
     *
     * FR: detectUnrealInstalls() lit le registre et le manifeste d Epic puis
     *     parcourt les dossiers trouves : c est rapide, pas instantane. Lance
     *     directement depuis un clic, cela bloque la boucle d evenements, si
     *     bien que le bouton ne se redessine jamais et que les versions
     *     apparaissent comme par magie -- sans rien pour distinguer une machine
     *     lente d un bouton casse.
     *
     *     Ceci leve `detecting`, laisse l interface se peindre, puis travaille.
     *     L etat occupe est ensuite maintenu un instant : une detection bouclee
     *     en cinq millisecondes clignoterait et passerait pour un raté.
     */
    Q_INVOKABLE void detectUnrealInstallsAsync();

    //! Pick the logs folder. Does nothing when the dialog is cancelled.
    Q_INVOKABLE void browseLogsPath();

    //! Put the logs back in the default location.
    Q_INVOKABLE void resetLogsPath();

    //! The folder logs are actually written to, default resolved.
    Q_INVOKABLE QString effectiveLogsPath() const;

    bool isDetecting() const { return m_detecting; }

    // ── Lifecycle ─────────────────────────────────────────────────
    Q_INVOKABLE void save();
    Q_INVOKABLE void load();
    Q_INVOKABLE void reset();

    // ── Deprecated shims ──────────────────────────────────────────
    //! \deprecated Use enginePathForVersion().
    Q_INVOKABLE QString ubtPathForVersion(const QString &ueVersion) const;
    //! \deprecated Use browseUnrealInstall().
    Q_INVOKABLE void browseUbtPath(const QString &ueVersion);
    Q_INVOKABLE void browseDefaultDistPath();

    QString ubtPath51() const;    void setUbtPath51(const QString &v);
    QString ubtPath52() const;    void setUbtPath52(const QString &v);
    QString ubtPath53() const;    void setUbtPath53(const QString &v);
    QString ubtPath54() const;    void setUbtPath54(const QString &v);
    QString ubtPath55() const;    void setUbtPath55(const QString &v);

    QString defaultDistPath()       const;   void setDefaultDistPath(const QString &v);
    QString logsPath()              const;   void setLogsPath(const QString &v);
    int     maxParallelJobs()       const;   void setMaxParallelJobs(int v);
    bool    checkUpdatesOnStartup() const;   void setCheckUpdatesOnStartup(bool v);

signals:
    void ubtPath51Changed();
    void ubtPath52Changed();
    void ubtPath53Changed();
    void ubtPath54Changed();
    void ubtPath55Changed();
    void defaultDistPathChanged();
    void logsPathChanged();
    void detectingChanged();

    //! Emitted once a detection started by detectUnrealInstallsAsync() ends.
    void detectionFinished(int added);
    void maxParallelJobsChanged();
    void checkUpdatesOnStartupChanged();

    //! Emitted whenever the set of engine installations changes.
    void unrealInstallsChanged();

    void ubtPathPicked(const QString &ueVersion, const QString &path);

private:
    //! Emit the shim signal matching \a version, if there is one.
    void emitLegacyShimSignal(const QString &version);

    pb::UnrealInstallRegistry m_registry;

    QString m_defaultDistPath;
    QString m_logsPath;      //!< Empty means "use the default location".
    bool    m_detecting { false };
    int     m_maxParallelJobs       { 2 };
    bool    m_checkUpdatesOnStartup { true };
};

#endif // SETTINGSMANAGER_H
