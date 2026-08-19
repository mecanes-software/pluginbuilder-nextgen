#include "unrealinstallmodel.h"

using namespace pb;

UnrealInstallModel::UnrealInstallModel(UnrealInstallRegistry *registry, QObject *parent)
    : QAbstractListModel(parent)
    , m_registry(registry)
{
    if (m_registry) {
        connect(m_registry, &UnrealInstallRegistry::changed,
                this, &UnrealInstallModel::reload);
        reload();
    }
}

void UnrealInstallModel::reload()
{
    // The list is short (a handful of engines) and only changes when the user
    // adds or removes one, so a full reset is cheaper and safer than trying to
    // compute a diff.
    beginResetModel();
    m_installs = m_registry ? m_registry->installs() : QList<UnrealInstall>{};
    endResetModel();
    emit countChanged();
}

int UnrealInstallModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_installs.size());
}

QVariant UnrealInstallModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_installs.size())
        return {};

    const UnrealInstall &install = m_installs.at(index.row());

    switch (role) {
    case VersionRole:      return install.version;
    case DisplayNameRole:  return install.effectiveDisplayName();
    case EnginePathRole:   return install.enginePath;
    case ObsoleteRole:     return install.obsolete;
    case AutoDetectedRole: return install.autoDetected;
    case UsableRole:       return install.isUsable();
    default:               return {};
    }
}

QHash<int, QByteArray> UnrealInstallModel::roleNames() const
{
    return {
        { VersionRole,      "version"      },
        { DisplayNameRole,  "displayName"  },
        { EnginePathRole,   "enginePath"   },
        { ObsoleteRole,     "obsolete"     },
        { AutoDetectedRole, "autoDetected" },
        { UsableRole,       "usable"       },
    };
}
