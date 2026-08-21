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

//! Legacy shim versions, in the order the old properties declared them.
const char *kShimVersions[] = { "5.1", "5.2", "5.3", "5.4", "5.5" };

} // namespace

// ── Construction ──────────────────────────────────────────────────────────

SettingsManager::SettingsManager(QObject *parent)
    : QObject{parent}
{
    connect(&m_registry, &UnrealInstallRegistry::changed, this, [this]() {
        save();
        emit unrealInstallsChanged();
    });

    load();

    // First run: offer whatever is already installed rather than an empty
    // list. The legacy application made the user type every path by hand.
    if (m_registry.count() == 0)
        detectUnrealInstalls();
}

// ── Persistence ───────────────────────────────────────────────────────────

void SettingsManager::load()
{
    QSettings s;

    m_defaultDistPath       = s.value(QStringLiteral("general/defaultDistPath")).toString();
    m_logsPath              = s.value(QStringLiteral("general/logsPath")).toString();
    m_maxParallelJobs       = s.value(QStringLiteral("general/maxParallelJobs"), 1).toInt();

    // One-time migration: the number used to count concurrent *tasks*
    // (plugin x engine version) and now counts concurrent *plugins*, so a
    // stored value was chosen against a different meaning. It is lowered
    // once, and never touched again -- raising it back is respected.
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
        // Migration from the previous layout, which stored one path per
        // hard-coded version. Nobody has to re-enter their engines.
        for (const char *version : kShimVersions) {
            const QString key = QStringLiteral("ubt/path")
                              + QString::fromLatin1(version).remove(QLatin1Char('.'));
            const QString path = s.value(key).toString();
            if (path.isEmpty())
                continue;

            UnrealInstall install;
            install.version = QString::fromLatin1(version);
            // The old dialog stored RunUAT.bat itself; keep the engine root.
            install.enginePath = path;
            m_registry.addOrUpdate(install);
        }
    }
}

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

// ── Engine installations ──────────────────────────────────────────────────

QString SettingsManager::enginePathForVersion(const QString &ueVersion) const
{
    return m_registry.enginePathFor(ueVersion);
}

bool SettingsManager::isVersionConfigured(const QString &ueVersion) const
{
    return !m_registry.enginePathFor(ueVersion).isEmpty();
}

QStringList SettingsManager::availableUeVersions() const
{
    QStringList out;
    for (const UnrealInstall &install : m_registry.selectableInstalls())
        out << install.version;
    return out;
}

QStringList SettingsManager::availableUeDisplayNames() const
{
    QStringList out;
    for (const UnrealInstall &install : m_registry.selectableInstalls())
        out << install.effectiveDisplayName();
    return out;
}

bool SettingsManager::addUnrealInstall(const QString &version, const QString &enginePath)
{
    UnrealInstall install;
    install.version    = version.trimmed();
    install.enginePath = enginePath;

    // Let the user point at the engine folder and infer the label from it.
    if (install.version.isEmpty())
        install.version = UnrealDetector::versionFromPath(enginePath);
    if (install.version.isEmpty())
        return false;

    const bool changed = m_registry.addOrUpdate(install);
    if (changed)
        emitLegacyShimSignal(install.version);
    return changed;
}

bool SettingsManager::removeUnrealInstall(const QString &version)
{
    const bool changed = m_registry.remove(version);
    if (changed)
        emitLegacyShimSignal(version);
    return changed;
}

bool SettingsManager::setUnrealInstallObsolete(const QString &version, bool obsolete)
{
    return m_registry.setObsolete(version, obsolete);
}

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
// Une detection bouclee en quelques millisecondes ferait clignoter
// l indicateur : en dessous de ce seuil, on le laisse visible.
constexpr int kMinimumBusyMs = 420;
} // namespace

void SettingsManager::detectUnrealInstallsAsync()
{
    if (m_detecting)
        return;

    m_detecting = true;
    emit detectingChanged();

    // Rendre la main a la boucle d evenements : sans cela l interface ne peint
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

QString SettingsManager::logsPath() const { return m_logsPath; }

void SettingsManager::setLogsPath(const QString &v)
{
    if (m_logsPath == v)
        return;
    m_logsPath = v;
    save();
    emit logsPathChanged();
}

QString SettingsManager::effectiveLogsPath() const
{
    if (!m_logsPath.isEmpty())
        return m_logsPath;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/logs");
}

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

void SettingsManager::resetLogsPath()
{
    setLogsPath(QString());
}

int SettingsManager::detectUnrealInstalls()
{
    const int added = m_registry.mergeDetected(UnrealDetector::detectAll());
    if (added > 0) {
        for (const char *version : kShimVersions)
            emitLegacyShimSignal(QString::fromLatin1(version));
    }
    return added;
}

// ── Deprecated shims ──────────────────────────────────────────────────────

QString SettingsManager::ubtPathForVersion(const QString &ueVersion) const
{
    return enginePathForVersion(ueVersion);
}

void SettingsManager::browseUbtPath(const QString &ueVersion)
{
    // The old dialog asked for RunUAT.bat; asking for the engine folder is
    // both easier and what the registry stores.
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

void SettingsManager::emitLegacyShimSignal(const QString &version)
{
    if      (version == QLatin1String("5.1")) emit ubtPath51Changed();
    else if (version == QLatin1String("5.2")) emit ubtPath52Changed();
    else if (version == QLatin1String("5.3")) emit ubtPath53Changed();
    else if (version == QLatin1String("5.4")) emit ubtPath54Changed();
    else if (version == QLatin1String("5.5")) emit ubtPath55Changed();
}

QString SettingsManager::ubtPath51() const { return m_registry.enginePathFor(QStringLiteral("5.1")); }
QString SettingsManager::ubtPath52() const { return m_registry.enginePathFor(QStringLiteral("5.2")); }
QString SettingsManager::ubtPath53() const { return m_registry.enginePathFor(QStringLiteral("5.3")); }
QString SettingsManager::ubtPath54() const { return m_registry.enginePathFor(QStringLiteral("5.4")); }
QString SettingsManager::ubtPath55() const { return m_registry.enginePathFor(QStringLiteral("5.5")); }

void SettingsManager::setUbtPath51(const QString &v) { addUnrealInstall(QStringLiteral("5.1"), v); }
void SettingsManager::setUbtPath52(const QString &v) { addUnrealInstall(QStringLiteral("5.2"), v); }
void SettingsManager::setUbtPath53(const QString &v) { addUnrealInstall(QStringLiteral("5.3"), v); }
void SettingsManager::setUbtPath54(const QString &v) { addUnrealInstall(QStringLiteral("5.4"), v); }
void SettingsManager::setUbtPath55(const QString &v) { addUnrealInstall(QStringLiteral("5.5"), v); }

// ── General preferences ───────────────────────────────────────────────────

void SettingsManager::browseDefaultDistPath()
{
    const QString path = QFileDialog::getExistingDirectory(
        nullptr, tr("Select the default output folder"), m_defaultDistPath);
    if (!path.isEmpty())
        setDefaultDistPath(path);
}

QString SettingsManager::defaultDistPath() const { return m_defaultDistPath; }

void SettingsManager::setDefaultDistPath(const QString &v)
{
    if (m_defaultDistPath == v)
        return;
    m_defaultDistPath = v;
    save();
    emit defaultDistPathChanged();
}

int SettingsManager::maxParallelJobs() const { return m_maxParallelJobs; }

void SettingsManager::setMaxParallelJobs(int v)
{
    // Matches the scheduler's own clamp: one is sequential, and past a
    // handful the machine thrashes instead of going faster.
    const int clamped = qBound(1, v, 8);
    if (m_maxParallelJobs == clamped)
        return;
    m_maxParallelJobs = clamped;
    save();
    emit maxParallelJobsChanged();
}

bool SettingsManager::checkUpdatesOnStartup() const { return m_checkUpdatesOnStartup; }

void SettingsManager::setCheckUpdatesOnStartup(bool v)
{
    if (m_checkUpdatesOnStartup == v)
        return;
    m_checkUpdatesOnStartup = v;
    save();
    emit checkUpdatesOnStartupChanged();
}
