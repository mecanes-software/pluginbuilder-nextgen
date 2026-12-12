#include "updatechecker.h"

#include "qapi.h"

#include <QDesktopServices>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>

namespace {

/**
 * @brief EN: The repository the update check looks at.
 *        FR: Le dépôt que la vérification de mise à jour interroge.
 *
 * EN: Kept as a single constant so pointing the check somewhere else is a
 *     one-line change. Two situations call for that:
 *       - the repository is private, in which case GitHub answers 404 to an
 *         unauthenticated request and no release will ever be found. Making
 *         it public is the fix; embedding a token in a distributed binary is
 *         not, since anyone can read it out of the executable.
 *       - releases are published from a separate public repository while the
 *         source stays private -- then only this line changes.
 * FR: Conserve comme constante unique pour qu il suffise d une ligne pour
 *     viser un autre depot. Deux situations le demandent :
 *       - le depot est prive, auquel cas GitHub repond 404 a une requete non
 *         authentifiee et aucune release ne sera jamais trouvee. Le rendre
 *         public est la solution ; embarquer un token dans un binaire
 *         distribue n en est pas une, n importe qui pouvant le lire dans
 *         l executable.
 *       - les releases sont publiees depuis un depot public distinct tandis
 *         que le source reste prive -- seule cette ligne change alors.
 */
const char *kRepository = "Mecanes-Org/pluginBuilder-nextgen";

//! EN: Public, unauthenticated endpoint. No identifiers, no query parameters. / FR: Point d'accès public et non authentifié. Aucun identifiant, aucun paramètre de requête.
const QString kReleasesEndpoint =
    QStringLiteral("https://api.github.com/repos/%1/releases/latest")
        .arg(QLatin1String(kRepository));

const QString kReleasesPage =
    QStringLiteral("https://github.com/%1/releases/latest")
        .arg(QLatin1String(kRepository));

/**
 * @brief EN: Splits a version into numeric components, ignoring any suffix.
 *        FR: Découpe une version en composants numériques, en ignorant tout suffixe.
 *
 * EN: "v1.2.3-beta.1" becomes {1, 2, 3}. Anything non-numeric ends the parse,
 *     so a pre-release compares as its base version rather than as garbage.
 * FR: "v1.2.3-beta.1" devient {1, 2, 3}. Tout élément non numérique arrête l'analyse,
 *     afin qu'une pré-release se compare comme sa version de base et non comme un
 *     déchet.
 *
 * @param raw EN: Version string as published. / FR: Chaîne de version telle que publiée.
 * @return EN: The leading numeric components. / FR: Les composants numériques de tête.
 */
QList<int> versionComponents(const QString &raw)
{
    QString v = raw.trimmed();
    if (v.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        v.remove(0, 1);

    // EN: Stop at the first separator that introduces a pre-release or build tag.
    // FR: S'arreter au premier separateur qui introduit une pre-release ou un tag de build.
    const int cut = v.indexOf(QRegularExpression(QStringLiteral(R"([-+ ])")));
    if (cut >= 0)
        v.truncate(cut);

    QList<int> parts;
    const QStringList chunks = v.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    for (const QString &chunk : chunks) {
        bool ok = false;
        const int value = chunk.toInt(&ok);
        if (!ok)
            break;
        parts.append(value);
    }
    return parts;
}

} // namespace

/**
 * @brief EN: Creates the QApi client and connects its success and error callbacks.
 *        FR: Crée le client QApi et connecte ses rappels de succès et d'erreur.
 *
 * EN: QApi is the project's only network dependency, pulled in for this check alone.
 * FR: QApi est la seule dépendance réseau du projet, intégrée pour cette vérification
 *     uniquement.
 *
 * @param currentVersion EN: Version of the running build. / FR: Version du build en cours.
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
UpdateChecker::UpdateChecker(const QString &currentVersion, QObject *parent)
    : QObject(parent)
    , m_api(new QApi(this))
    , m_currentVersion(currentVersion)
{
    connect(m_api, &QApi::QApiReadyObject, this,
            [this](const QJsonObject &obj, int httpStatus) {
                if (httpStatus < 200 || httpStatus >= 300) {
                    finish({}, {}, tr("Update check failed (HTTP %1).").arg(httpStatus));
                    return;
                }

                const QString tag = obj.value(QStringLiteral("tag_name")).toString();
                const QString url = obj.value(QStringLiteral("html_url")).toString();

                if (tag.isEmpty()) {
                    finish({}, {}, tr("No published release found."));
                    return;
                }

                const bool newer = compareVersions(m_currentVersion, tag) < 0;
                finish(tag, url,
                       newer ? tr("Version %1 is available.").arg(tag)
                             : tr("You are up to date."));
            });

    connect(m_api, &QApi::QApiReadyErrorOccurred, this,
            [this](const QString &message, int) {
                // EN: Staying silent is deliberate: an update check must never
                //     get in the way of building plugins.
                // FR: Rester silencieux est deliberе : une verification de mise a jour
                //     ne doit jamais gener la construction de plugins.
                finish({}, {}, tr("Update check unavailable: %1").arg(message));
            });
}

/**
 * @brief EN: Sends the unauthenticated GET and arms the 10 s timeout.
 *        FR: Envoie le GET non authentifié et arme le délai de 10 s.
 *
 * EN: Re-entrant calls are ignored while a check is in flight, so a double click cannot
 *     queue two requests.
 * FR: Les appels réentrants sont ignorés pendant une vérification, afin qu'un double clic
 *     ne puisse pas empiler deux requêtes.
 */
void UpdateChecker::checkNow()
{
    if (m_checking)
        return;

    m_checking = true;
    emit checkingChanged();

    QApi::Options options;
    // EN: GitHub rejects requests without a User-Agent, and asking for the v3
    //     media type pins the response shape this code parses.
    // FR: GitHub refuse les requetes sans User-Agent, et demander le media type v3
    //     fige la forme de reponse que ce code analyse.
    options.headers.insert("User-Agent", "PluginBuilderNextGen");
    options.headers.insert("Accept",     "application/vnd.github+json");
    options.timeoutMs = 10000;

    m_api->Get(QUrl(kReleasesEndpoint), options);
}

/**
 * @brief EN: Publishes the outcome of a check and emits updateFound() when relevant.
 *        FR: Publie le résultat d'une vérification et émet updateFound() le cas échéant.
 * @param latest EN: Latest tag, empty when the check failed. / FR: Dernier tag, vide si la vérification a échoué.
 * @param url EN: Release page, empty to fall back to the releases page. / FR: Page de release, vide pour retomber sur la page des releases.
 * @param message EN: Human-readable outcome. / FR: Résultat lisible par l'utilisateur.
 */
void UpdateChecker::finish(const QString &latest, const QString &url, const QString &message)
{
    m_checking = false;
    emit checkingChanged();

    m_latestVersion  = latest;
    m_releaseUrl     = url.isEmpty() ? kReleasesPage : url;
    m_statusMessage  = message;
    m_updateAvailable = !latest.isEmpty()
                        && compareVersions(m_currentVersion, latest) < 0;

    emit resultChanged();

    if (m_updateAvailable)
        emit updateFound(m_latestVersion, m_releaseUrl);
}

/// @brief EN: Opens the release page, falling back to the project releases page. / FR: Ouvre la page de release, avec repli sur la page des releases du projet.
void UpdateChecker::openReleasePage() const
{
    QDesktopServices::openUrl(QUrl(m_releaseUrl.isEmpty() ? kReleasesPage
                                                          : m_releaseUrl));
}

/**
 * @brief EN: Compares two version strings component by component.
 *        FR: Compare deux chaînes de version composant par composant.
 *
 * EN: Missing components count as zero, so "1.2" equals "1.2.0".
 * FR: Les composants manquants comptent pour zéro, donc "1.2" égale "1.2.0".
 *
 * @param a EN: First version. / FR: Première version.
 * @param b EN: Second version. / FR: Seconde version.
 * @return EN: -1, 0 or 1 according to the ordering. / FR: -1, 0 ou 1 selon l'ordre.
 */
int UpdateChecker::compareVersions(const QString &a, const QString &b)
{
    const QList<int> left  = versionComponents(a);
    const QList<int> right = versionComponents(b);

    const int count = qMax(left.size(), right.size());
    for (int i = 0; i < count; ++i) {
        // EN: A missing component counts as zero, so "1.2" equals "1.2.0".
        // FR: Un composant manquant compte pour zero, donc "1.2" egale "1.2.0".
        const int l = (i < left.size())  ? left.at(i)  : 0;
        const int r = (i < right.size()) ? right.at(i) : 0;
        if (l != r)
            return l < r ? -1 : 1;
    }
    return 0;
}
