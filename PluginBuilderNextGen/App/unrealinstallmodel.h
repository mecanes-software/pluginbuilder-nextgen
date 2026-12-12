#ifndef UNREALINSTALLMODEL_H
#define UNREALINSTALLMODEL_H

#include "core/config/UnrealInstallRegistry.h"

#include <QAbstractListModel>

/*
 * ════════════════════════════════════════════════════════════════════
 *  UnrealInstallModel — Le registre des engines, vu par le QML
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: A thin read-only view over UnrealInstallRegistry. It exists so the
 *      Settings dialog can list however many engines the user actually has,
 *      instead of the five rows that used to be typed out by hand in App.qml
 *      (UE 5.1 to UE 5.5). On this machine that hard-coded list hid three
 *      installed engines: 5.6, 5.7 and 5.8.
 *
 *      Read-only on purpose: every mutation goes through SettingsManager, so
 *      there is exactly one path that writes to the registry and persists it.
 *      The model just re-reads itself when the registry says it changed.
 *
 *  FR: Une vue mince, en lecture seule, sur UnrealInstallRegistry. Elle existe
 *      pour que le dialogue de reglages liste autant d engines que
 *      l utilisateur en possede reellement, au lieu des cinq lignes ecrites a
 *      la main dans App.qml (UE 5.1 a UE 5.5). Sur cette machine, cette liste
 *      figee masquait trois engines installes : 5.6, 5.7 et 5.8.
 *
 *      En lecture seule a dessein : toute modification passe par
 *      SettingsManager, de sorte qu un seul chemin ecrit dans le registre et
 *      le persiste. Le modele se contente de se relire quand le registre
 *      signale un changement.
 * ════════════════════════════════════════════════════════════════════
 */
class UnrealInstallModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    explicit UnrealInstallModel(pb::UnrealInstallRegistry *registry,
                                QObject *parent = nullptr);

    enum Roles {
        VersionRole = Qt::UserRole + 1, //!< "5.4"
        DisplayNameRole,                //!< "UE 5.4"
        EnginePathRole,                 //!< root folder of the installation
        ObsoleteRole,                   //!< kept, but hidden from new builds
        AutoDetectedRole,               //!< found automatically, not typed in
        UsableRole                      //!< the path really holds a RunUAT.bat
    };
    Q_ENUM(Roles)

    int      rowCount(const QModelIndex &parent = {}) const override;
    QVariant data    (const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void countChanged();

private:
    void reload();

    pb::UnrealInstallRegistry *m_registry { nullptr };
    QList<pb::UnrealInstall>   m_installs;
};

#endif // UNREALINSTALLMODEL_H
