#include "settingsmanager.h"
#include <QSettings>
#include <QFileDialog>

// ── Constructeur : charge les settings sauvegardés ────────────────────────────
SettingsManager::SettingsManager(QObject *parent)
    : QObject{parent}
{
    load();
}

// ── load : lit depuis QSettings (registre Windows ou .ini) ───────────────────
void SettingsManager::load()
{
    QSettings s;
    m_ubtPaths["5.1"] = s.value("ubt/path51").toString();
    m_ubtPaths["5.2"] = s.value("ubt/path52").toString();
    m_ubtPaths["5.3"] = s.value("ubt/path53").toString();
    m_ubtPaths["5.4"] = s.value("ubt/path54").toString();
    m_ubtPaths["5.5"] = s.value("ubt/path55").toString();
    m_defaultDistPath       = s.value("general/defaultDistPath").toString();
    m_maxParallelJobs       = s.value("general/maxParallelJobs", 2).toInt();
    m_checkUpdatesOnStartup = s.value("general/checkUpdatesOnStartup", true).toBool();
}

// ── save : écrit dans QSettings ───────────────────────────────────────────────
void SettingsManager::save()
{
    QSettings s;
    s.setValue("ubt/path51", m_ubtPaths["5.1"]);
    s.setValue("ubt/path52", m_ubtPaths["5.2"]);
    s.setValue("ubt/path53", m_ubtPaths["5.3"]);
    s.setValue("ubt/path54", m_ubtPaths["5.4"]);
    s.setValue("ubt/path55", m_ubtPaths["5.5"]);
    s.setValue("general/defaultDistPath",       m_defaultDistPath);
    s.setValue("general/maxParallelJobs",       m_maxParallelJobs);
    s.setValue("general/checkUpdatesOnStartup", m_checkUpdatesOnStartup);
}

// ── reset : efface tout ───────────────────────────────────────────────────────
void SettingsManager::reset()
{
    QSettings{}.clear();
    m_ubtPaths.clear();
    m_defaultDistPath.clear();
    m_maxParallelJobs       = 2;
    m_checkUpdatesOnStartup = true;
    // Notifie le QML pour rafraîchir le dialog Settings
    emit ubtPath51Changed(); emit ubtPath52Changed();
    emit ubtPath53Changed(); emit ubtPath54Changed(); emit ubtPath55Changed();
    emit defaultDistPathChanged(); emit maxParallelJobsChanged();
}

// ── ubtPathForVersion : point d'entrée pour BuildRunner ───────────────────────
QString SettingsManager::ubtPathForVersion(const QString &ueVersion) const
{
    return m_ubtPaths.value(ueVersion);
}

bool SettingsManager::isVersionConfigured(const QString &ueVersion) const
{
    return !m_ubtPaths.value(ueVersion).isEmpty();
}

// ── browseUbtPath : ouvre une boîte de dialogue et met à jour le chemin ───────
void SettingsManager::browseUbtPath(const QString &ueVersion)
{
    const QString path = QFileDialog::getOpenFileName(
        nullptr,
        "Select RunUBT for UE " + ueVersion,
        m_ubtPaths.value(ueVersion),
        "Batch files (*.bat);;All files (*)"
        );
    if (path.isEmpty()) return;

    m_ubtPaths[ueVersion] = path;
    save();
    emit ubtPathPicked(ueVersion, path);

    // Notifie la propriété QML correspondante
    if      (ueVersion == "5.1") emit ubtPath51Changed();
    else if (ueVersion == "5.2") emit ubtPath52Changed();
    else if (ueVersion == "5.3") emit ubtPath53Changed();
    else if (ueVersion == "5.4") emit ubtPath54Changed();
    else if (ueVersion == "5.5") emit ubtPath55Changed();
}

void SettingsManager::browseDefaultDistPath()
{
    const QString path = QFileDialog::getExistingDirectory(
        nullptr, "Select default output folder", m_defaultDistPath);
    if (!path.isEmpty()) setDefaultDistPath(path);
}

// ── Getters / Setters ─────────────────────────────────────────────────────────
// Chaque setter sauvegarde immédiatement et émet son signal

QString SettingsManager::ubtPath51() const { return m_ubtPaths.value("5.1"); }
void SettingsManager::setUbtPath51(const QString &v)
{ if (m_ubtPaths["5.1"] == v) return; m_ubtPaths["5.1"] = v; save(); emit ubtPath51Changed(); }

QString SettingsManager::ubtPath52() const { return m_ubtPaths.value("5.2"); }
void SettingsManager::setUbtPath52(const QString &v)
{ if (m_ubtPaths["5.2"] == v) return; m_ubtPaths["5.2"] = v; save(); emit ubtPath52Changed(); }

QString SettingsManager::ubtPath53() const { return m_ubtPaths.value("5.3"); }
void SettingsManager::setUbtPath53(const QString &v)
{ if (m_ubtPaths["5.3"] == v) return; m_ubtPaths["5.3"] = v; save(); emit ubtPath53Changed(); }

QString SettingsManager::ubtPath54() const { return m_ubtPaths.value("5.4"); }
void SettingsManager::setUbtPath54(const QString &v)
{ if (m_ubtPaths["5.4"] == v) return; m_ubtPaths["5.4"] = v; save(); emit ubtPath54Changed(); }

QString SettingsManager::ubtPath55() const { return m_ubtPaths.value("5.5"); }
void SettingsManager::setUbtPath55(const QString &v)
{ if (m_ubtPaths["5.5"] == v) return; m_ubtPaths["5.5"] = v; save(); emit ubtPath55Changed(); }

QString SettingsManager::defaultDistPath() const { return m_defaultDistPath; }
void SettingsManager::setDefaultDistPath(const QString &v)
{ if (m_defaultDistPath == v) return; m_defaultDistPath = v; save(); emit defaultDistPathChanged(); }

int SettingsManager::maxParallelJobs() const { return m_maxParallelJobs; }
void SettingsManager::setMaxParallelJobs(int v)
{ if (m_maxParallelJobs == v) return; m_maxParallelJobs = v; save(); emit maxParallelJobsChanged(); }

bool SettingsManager::checkUpdatesOnStartup() const { return m_checkUpdatesOnStartup; }
void SettingsManager::setCheckUpdatesOnStartup(bool v)
{ if (m_checkUpdatesOnStartup == v) return; m_checkUpdatesOnStartup = v; save(); emit checkUpdatesOnStartupChanged(); }
