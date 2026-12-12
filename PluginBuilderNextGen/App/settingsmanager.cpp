#include "settingsmanager.h"

#include "core/exec/UatCommandBuilder.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QStandardPaths>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

using namespace pb;

namespace {

//! EN: Legacy shim versions, in the order the old properties declared them. / FR: Versions historiques des passerelles, dans l'ordre où les anciennes propriétés les déclaraient.
const char *kShimVersions[] = { "5.1", "5.2", "5.3", "5.4", "5.5" };

} // namespace

// ── EN: Construction / FR: Construction ───────────────────────────────────

/**
 * @brief EN: Wires the registry, loads the settings and detects engines on a first run.
 *        FR: Câble le registre, charge les réglages et détecte les engines au premier lancement.
 *
 * EN: Registry changes are saved immediately and re-broadcast to QML. When nothing is
 *     registered yet, detection offers whatever is already installed instead of an empty
 *     list: the legacy application made the user type every path by hand.
 * FR: Les changements du registre sont sauvegardés immédiatement et rediffusés au QML. Quand
 *     rien n'est encore enregistré, la détection propose ce qui est déjà installé au lieu
 *     d'une liste vide : l'application historique obligeait l'utilisateur à saisir chaque
 *     chemin à la main.
 *
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
SettingsManager::SettingsManager(QObject *parent)
    : QObject{parent}
{
    connect(&m_registry, &UnrealInstallRegistry::changed, this, [this]() {
        save();
        emit unrealInstallsChanged();
    });

    load();

    // EN: First run: offer whatever is already installed rather than an empty
    //     list. The legacy application made the user type every path by hand.
    // FR: Premier lancement : proposer ce qui est deja installe plutot qu une liste
    //     vide. L application historique obligeait a saisir chaque chemin a la main.
    if (m_registry.count() == 0)
        detectUnrealInstalls();
}

// ── EN: Persistence / FR: Persistance ─────────────────────────────────────

/**
 * @brief EN: Reads every preference and the engine registry from QSettings.
 *        FR: Lit toutes les préférences et le registre des engines depuis QSettings.
 *
 * EN: Migrates two legacy layouts in place: the parallelism value, which used to count
 *     concurrent tasks rather than plugins, and the per-version ubt/pathN keys.
 * FR: Migre deux dispositions historiques sur place : la valeur de parallélisme, qui
 *     comptait des tâches simultanées plutôt que des plugins, et les clés ubt/pathN par
 *     version.
 */
void SettingsManager::load()
{
    QSettings s;

    m_defaultDistPath       = s.value(QStringLiteral("general/defaultDistPath")).toString();
    m_logsPath              = s.value(QStringLiteral("general/logsPath")).toString();
    m_maxParallelJobs       = s.value(QStringLiteral("general/maxParallelJobs"), 1).toInt();

    // EN: One-time migration: the number used to count concurrent *tasks*
    //     (plugin x engine version) and now counts concurrent *plugins*, so a
    //     stored value was chosen against a different meaning. It is lowered
    //     once, and never touched again -- raising it back is respected.
    // FR: Migration unique : le nombre comptait des *taches* simultanees
    //     (plugin x version d engine) et compte desormais des *plugins*
    //     simultanes ; une valeur stockee avait donc ete choisie pour un autre
    //     sens. Elle est abaissee une fois, puis plus jamais touchee -- la
    //     remonter est respecte.
    if (!s.value(QStringLiteral("general/parallelIsPerPlugin"), false).toBool()) {
        m_maxParallelJobs = 1;
        s.setValue(QStringLiteral("general/parallelIsPerPlugin"), true);
        s.setValue(QStringLiteral("general/maxParallelJobs"), m_maxParallelJobs);
    }
    m_checkUpdatesOnStartup = s.value(QStringLiteral("general/checkUpdatesOnStartup"), true).toBool();

    const QByteArray raw =
        s.value(QStringLiteral("unreal/installs")).toString().toUtf8();

    if (!raw.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject())
            m_registry.loadFromJson(doc.object());
    } else {
        // EN: Migration from the previous layout, which stored one path per
        //     hard-coded version. Nobody has to re-enter their engines.
        // FR: Migration depuis la disposition precedente, qui stockait un chemin par
        //     version codee en dur. Personne n a a ressaisir ses engines.
        for (const char *version : kShimVersions) {
            const QString key = QStringLiteral("ubt/path")
                              + QString::fromLatin1(version).remove(QLatin1Char('.'));
            const QString path = s.value(key).toString();
            if (path.isEmpty())
                continue;

            UnrealInstall install;
            install.version = QString::fromLatin1(version);
            // EN: The old dialog stored RunUAT.bat itself; keep the engine root.
            // FR: L ancien dialogue stockait RunUAT.bat lui-meme ; on conserve la racine de l engine.
            install.enginePath = path;
            m_registry.addOrUpdate(install);
        }
    }
}

/**
 * @brief EN: Writes the general preferences and the engine registry to QSettings.
 *        FR: Écrit les préférences générales et le registre des engines dans QSettings.
 */
void SettingsManager::save()
{
    QSettings s;
    s.setValue(QStringLiteral("general/defaultDistPath"),       m_defaultDistPath);
    s.setValue(QStringLiteral("general/maxParallelJobs"),       m_maxParallelJobs);
    s.setValue(QStringLiteral("general/logsPath"),             m_logsPath);
    s.setValue(QStringLiteral("general/checkUpdatesOnStartup"), m_checkUpdatesOnStartup);

    s.setValue(QStringLiteral("unreal/installs"),
               QString::fromUtf8(QJsonDocument(m_registry.toJson())
                                     .toJson(QJsonDocument::Compact)));
}

/**
 * @brief EN: Erases QSettings, restores the defaults and runs a fresh engine detection.
 *        FR: Efface QSettings, restaure les valeurs par défaut et relance une détection des engines.
 */
void SettingsManager::reset()
{
    QSettings{}.clear();

    m_registry.clear();
    m_defaultDistPath.clear();
    m_maxParallelJobs       = 1;
    m_logsPath.clear();
    m_checkUpdatesOnStartup = true;

    detectUnrealInstalls();

    emit defaultDistPathChanged();
    emit maxParallelJobsChanged();
    emit logsPathChanged();
    emit checkUpdatesOnStartupChanged();
    emit unrealInstallsChanged();
    for (const char *version : kShimVersions)
        emitLegacyShimSignal(QString::fromLatin1(version));
}

// ── EN: Engine installations / FR: Installations d'engine ─────────────────

/// @brief EN: Returns the engine root of a version, empty when unknown. / FR: Retourne la racine d'engine d'une version, vide si inconnue.
QString SettingsManager::enginePathForVersion(const QString &ueVersion) const
{
    return m_registry.enginePathFor(ueVersion);
}

/// @brief EN: True when the version has a registered engine path. / FR: Vrai lorsque la version possède un chemin d'engine enregistré.
bool SettingsManager::isVersionConfigured(const QString &ueVersion) const
{
    return !m_registry.enginePathFor(ueVersion).isEmpty();
}

/// @brief EN: Returns the labels of selectable, non-obsolete installs. / FR: Retourne les libellés des installations sélectionnables et non obsolètes.
QStringList SettingsManager::availableUeVersions() const
{
    QStringList out;
    for (const UnrealInstall &install : m_registry.selectableInstalls())
        out << install.version;
    return out;
}

/// @brief EN: Returns the display names of selectable installs, aligned with availableUeVersions(). / FR: Retourne les noms affichés des installations sélectionnables, alignés sur availableUeVersions().
QStringList SettingsManager::availableUeDisplayNames() const
{
    QStringList out;
    for (const UnrealInstall &install : m_registry.selectableInstalls())
        out << install.effectiveDisplayName();
    return out;
}

/**
 * @brief EN: Adds or updates an installation, inferring the version from the path when blank.
 *        FR: Ajoute ou met à jour une installation, en déduisant la version du chemin si elle est vide.
 * @param version EN: Version label, may be empty. / FR: Libellé de version, peut être vide.
 * @param enginePath EN: Engine root folder. / FR: Dossier racine de l'engine.
 * @return EN: true when the registry actually changed. / FR: true lorsque le registre a réellement changé.
 */
bool SettingsManager::addUnrealInstall(const QString &version, const QString &enginePath)
{
    UnrealInstall install;
    install.version    = version.trimmed();
    install.enginePath = enginePath;

    // EN: Let the user point at the engine folder and infer the label from it.
    // FR: Laisser l utilisateur pointer le dossier de l engine et en deduire le libelle.
    if (install.version.isEmpty())
        install.version = UnrealDetector::versionFromPath(enginePath);
    if (install.version.isEmpty())
        return false;

    const bool changed = m_registry.addOrUpdate(install);
    if (changed)
        emitLegacyShimSignal(install.version);
    return changed;
}

/// @brief EN: Removes an installation and notifies the legacy shim when needed. / FR: Retire une installation et notifie la passerelle historique si besoin.
bool SettingsManager::removeUnrealInstall(const QString &version)
{
    const bool changed = m_registry.remove(version);
    if (changed)
        emitLegacyShimSignal(version);
    return changed;
}

/// @brief EN: Flags an installation as obsolete, hiding it from new builds. / FR: Marque une installation comme obsolète, la masquant des nouveaux builds.
bool SettingsManager::setUnrealInstallObsolete(const QString &version, bool obsolete)
{
    return m_registry.setObsolete(version, obsolete);
}

/**
 * @brief EN: Opens a folder picker and registers the chosen engine.
 *        FR: Ouvre un sélecteur de dossier et enregistre l'engine choisi.
 *
 * EN: The version is inferred from the folder name, which is why the dialog suggests
 *     "C:/Program Files/Epic Games" as a starting point.
 * FR: La version est déduite du nom du dossier, d'où le point de départ suggéré
 *     "C:/Program Files/Epic Games".
 */
void SettingsManager::browseUnrealInstall()
{
    const QString dir = QFileDialog::getExistingDirectory(
        nullptr,
        tr("Select an Unreal Engine folder (for example UE_5.7)"),
        QStringLiteral("C:/Program Files/Epic Games"),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (dir.isEmpty())
        return;

    const QString version = UnrealDetector::versionFromPath(dir);
    if (addUnrealInstall(version, dir))
        emit ubtPathPicked(version, dir);
}

namespace {
// EN: A detection that finishes in a few milliseconds would make the indicator
//     flicker: below this threshold it is left visible.
// FR: Une detection bouclee en quelques millisecondes ferait clignoter
// l indicateur : en dessous de ce seuil, on le laisse visible.
constexpr int kMinimumBusyMs = 420;
} // namespace

/**
 * @brief EN: Runs a detection without freezing the interface, holding the busy state briefly.
 *        FR: Lance une détection sans figer l'interface, en maintenant brièvement l'état occupé.
 */
void SettingsManager::detectUnrealInstallsAsync()
{
    if (m_detecting)
        return;

    m_detecting = true;
    emit detectingChanged();

    // EN: Hand control back to the event loop: without this the interface would never
    //     paint the busy state just raised.
    // FR: Rendre la main a la boucle d evenements : sans cela l interface ne peint
    // jamais l etat occupe qu on vient de lever.
    QTimer::singleShot(0, this, [this] {
        QElapsedTimer elapsed;
        elapsed.start();

        const int added = detectUnrealInstalls();

        const int remaining =
            qMax(0, kMinimumBusyMs - int(elapsed.elapsed()));
        QTimer::singleShot(remaining, this, [this, added] {
            m_detecting = false;
            emit detectingChanged();
            emit detectionFinished(added);
        });
    });
}

/// @brief EN: Returns the configured logs folder, empty when default. / FR: Retourne le dossier de journaux configuré, vide si défaut.
QString SettingsManager::logsPath() const { return m_logsPath; }

/// @brief EN: Stores a new logs folder, saving immediately. / FR: Enregistre un nouveau dossier de journaux, sauvegardé immédiatement.
void SettingsManager::setLogsPath(const QString &v)
{
    if (m_logsPath == v)
        return;
    m_logsPath = v;
    save();
    emit logsPathChanged();
}

/// @brief EN: Returns the logs folder actually used, resolving the default under AppData. / FR: Retourne le dossier de journaux réellement utilisé, en résolvant le défaut sous AppData.
QString SettingsManager::effectiveLogsPath() const
{
    if (!m_logsPath.isEmpty())
        return m_logsPath;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/logs");
}

/// @brief EN: Opens a folder picker for the logs and stores the choice. / FR: Ouvre un sélecteur de dossier pour les journaux et enregistre le choix.
void SettingsManager::browseLogsPath()
{
    const QString dir = QFileDialog::getExistingDirectory(
        nullptr,
        tr("Choose where build logs are written"),
        effectiveLogsPath(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (dir.isEmpty())
        return;
    setLogsPath(dir);
}

/// @brief EN: Restores the default logs folder. / FR: Restaure le dossier de journaux par défaut.
void SettingsManager::resetLogsPath()
{
    setLogsPath(QString());
}

/**
 * @brief EN: Merges every engine found on the machine into the registry.
 *        FR: Fusionne dans le registre chaque engine trouvé sur la machine.
 * @return EN: Number of installations added. / FR: Nombre d'installations ajoutées.
 */
int SettingsManager::detectUnrealInstalls()
{
    const int added = m_registry.mergeDetected(UnrealDetector::detectAll());
    if (added > 0) {
        for (const char *version : kShimVersions)
            emitLegacyShimSignal(QString::fromLatin1(version));
    }
    return added;
}

// ── EN: Deprecated shims / FR: Passerelles depreciees ─────────────────────

/// @brief EN: Deprecated alias of enginePathForVersion(). / FR: Alias déprécié de enginePathForVersion().
QString SettingsManager::ubtPathForVersion(const QString &ueVersion) const
{
    return enginePathForVersion(ueVersion);
}

/**
 * @brief EN: Deprecated folder picker kept for the old Settings dialog.
 *        FR: Sélecteur de dossier déprécié, conservé pour l'ancien dialogue de réglages.
 * @param ueVersion EN: Version the folder belongs to. / FR: Version à laquelle le dossier appartient.
 */
void SettingsManager::browseUbtPath(const QString &ueVersion)
{
    // EN: The old dialog asked for RunUAT.bat; asking for the engine folder is
    //     both easier and what the registry stores.
    // FR: L ancien dialogue demandait RunUAT.bat ; demander le dossier de l engine est
    //     a la fois plus simple et ce que le registre stocke.
    const QString dir = QFileDialog::getExistingDirectory(
        nullptr,
        tr("Select the Unreal Engine %1 folder").arg(ueVersion),
        m_registry.enginePathFor(ueVersion).isEmpty()
            ? QStringLiteral("C:/Program Files/Epic Games")
            : m_registry.enginePathFor(ueVersion),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (dir.isEmpty())
        return;

    if (addUnrealInstall(ueVersion, dir))
        emit ubtPathPicked(ueVersion, dir);
}

/**
 * @brief EN: Emits the legacy property signal matching a version, if one exists.
 *        FR: Émet le signal de propriété historique correspondant à une version, s'il existe.
 * @param version EN: Version label such as "5.4". / FR: Libellé de version tel que "5.4".
 */
void SettingsManager::emitLegacyShimSignal(const QString &version)
{
    if      (version == QLatin1String("5.1")) emit ubtPath51Changed();
    else if (version == QLatin1String("5.2")) emit ubtPath52Changed();
    else if (version == QLatin1String("5.3")) emit ubtPath53Changed();
    else if (version == QLatin1String("5.4")) emit ubtPath54Changed();
    else if (version == QLatin1String("5.5")) emit ubtPath55Changed();
}

// EN: Legacy shims: each accessor forwards to the registry for its hard-coded version.
// FR: Passerelles historiques : chaque accesseur delegue au registre pour sa version codee en dur.
QString SettingsManager::ubtPath51() const { return m_registry.enginePathFor(QStringLiteral("5.1")); } ///< EN: UE 5.1 path. / FR: Chemin UE 5.1.
QString SettingsManager::ubtPath52() const { return m_registry.enginePathFor(QStringLiteral("5.2")); } ///< EN: UE 5.2 path. / FR: Chemin UE 5.2.
QString SettingsManager::ubtPath53() const { return m_registry.enginePathFor(QStringLiteral("5.3")); } ///< EN: UE 5.3 path. / FR: Chemin UE 5.3.
QString SettingsManager::ubtPath54() const { return m_registry.enginePathFor(QStringLiteral("5.4")); } ///< EN: UE 5.4 path. / FR: Chemin UE 5.4.
QString SettingsManager::ubtPath55() const { return m_registry.enginePathFor(QStringLiteral("5.5")); } ///< EN: UE 5.5 path. / FR: Chemin UE 5.5.

void SettingsManager::setUbtPath51(const QString &v) { addUnrealInstall(QStringLiteral("5.1"), v); } ///< EN: Sets the UE 5.1 path. / FR: Définit le chemin UE 5.1.
void SettingsManager::setUbtPath52(const QString &v) { addUnrealInstall(QStringLiteral("5.2"), v); } ///< EN: Sets the UE 5.2 path. / FR: Définit le chemin UE 5.2.
void SettingsManager::setUbtPath53(const QString &v) { addUnrealInstall(QStringLiteral("5.3"), v); } ///< EN: Sets the UE 5.3 path. / FR: Définit le chemin UE 5.3.
void SettingsManager::setUbtPath54(const QString &v) { addUnrealInstall(QStringLiteral("5.4"), v); } ///< EN: Sets the UE 5.4 path. / FR: Définit le chemin UE 5.4.
void SettingsManager::setUbtPath55(const QString &v) { addUnrealInstall(QStringLiteral("5.5"), v); } ///< EN: Sets the UE 5.5 path. / FR: Définit le chemin UE 5.5.

// ── EN: General preferences / FR: Preferences generales ───────────────────

/// @brief EN: Opens a folder picker for the default output folder. / FR: Ouvre un sélecteur de dossier pour le dossier de sortie par défaut.
void SettingsManager::browseDefaultDistPath()
{
    const QString path = QFileDialog::getExistingDirectory(
        nullptr, tr("Select the default output folder"), m_defaultDistPath);
    if (!path.isEmpty())
        setDefaultDistPath(path);
}

/// @brief EN: Returns the default output folder. / FR: Retourne le dossier de sortie par défaut.
QString SettingsManager::defaultDistPath() const { return m_defaultDistPath; }
/// @brief EN: Stores a new default output folder. / FR: Enregistre un nouveau dossier de sortie par défaut.
void SettingsManager::setDefaultDistPath(const QString &v)
{
    if (m_defaultDistPath == v)
        return;
    m_defaultDistPath = v;
    save();
    emit defaultDistPathChanged();
}

/// @brief EN: Returns the allowed number of concurrent builds. / FR: Retourne le nombre autorisé de builds simultanés.
int SettingsManager::maxParallelJobs() const { return m_maxParallelJobs; }
/// @brief EN: Clamps the value to 1..8, saves it and notifies the queue. / FR: Borne la valeur à 1..8, la sauvegarde et notifie la file.
void SettingsManager::setMaxParallelJobs(int v)
{
    // EN: Matches the scheduler's own clamp: one is sequential, and past a
    //     handful the machine thrashes instead of going faster.
    // FR: Aligne sur le borne de l ordonnanceur : un est sequentiel, et au-dela de
    //     quelques-uns la machine s essouffle au lieu d accelerer.
    const int clamped = qBound(1, v, 8);
    if (m_maxParallelJobs == clamped)
        return;
    m_maxParallelJobs = clamped;
    save();
    emit maxParallelJobsChanged();
}

/// @brief EN: Returns whether updates are checked at startup. / FR: Retourne si les mises à jour sont vérifiées au démarrage.
bool SettingsManager::checkUpdatesOnStartup() const { return m_checkUpdatesOnStartup; }
/// @brief EN: Stores the startup update check preference. / FR: Enregistre la préférence de vérification des mises à jour au démarrage.
void SettingsManager::setCheckUpdatesOnStartup(bool v)
{
    if (m_checkUpdatesOnStartup == v)
        return;
    m_checkUpdatesOnStartup = v;
    save();
    emit checkUpdatesOnStartupChanged();
}
