#include "unrealinstallmodel.h"

using namespace pb;

/**
 * @brief EN: Connects the registry signal and performs the initial load.
 *        FR: Connecte le signal du registre et effectue le chargement initial.
 * @param registry EN: Registry to mirror; may be null. / FR: Registre à refléter ; peut être nul.
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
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

/**
 * @brief EN: Replaces the snapshot with the registry content in one model reset.
 *        FR: Remplace l'instantané par le contenu du registre en une seule réinitialisation.
 */
void UnrealInstallModel::reload()
{
    // EN: The list is short (a handful of engines) and only changes when the user
    //     adds or removes one, so a full reset is cheaper and safer than trying to
    //     compute a diff.
    // FR: La liste est courte (une poignee d engines) et ne change que lorsque
    //     l utilisateur en ajoute ou en retire un : une reinitialisation complete
    //     est plus simple et plus sure que le calcul d un diff.
    beginResetModel();
    m_installs = m_registry ? m_registry->installs() : QList<UnrealInstall>{};
    endResetModel();
    emit countChanged();
}

/// @brief EN: Returns the number of mirrored installations. / FR: Retourne le nombre d'installations reflétées.
int UnrealInstallModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_installs.size());
}

/**
 * @brief EN: Returns one role of one installation from the local snapshot.
 *        FR: Retourne un rôle d'une installation depuis l'instantané local.
 * @param index EN: Row of the installation. / FR: Ligne de l'installation.
 * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
 * @return EN: The requested value, or an invalid QVariant. / FR: La valeur demandée, ou un QVariant invalide.
 */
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

/// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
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
