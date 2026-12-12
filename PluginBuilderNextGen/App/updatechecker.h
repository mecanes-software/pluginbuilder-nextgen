#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H

#include <QObject>
#include <QString>

class QApi;

/*
 * ════════════════════════════════════════════════════════════════════
 *  UpdateChecker — Y a-t-il une version plus recente ?
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Fills in the one feature that had a setting and no implementation:
 *      `checkUpdatesOnStartup` was persisted and read by nobody.
 *
 *      Asks the GitHub releases API for the latest published tag and compares
 *      it to the running build. It is the project's only network need, which
 *      is why QApi is pulled in for this and nothing else.
 *
 *      Deliberately quiet: a failed check never interrupts the user. No
 *      network, offline, rate-limited, repository renamed -- all of these
 *      leave the application exactly as it was. Nothing is downloaded or
 *      installed either; finding an update only reveals a link the user may
 *      choose to open.
 *
 *      No data leaves the machine: it is an unauthenticated GET on a public
 *      endpoint, with no query parameters and no identifiers attached.
 *
 *  FR: Comble la seule fonctionnalite qui avait un reglage et aucune
 *      implementation : `checkUpdatesOnStartup` etait persiste et lu par
 *      personne.
 *
 *      Interroge l API releases de GitHub pour connaitre le dernier tag
 *      publie et le compare a la version en cours. C est l unique besoin
 *      reseau du projet, et la raison pour laquelle QApi est integre -- pour
 *      cela et rien d autre.
 *
 *      Volontairement discret : un echec de verification n interrompt jamais
 *      l utilisateur. Pas de reseau, hors ligne, quota atteint, depot
 *      renomme : tous ces cas laissent l application exactement dans l etat
 *      ou elle etait. Rien n est telecharge ni installe non plus ; trouver
 *      une mise a jour ne fait qu afficher un lien que l utilisateur ouvre
 *      s il le souhaite.
 *
 *      Aucune donnee ne quitte la machine : c est un GET non authentifie sur
 *      un point d acces public, sans parametre de requete ni identifiant.
 * ════════════════════════════════════════════════════════════════════
 */
class UpdateChecker : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString latestVersion  READ latestVersion  NOTIFY resultChanged)
    Q_PROPERTY(bool    updateAvailable READ updateAvailable NOTIFY resultChanged)
    Q_PROPERTY(bool    checking       READ checking       NOTIFY checkingChanged)

    //! Human-readable outcome of the last check, empty before the first one.
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY resultChanged)

public:
    explicit UpdateChecker(const QString &currentVersion, QObject *parent = nullptr);

    QString currentVersion()  const { return m_currentVersion; }
    QString latestVersion()   const { return m_latestVersion; }
    bool    updateAvailable() const { return m_updateAvailable; }
    bool    checking()        const { return m_checking; }
    QString statusMessage()   const { return m_statusMessage; }

    //! Ask GitHub for the latest release. Does nothing while already checking.
    Q_INVOKABLE void checkNow();

    //! Open the release page in the default browser. User-initiated only.
    Q_INVOKABLE void openReleasePage() const;

    /*!
     * \brief Compare two dotted version strings.
     *
     * Returns a negative number when \a a is older than \a b, zero when they
     * are equivalent, positive when newer. Tolerates a leading "v", differing
     * component counts ("1.2" equals "1.2.0"), and trailing pre-release
     * suffixes ("1.2.0-beta" compares as 1.2.0).
     *
     * Static and pure so the ordering rules are unit-tested without a network.
     */
    static int compareVersions(const QString &a, const QString &b);

signals:
    void resultChanged();
    void checkingChanged();

    //! Emitted only when a strictly newer release exists.
    void updateFound(const QString &version, const QString &url);

private:
    void finish(const QString &latest, const QString &url, const QString &message);

    QApi   *m_api { nullptr };
    QString m_currentVersion;
    QString m_latestVersion;
    QString m_releaseUrl;
    QString m_statusMessage;
    bool    m_updateAvailable { false };
    bool    m_checking        { false };
};

#endif // UPDATECHECKER_H
