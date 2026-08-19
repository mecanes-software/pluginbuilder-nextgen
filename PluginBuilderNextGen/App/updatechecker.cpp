#include "updatechecker.h"

#include "qapi.h"

#include <QDesktopServices>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>

namespace {

/*!
 * rief The repository the update check looks at.
 *
 * EN: Kept as a single constant so pointing the check somewhere else is a
 *     one-line change. Two situations call for that:
 *       - the repository is private, in which case GitHub answers 404 to an
 *         unauthenticated request and no release will ever be found. Making
 *         it public is the fix; embedding a token in a distributed binary is
 *         not, since anyone can read it out of the executable.
 *       - releases are published from a separate public repository while the
 *         source stays private -- then only this line changes.
 *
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

//! Public, unauthenticated endpoint. No identifiers, no query parameters.
const QString kReleasesEndpoint =
    QStringLiteral("https://api.github.com/repos/%1/releases/latest")
        .arg(QLatin1String(kRepository));

const QString kReleasesPage =
    QStringLiteral("https://github.com/%1/releases/latest")
        .arg(QLatin1String(kRepository));

/*!
 * \brief Split a version into numeric components, ignoring any suffix.
 *
 * "v1.2.3-beta.1" becomes {1, 2, 3}. Anything non-numeric ends the parse,
 * so a pre-release compares as its base version rather than as garbage.
 */
QList<int> versionComponents(const QString &raw)
{
    QString v = raw.trimmed();
    if (v.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        v.remove(0, 1);

    // Stop at the first separator that introduces a pre-release or build tag.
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
                // Staying silent is deliberate: an update check must never
                // get in the way of building plugins.
                finish({}, {}, tr("Update check unavailable: %1").arg(message));
            });
}

void UpdateChecker::checkNow()
{
    if (m_checking)
        return;

    m_checking = true;
    emit checkingChanged();

    QApi::Options options;
    // GitHub rejects requests without a User-Agent, and asking for the v3
    // media type pins the response shape this code parses.
    options.headers.insert("User-Agent", "PluginBuilderNextGen");
    options.headers.insert("Accept",     "application/vnd.github+json");
    options.timeoutMs = 10000;

    m_api->Get(QUrl(kReleasesEndpoint), options);
}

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

void UpdateChecker::openReleasePage() const
{
    QDesktopServices::openUrl(QUrl(m_releaseUrl.isEmpty() ? kReleasesPage
                                                          : m_releaseUrl));
}

int UpdateChecker::compareVersions(const QString &a, const QString &b)
{
    const QList<int> left  = versionComponents(a);
    const QList<int> right = versionComponents(b);

    const int count = qMax(left.size(), right.size());
    for (int i = 0; i < count; ++i) {
        // A missing component counts as zero, so "1.2" equals "1.2.0".
        const int l = (i < left.size())  ? left.at(i)  : 0;
        const int r = (i < right.size()) ? right.at(i) : 0;
        if (l != r)
            return l < r ? -1 : 1;
    }
    return 0;
}
