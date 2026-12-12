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
/**
 * @class UpdateChecker
 * @brief EN: Asks GitHub for the latest release tag and compares it with the running build.
 *        FR: Interroge GitHub pour le dernier tag de release et le compare à la version en cours.
 *
 * EN: Exposed as "updateChecker". The check is entirely optional and silent: no data is sent,
 *     nothing is downloaded, and failures only update a status string.
 * FR: Exposé sous "updateChecker". La vérification est entièrement facultative et discrète :
 *     aucune donnée n'est envoyée, rien n'est téléchargé, et les échecs ne mettent à jour
 *     qu'un texte de statut.
 */
class UpdateChecker : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT) ///< EN: Version of the running build. / FR: Version du build en cours.
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY resultChanged) ///< EN: Latest published tag, empty when unknown. / FR: Dernier tag publié, vide si inconnu.
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY resultChanged) ///< EN: True when a strictly newer release exists. / FR: Vrai lorsqu'une release strictement plus récente existe.
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged) ///< EN: True while an HTTP request is in flight. / FR: Vrai pendant qu'une requête HTTP est en cours.

    //! EN: Human-readable outcome of the last check, empty before the first one. / FR: Résultat lisible de la dernière vérification, vide avant la première.
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY resultChanged)

public:
    /**
     * @brief EN: Creates the checker and connects the QApi callbacks.
     *        FR: Crée le vérificateur et connecte les rappels QApi.
     * @param currentVersion EN: Version of the running build, compared against the latest tag. / FR: Version du build en cours, comparée au dernier tag.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit UpdateChecker(const QString &currentVersion, QObject *parent = nullptr);

    /// @brief EN: Returns the running build version. / FR: Retourne la version du build en cours.
    QString currentVersion()  const { return m_currentVersion; }
    /// @brief EN: Returns the latest release tag, empty when unknown. / FR: Retourne le dernier tag de release, vide si inconnu.
    QString latestVersion()   const { return m_latestVersion; }
    /// @brief EN: True when a strictly newer release exists. / FR: Vrai lorsqu'une release strictement plus récente existe.
    bool    updateAvailable() const { return m_updateAvailable; }
    /// @brief EN: True while a check is in flight. / FR: Vrai pendant qu'une vérification est en cours.
    bool    checking()        const { return m_checking; }
    /// @brief EN: Returns the human-readable outcome of the last check. / FR: Retourne le résultat lisible de la dernière vérification.
    QString statusMessage()   const { return m_statusMessage; }

    //! EN: Ask GitHub for the latest release. Does nothing while already checking. / FR: Demande à GitHub la dernière release. Ne fait rien si une vérification est déjà en cours.
    Q_INVOKABLE void checkNow();

    //! EN: Open the release page in the default browser. User-initiated only. / FR: Ouvre la page de release dans le navigateur par défaut. Uniquement à la demande de l'utilisateur.
    Q_INVOKABLE void openReleasePage() const;

    /**
     * @brief EN: Compares two dotted version strings.
     *        FR: Compare deux chaînes de version pointées.
     *
     * EN: Returns a negative number when @a a is older than @a b, zero when they
     *     are equivalent, positive when newer. Tolerates a leading "v", differing
     *     component counts ("1.2" equals "1.2.0"), and trailing pre-release
     *     suffixes ("1.2.0-beta" compares as 1.2.0).
     * FR: Retourne un nombre négatif quand @a a est plus ancien que @a b, zéro quand ils
     *     sont équivalents, positif quand il est plus récent. Tolère un "v" initial, des
     *     nombres de composants différents ("1.2" égale "1.2.0") et des suffixes de
     *     pré-release ("1.2.0-beta" se compare comme 1.2.0).
     *
     * EN: Static and pure so the ordering rules are unit-tested without a network.
     * FR: Statique et pure, pour que les règles d'ordre soient testées sans réseau.
     *
     * @param a EN: First version. / FR: Première version.
     * @param b EN: Second version. / FR: Seconde version.
     * @return EN: Negative, zero or positive according to the ordering. / FR: Négatif, zéro ou positif selon l'ordre.
     */
    static int compareVersions(const QString &a, const QString &b);

signals:
    /// @brief EN: Emitted when the latest version, availability or status message changes. / FR: Émis lorsque la dernière version, la disponibilité ou le message change.
    void resultChanged();
    /// @brief EN: Emitted when a check starts or ends. / FR: Émis lorsqu'une vérification démarre ou se termine.
    void checkingChanged();

    //! EN: Emitted only when a strictly newer release exists. / FR: Émis uniquement lorsqu'une release strictement plus récente existe.
    void updateFound(const QString &version, const QString &url);

private:
    /// @brief EN: Stores the outcome, clears the busy flag and emits the result signals. / FR: Enregistre le résultat, efface l'indicateur d'occupation et émet les signaux de résultat.
    void finish(const QString &latest, const QString &url, const QString &message);

    QApi   *m_api { nullptr };          ///< EN: QApi client owned by the checker. / FR: Client QApi possédé par le vérificateur.
    QString m_currentVersion;           ///< EN: Version of the running build. / FR: Version du build en cours.
    QString m_latestVersion;            ///< EN: Last successfully read tag. / FR: Dernier tag lu avec succès.
    QString m_releaseUrl;               ///< EN: Page to open, releases page by default. / FR: Page à ouvrir, page des releases par défaut.
    QString m_statusMessage;            ///< EN: Outcome text shown to the user. / FR: Texte de résultat affiché à l'utilisateur.
    bool    m_updateAvailable { false }; ///< EN: True when the latest tag is newer. / FR: Vrai lorsque le dernier tag est plus récent.
    bool    m_checking        { false }; ///< EN: True while the request is in flight. / FR: Vrai pendant que la requête est en cours.
};

#endif // UPDATECHECKER_H
