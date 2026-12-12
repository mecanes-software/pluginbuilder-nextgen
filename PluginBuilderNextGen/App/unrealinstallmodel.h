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
/**
 * @class UnrealInstallModel
 * @brief EN: Read-only list model mirroring the UnrealInstallRegistry for QML.
 *        FR: Modèle de liste en lecture seule reflétant l'UnrealInstallRegistry pour le QML.
 *
 * EN: Exposed as "unrealInstalls". It never writes to the registry: SettingsManager owns
 *     every mutation, so there is exactly one path that changes and persists installations.
 * FR: Exposé sous "unrealInstalls". Il n'écrit jamais dans le registre : SettingsManager
 *     possède toutes les mutations, ce qui garantit un seul chemin de modification et de
 *     persistance des installations.
 */
class UnrealInstallModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged) ///< EN: Number of registered installations. / FR: Nombre d'installations enregistrées.

public:
    /**
     * @brief EN: Binds the model to a registry and loads the current installations.
     *        FR: Lie le modèle à un registre et charge les installations courantes.
     * @param registry EN: Registry observed for changes; may be null. / FR: Registre observé ; peut être nul.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit UnrealInstallModel(pb::UnrealInstallRegistry *registry,
                                QObject *parent = nullptr);

    /**
     * @brief EN: Roles exposed to the Settings dialog delegate.
     *        FR: Rôles exposés au délégué du dialogue de réglages.
     */
    enum Roles {
        VersionRole = Qt::UserRole + 1, //!< EN: "5.4" / FR: "5.4"
        DisplayNameRole,                //!< EN: "UE 5.4" / FR: "UE 5.4"
        EnginePathRole,                 //!< EN: root folder of the installation / FR: dossier racine de l'installation
        ObsoleteRole,                   //!< EN: kept, but hidden from new builds / FR: conservé, mais masqué des nouveaux builds
        AutoDetectedRole,               //!< EN: found automatically, not typed in / FR: trouvé automatiquement, non saisi
        UsableRole                      //!< EN: the path really holds a RunUAT.bat / FR: le chemin contient bien un RunUAT.bat
    };
    Q_ENUM(Roles)

    /// @brief EN: Number of installations; 0 for any valid parent index. / FR: Nombre d'installations ; 0 pour tout index parent valide.
    int      rowCount(const QModelIndex &parent = {}) const override;
    /// @brief EN: Returns one role of one installation. / FR: Retourne un rôle d'une installation.
    QVariant data    (const QModelIndex &index, int role = Qt::DisplayRole) const override;
    /// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
    QHash<int, QByteArray> roleNames() const override;

signals:
    /// @brief EN: Emitted after the model was reloaded. / FR: Émis après rechargement du modèle.
    void countChanged();

private:
    /// @brief EN: Copies the registry content and resets the model. / FR: Copie le contenu du registre et réinitialise le modèle.
    void reload();

    pb::UnrealInstallRegistry *m_registry { nullptr }; ///< EN: Observed registry, not owned. / FR: Registre observé, non possédé.
    QList<pb::UnrealInstall>   m_installs;             ///< EN: Local snapshot handed to QML. / FR: Instantané local fourni au QML.
};

#endif // UNREALINSTALLMODEL_H
