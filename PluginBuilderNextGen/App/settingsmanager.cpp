#include "settingsmanager.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPair>
#include <QRegularExpression>
#include <QSettings>
#include <QVariantMap>

#include <algorithm>

namespace {

/**
 * @brief EN: Returns the fixed list of UE versions always offered by the UI.
 *        FR: Retourne la liste fixe des versions UE toujours proposées par l'UI.
 *
 * EN: A function-local static, so the QStringList is built once and returned by
 *     const reference on every call (this helper is hit by several bindings).
 * FR: Statique locale à la fonction, la QStringList est donc construite une fois et
 *     renvoyée par référence constante à chaque appel (cet utilitaire est sollicité
 *     par plusieurs bindings).
 *
 * @return EN: Reference to {5.1 ... 5.8}. / FR: Référence vers {5.1 ... 5.8}.
 */
const QStringList &baseVersions()
{
    static const QStringList versions{
        "5.1", "5.2", "5.3", "5.4", "5.5", "5.6", "5.7", "5.8"
    };
    return versions;
}

/**
 * @brief EN: Builds the QSettings key used to store the UBT path of a version.
 *        FR: Construit la clé QSettings utilisée pour stocker le chemin UBT d'une version.
 *
 * EN: "5.3" becomes "ubt/path53": the dot is removed so the key is a single registry
 *     or INI path component, which keeps childKeys() enumeration simple.
 * FR: "5.3" devient "ubt/path53" : le point est retiré pour que la clé soit un seul
 *     composant de chemin de registre ou INI, ce qui simplifie l'énumération par
 *     childKeys().
 *
 * @param version EN: Version tag such as "5.3". / FR: Étiquette de version comme "5.3".
 * @return EN: The key, e.g. "ubt/path53". / FR: La clé, par exemple "ubt/path53".
 */
QString settingsKey(const QString &version)
{
    return "ubt/path" + QString(version).remove('.');
}

/**
 * @brief EN: Reverse of settingsKey(): rebuilds "5.3" from "path53".
 *        FR: Inverse de settingsKey() : reconstruit "5.3" depuis "path53".
 *
 * EN: The first digit is the major version and everything after it is the minor one,
 *     so "510" correctly maps to "5.10". Anything that does not start with "path" or
 *     is too short to hold a version is rejected with an empty string, which lets
 *     load() and save() ignore foreign keys living in the same group.
 * FR: Le premier chiffre est la version majeure et tout ce qui suit est la mineure,
 *     "510" correspond donc bien à "5.10". Tout ce qui ne commence pas par "path" ou
 *     est trop court pour contenir une version est rejeté par une chaîne vide, ce qui
 *     permet à load() et save() d'ignorer les clés étrangères du même groupe.
 *
 * @param key EN: Child key as returned by QSettings::childKeys(). / FR: Clé enfant telle que renvoyée par QSettings::childKeys().
 * @return EN: The version tag, or an empty string. / FR: L'étiquette de version, ou une chaîne vide.
 */
QString versionFromSettingsKey(const QString &key)
{
    if (!key.startsWith("path"))
        return {};

    const QString digits = key.mid(4);
    if (digits.size() < 2)
        return {};

    // "53" -> "5.3", "510" -> "5.10"
    return digits.left(1) + "." + digits.mid(1);
}

/**
 * @brief EN: Splits a version tag into (major, minor) integers for ordering.
 *        FR: Découpe une étiquette de version en entiers (majeure, mineure) pour le tri.
 *
 * EN: toInt() on a missing or invalid part yields 0, so "5" sorts as (5,0) instead of
 *     throwing; the pair is comparable with operator<.
 * FR: toInt() sur une partie absente ou invalide renvoie 0, "5" se trie donc comme
 *     (5,0) sans lever d'exception ; la paire est comparable avec operator<.
 *
 * @param version EN: Version tag. / FR: Étiquette de version.
 * @return EN: Pair used by std::sort. / FR: Paire utilisée par std::sort.
 */
QPair<int, int> versionParts(const QString &version)
{
    const QStringList parts = version.split('.');
    return { parts.value(0).toInt(), parts.value(1).toInt() };
}

/**
 * @brief EN: Strict weak ordering on version tags, numeric rather than lexical.
 *        FR: Ordre strict faible sur les étiquettes de version, numérique et non lexical.
 *
 * EN: Mandatory for std::sort; without it "5.10" would land before "5.9".
 * FR: Obligatoire pour std::sort ; sans cela "5.10" se placerait avant "5.9".
 *
 * @param a EN: First version. / FR: Première version.
 * @param b EN: Second version. / FR: Seconde version.
 * @return EN: true when a sorts before b. / FR: true si a se place avant b.
 */
bool versionLess(const QString &a, const QString &b)
{
    return versionParts(a) < versionParts(b);
}

/**
 * @brief EN: Derives the engine root directory from an UBT executable path.
 *        FR: Déduit le dossier racine du moteur depuis un chemin d'exécutable UBT.
 *
 * EN: The path is normalized to forward slashes and cut just before the first
 *     "/Engine/" segment, which works for both ".../UE_5.3/Engine/Build/..." and
 *     source builds laid out the same way. Returns empty when the marker is absent,
 *     so the legacy writer never stores a bogus enginePath.
 * FR: Le chemin est normalisé en barres obliques puis coupé juste avant le premier
 *     segment "/Engine/", ce qui fonctionne pour ".../UE_5.3/Engine/Build/..." comme
 *     pour les builds source de même arborescence. Retourne vide si le marqueur est
 *     absent, l'écrivain hérité ne stocke donc jamais d'enginePath fantaisiste.
 *
 * @param ubtPath EN: Path to RunUBT.bat or UnrealBuildTool.exe. / FR: Chemin vers RunUBT.bat ou UnrealBuildTool.exe.
 * @return EN: Cleaned engine root, or empty. / FR: Racine du moteur nettoyée, ou vide.
 */
QString enginePathForUbtPath(const QString &ubtPath)
{
    if (ubtPath.isEmpty())
        return {};

    const QString normalized =
        QDir::fromNativeSeparators(QFileInfo(ubtPath).absoluteFilePath());
    const int index = normalized.indexOf("/Engine/", 0, Qt::CaseInsensitive);
    if (index < 0)
        return {};

    return QDir::cleanPath(normalized.left(index));
}

/**
 * @brief EN: Locates the UBT launcher inside an engine installation directory.
 *        FR: Localise le lanceur UBT dans un dossier d'installation du moteur.
 *
 * EN: Probed in this order: the standard Epic wrapper
 *     Engine/Build/BatchFiles/RunUBT.bat, then the prebuilt
 *     Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe, then the
 *     AutomationTool layout used by some source builds. The first file that exists
 *     wins; an empty string means no usable UBT was found.
 * FR: Sondé dans cet ordre : le wrapper Epic standard
 *     Engine/Build/BatchFiles/RunUBT.bat, puis l'exécutable précompilé
 *     Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe, puis
 *     l'arborescence AutomationTool utilisée par certains builds source. Le premier
 *     fichier existant gagne ; une chaîne vide signifie qu'aucun UBT utilisable n'a été
 *     trouvé.
 *
 * @param installDir EN: Engine root directory. / FR: Dossier racine du moteur.
 * @return EN: Cleaned UBT path, or empty. / FR: Chemin UBT nettoyé, ou vide.
 */
QString ubtPathForInstallDir(const QString &installDir)
{
    if (installDir.isEmpty())
        return {};

    const QDir engine(installDir);

    // EN: Standard Epic wrapper.
    // FR: Wrapper standard d'Epic.
    const QString runUbt = engine.filePath("Engine/Build/BatchFiles/RunUBT.bat");
    if (QFileInfo(runUbt).isFile())
        return QDir::cleanPath(runUbt);

    // EN: Some installations (or source builds) have no RunUBT.bat but ship
    //     UnrealBuildTool.exe directly.
    // FR: Certaines installations (ou builds source) n'ont pas RunUBT.bat mais
    //     fournissent directement UnrealBuildTool.exe.
    const QString ubtExe = engine.filePath(
        "Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe");
    if (QFileInfo(ubtExe).isFile())
        return QDir::cleanPath(ubtExe);

    const QString automationUbt = engine.filePath(
        "Engine/Binaries/DotNET/AutomationTool/UnrealBuildTool.exe");
    if (QFileInfo(automationUbt).isFile())
        return QDir::cleanPath(automationUbt);

    return {};
}

/**
 * @struct DetectedEngine
 * @brief EN: One Unreal Engine installation found on the machine.
 *        FR: Une installation d'Unreal Engine trouvée sur la machine.
 *
 * EN: Pure value type used to merge the three detection sources before the results
 *     are exposed to QML as QVariantMaps.
 * FR: Type valeur pur servant à fusionner les trois sources de détection avant que les
 *     résultats ne soient exposés au QML sous forme de QVariantMap.
 */
struct DetectedEngine {
    /// EN: Version tag extracted from the registry, manifest or folder name.
    /// FR: Étiquette de version extraite du registre, du manifest ou du nom de dossier.
    QString version;
    /// EN: Engine root directory (cleaned, absolute). / FR: Dossier racine du moteur (nettoyé, absolu).
    QString installDir;
    /// EN: UBT executable found inside installDir. / FR: Exécutable UBT trouvé dans installDir.
    QString ubtPath;
};

/**
 * @brief EN: Validates and records one detection candidate.
 *        FR: Valide et enregistre un candidat de détection.
 *
 * EN: The version must look like "5.3" (one or two digits on each side of the dot) and
 *     the directory must contain a real UBT executable. The first candidate wins for a
 *     given version, because sources are probed from most to least reliable (registry
 *     before manifests before hardcoded folders).
 * FR: La version doit ressembler à "5.3" (un ou deux chiffres de chaque côté du point)
 *     et le dossier doit contenir un véritable exécutable UBT. Le premier candidat
 *     gagne pour une version donnée, car les sources sont sondées de la plus fiable à
 *     la moins fiable (registre avant manifests avant dossiers codés en dur).
 *
 * @param found      EN: Accumulator keyed by version. / FR: Accumulateur indexé par version.
 * @param version    EN: Candidate version tag. / FR: Étiquette de version candidate.
 * @param installDir EN: Candidate engine directory. / FR: Dossier moteur candidat.
 */
void addCandidate(QMap<QString, DetectedEngine> &found,
                  const QString &version,
                  const QString &installDir)
{
    static const QRegularExpression versionRe(R"(^\d{1,2}\.\d{1,2}$)");
    if (!versionRe.match(version).hasMatch() || installDir.isEmpty())
        return;

    const QString ubtPath = ubtPathForInstallDir(installDir);
    if (!QFileInfo(ubtPath).isFile())
        return;

    if (!found.contains(version)) {
        found.insert(version, DetectedEngine{
            version,
            QDir::cleanPath(installDir),
            QDir::cleanPath(ubtPath)
        });
    }
}

/**
 * @brief EN: Aggregates every Unreal Engine installation discoverable on the machine.
 *        FR: Agrège toutes les installations d'Unreal Engine découvrables sur la machine.
 *
 * EN: Three complementary sources are probed, in decreasing reliability:
 *       1. Epic Games registry keys (HKLM and HKCU, both registry views), reading
 *          `<version>/InstalledDirectory`;
 *       2. the Epic Games Launcher manifests under
 *          C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests, where `AppName`
 *          ("UE_5.3") or `DisplayName` provides the version and `InstallLocation`
 *          the directory;
 *       3. a short list of usual install roots containing `UE_*` folders.
 *     Everything is de-duplicated by version and finally sorted with versionLess() so
 *     the settings dialog shows engines in natural order.
 * FR: Trois sources complémentaires sont sondées, par fiabilité décroissante :
 *       1. les clés de registre Epic Games (HKLM et HKCU, les deux vues du registre),
 *          en lisant `<version>/InstalledDirectory` ;
 *       2. les manifests de l'Epic Games Launcher sous
 *          C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests, où `AppName`
 *          ("UE_5.3") ou `DisplayName` fournit la version et `InstallLocation` le
 *          dossier ;
 *       3. une courte liste de racines d'installation usuelles contenant des dossiers
 *          `UE_*`.
 *     Le tout est dédupliqué par version puis trié avec versionLess() pour que le
 *     dialogue de réglages affiche les moteurs dans l'ordre naturel.
 *
 * EN: Non-Windows systems simply find nothing in steps 1 and 2, so the function
 *     degrades gracefully instead of being compiled out.
 * FR: Les systèmes non Windows ne trouvent rien aux étapes 1 et 2 ; la fonction se
 *     dégrade proprement au lieu d'être exclue à la compilation.
 *
 * @return EN: Engines sorted by ascending version. / FR: Moteurs triés par version croissante.
 */
QList<DetectedEngine> detectEngines()
{
    QMap<QString, DetectedEngine> found;

    // EN: 1. Epic Games registry (installations registered by the launcher): both 64-bit
    //     and WOW6432Node views, and both machine and user hives, because the launcher
    //     has used all of them across versions.
    // FR: 1. Registre Epic Games (installations enregistrées par le launcher) : les vues
    //     64 bits et WOW6432Node, ainsi que les ruches machine et utilisateur, car le
    //     launcher les a toutes utilisées selon ses versions.
    const QStringList registryRoots{
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\EpicGames\\Unreal Engine"),
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\EpicGames\\Unreal Engine"),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\EpicGames\\Unreal Engine"),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\Epic Games\\Unreal Engine")
    };

    for (const QString &root : registryRoots) {
        QSettings registry(root, QSettings::NativeFormat);
        for (const QString &version : registry.childGroups()) {
            const QString installDir = registry.value(version + "/InstalledDirectory").toString();
            addCandidate(found, version, installDir);
        }
    }

    // EN: 2. Epic Games launcher manifests: each *.item manifest is a small JSON
    //     document; malformed files are skipped silently because the launcher itself may
    //     leave temporary files around.
    // FR: 2. Manifests du launcher Epic Games : chaque manifest *.item est un petit
    //     document JSON ; les fichiers malformés sont ignorés silencieusement car le
    //     launcher peut laisser des fichiers temporaires.
    const QString manifestsDir =
        QStringLiteral("C:/ProgramData/Epic/EpicGamesLauncher/Data/Manifests");
    const QDir manifests(manifestsDir);
    for (const QString &fileName : manifests.entryList({"*.item"}, QDir::Files)) {
        QFile file(manifests.filePath(fileName));
        if (!file.open(QIODevice::ReadOnly))
            continue;

        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isObject())
            continue;

        const QJsonObject obj = doc.object();
        // EN: AppName is the canonical "UE_5.3" identifier; the prefix is stripped.
        // FR: AppName est l'identifiant canonique "UE_5.3" ; le préfixe est retiré.
        QString version = obj.value("AppName").toString();
        if (version.startsWith("UE_"))
            version = version.mid(3);

        // EN: Fallback for third-party manifests that only expose a human-readable name.
        // FR: Repli pour les manifests tiers qui n'exposent qu'un nom lisible.
        if (version.isEmpty()) {
            const QRegularExpressionMatch match =
                QRegularExpression(R"((\d+\.\d+))")
                    .match(obj.value("DisplayName").toString());
            if (match.hasMatch())
                version = match.captured(1);
        }

        addCandidate(found, version, obj.value("InstallLocation").toString());
    }

    // EN: 3. Common installation locations: last-resort heuristic, installations copied
    //     by hand (no registry, no manifest) still live in one of these known roots.
    // FR: 3. Emplacements d'installation courants : heuristique de dernier recours, les
    //     installations copiées à la main (sans registre ni manifest) vivent malgré tout
    //     dans une de ces racines connues.
    const QStringList commonRoots{
        QStringLiteral("C:/Program Files/Epic Games"),
        QStringLiteral("C:/Program Files (x86)/Epic Games"),
        QStringLiteral("C:/Epic Games"),
        QStringLiteral("D:/Epic Games"),
        QStringLiteral("D:/Program Files/Epic Games"),
        QStringLiteral("E:/Epic Games")
    };

    for (const QString &root : commonRoots) {
        const QDir dir(root);
        for (const QString &entry : dir.entryList({"UE_*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
            // EN: "UE_5.3" -> "5.3" before validation.
            // FR: "UE_5.3" -> "5.3" avant validation.
            addCandidate(found, entry.mid(3), dir.filePath(entry));
        }
    }

    QList<DetectedEngine> engines = found.values();
    // EN: QMap already sorts by string key; this second pass gives natural numeric order.
    // FR: QMap trie déjà par clé texte ; ce second passage donne l'ordre numérique naturel.
    std::sort(engines.begin(), engines.end(), [](const DetectedEngine &a, const DetectedEngine &b) {
        return versionLess(a.version, b.version);
    });
    return engines;
}

} // namespace

// ── EN: Constructor — loads the saved settings ────────────────────────────────
// ── FR: Constructeur : charge les settings sauvegardés ────────────────────────
/**
 * @brief EN: Creates the manager and immediately restores persisted settings.
 *        FR: Crée le gestionnaire et restaure immédiatement les réglages persistés.
 *
 * EN: load() is called from the constructor so QML bindings created right after the
 *     context property is set already see the correct values.
 * FR: load() est appelé depuis le constructeur pour que les bindings QML créés juste
 *     après la pose de la propriété de contexte voient déjà les bonnes valeurs.
 *
 * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
 */
SettingsManager::SettingsManager(QObject *parent)
    : QObject{parent}
{
    load();
}

// ── EN: load — reads from QSettings (Windows registry or .ini) ───────────────
// ── FR: load : lit depuis QSettings (registre Windows ou .ini) ───────────────
/**
 * @brief EN: Restores all settings from QSettings into memory, then notifies QML.
 *        FR: Restaure tous les réglages depuis QSettings en mémoire, puis notifie le QML.
 *
 * EN: Two-pass strategy: the native `ubt/pathXX` keys are read first, then the legacy
 *     `unreal/installs` JSON is only used to fill versions that are still missing. That
 *     precedence guarantees an explicit path always wins over a migrated one, and
 *     re-running load() is idempotent. Notifications are emitted at the end so the UI
 *     performs a single refresh even when many values changed.
 * FR: Stratégie en deux passes : les clés natives `ubt/pathXX` sont lues d'abord, puis
 *     le JSON hérité `unreal/installs` ne sert qu'à compléter les versions encore
 *     absentes. Cette priorité garantit qu'un chemin explicite gagne toujours sur un
 *     chemin migré, et relancer load() est idempotent. Les notifications sont émises à
 *     la fin pour que l'UI n'effectue qu'un seul rafraîchissement même si beaucoup de
 *     valeurs ont changé.
 */
void SettingsManager::load()
{
    QSettings s;
    m_ubtPaths.clear();

    // EN: Group-scoped enumeration avoids walking unrelated application keys.
    // FR: L'énumération limitée au groupe évite de parcourir les clés applicatives non liées.
    s.beginGroup("ubt");
    for (const QString &key : s.childKeys()) {
        const QString version = versionFromSettingsKey(key);
        if (!version.isEmpty())
            m_ubtPaths[version] = s.value(key).toString();
    }
    s.endGroup();

    // EN: Backward compatibility with the legacy "unreal/installs" (JSON) format used by
    //     previous versions of the application. The document may be a bare array or an
    //     object wrapping `unrealInstalls`; both shapes are accepted, and the stored
    //     enginePath is re-resolved to a real UBT file because the old format only kept
    //     the install root.
    // FR: Compatibilité avec l'ancien format "unreal/installs" (JSON) utilisé par les
    //     versions précédentes de l'application. Le document peut être un tableau nu ou
    //     un objet enveloppant `unrealInstalls` ; les deux formes sont acceptées, et
    //     l'enginePath stocké est re-résolu vers un vrai fichier UBT car l'ancien format
    //     ne conservait que la racine d'installation.
    const QString installsJson = s.value("unreal/installs").toString();
    if (!installsJson.isEmpty()) {
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(installsJson.toUtf8(), &error);
        if (error.error == QJsonParseError::NoError) {
            QJsonArray installs;
            if (doc.isArray())
                installs = doc.array();
            else if (doc.isObject())
                installs = doc.object().value("unrealInstalls").toArray();

            for (const QJsonValue &value : installs) {
                if (!value.isObject())
                    continue;

                const QJsonObject entry = value.toObject();
                const QString version = entry.value("version").toString();
                if (version.isEmpty() || !m_ubtPaths.value(version).isEmpty())
                    continue;

                const QString ubt = ubtPathForInstallDir(entry.value("enginePath").toString());
                if (QFileInfo(ubt).isFile())
                    m_ubtPaths[version] = ubt;
            }
        }
    }

    m_defaultDistPath       = s.value("general/defaultDistPath").toString();
    m_checkUpdatesOnStartup = s.value("general/checkUpdatesOnStartup", true).toBool();

    // EN: If load() is called after initialisation, QML must refresh: re-announce every
    //     supported version, including the ones that just became empty, so the UI drops
    //     stale paths instead of keeping them on screen.
    // FR: Si load() est appelé après l'initialisation, le QML doit se rafraîchir :
    //     réannonce toutes les versions supportées, y compris celles devenues vides, pour
    //     que l'UI abandonne les chemins périmés au lieu de les garder à l'écran.
    for (const QString &version : supportedUeVersions())
        notifyVersionChanged(version);
    emit defaultDistPathChanged();
    emit checkUpdatesOnStartupChanged();
    bumpRevision();
}

// ── EN: save — writes to QSettings ────────────────────────────────────────────
// ── FR: save : écrit dans QSettings ───────────────────────────────────────────
/**
 * @brief EN: Persists every managed value and keeps the legacy JSON in sync.
 *        FR: Persiste toutes les valeurs gérées et garde le JSON hérité synchronisé.
 *
 * EN: Steps, in order:
 *       1. prune `ubt/pathXX` keys whose version is no longer in m_ubtPaths, so a
 *          deleted engine does not reappear on the next load;
 *       2. write (or remove, when empty) the key of each configured version;
 *       3. merge the legacy `unreal/installs` document: existing entries are preserved,
 *          entries of removed versions are dropped, and entries for the current paths
 *          are rewritten with displayName / enginePath / autoDetected / obsolete;
 *       4. store the general preferences and sync().
 * FR: Étapes, dans l'ordre :
 *       1. élaguer les clés `ubt/pathXX` dont la version n'est plus dans m_ubtPaths,
 *          afin qu'un moteur supprimé ne réapparaisse pas au chargement suivant ;
 *       2. écrire (ou supprimer si vide) la clé de chaque version configurée ;
 *       3. fusionner le document hérité `unreal/installs` : les entrées existantes sont
 *          préservées, celles des versions supprimées sont retirées, et celles des
 *          chemins courants sont réécrites avec displayName / enginePath /
 *          autoDetected / obsolete ;
 *       4. enregistrer les préférences générales et appeler sync().
 *
 * EN: The merge is intentionally non-destructive: another (older) build of the
 *     application sharing the same registry key must not lose its own engine entries.
 * FR: La fusion est volontairement non destructive : une autre version (plus ancienne)
 *     de l'application partageant la même clé de registre ne doit pas perdre ses
 *     propres entrées de moteurs.
 */
void SettingsManager::save()
{
    QSettings s;

    // EN: Removes old version keys that are no longer configured. Deletion must happen
    //     before insertion, otherwise a version removed then re-added with an empty path
    //     would leave a stale key behind.
    // FR: Supprime les anciennes clés de versions qui ne sont plus configurées. La
    //     suppression doit précéder l'insertion, sinon une version retirée puis réajoutée
    //     avec un chemin vide laisserait une clé périmée.
    s.beginGroup("ubt");
    for (const QString &key : s.childKeys()) {
        const QString version = versionFromSettingsKey(key);
        if (!version.isEmpty() && !m_ubtPaths.contains(version))
            s.remove(key);
    }
    s.endGroup();

    for (auto it = m_ubtPaths.constBegin(); it != m_ubtPaths.constEnd(); ++it) {
        const QString key = settingsKey(it.key());
        if (it.value().isEmpty())
            s.remove(key);
        else
            s.setValue(key, it.value());
    }

    // EN: Also keeps the historical "unreal/installs" format so other versions of the
    //     application stay compatible. Read-modify-write of the legacy document: parse it
    //     defensively (it may be absent, corrupted or written by another version), index
    //     it by version, then rewrite it only from values that are actually configured;
    //     this merges with the existing content and does not lose entries we do not manage.
    // FR: Conserve aussi le format historique "unreal/installs" pour rester compatible
    //     avec les autres versions de l'application. Lecture-modification-écriture du
    //     document hérité : on l'analyse de façon défensive (il peut être absent, corrompu
    //     ou écrit par une autre version), on l'indexe par version, puis on le réécrit
    //     uniquement à partir des valeurs réellement configurées ; on fusionne avec
    //     l'existant pour ne pas perdre les entrées qu'on ne gère pas.
    QMap<QString, QJsonObject> legacy;
    const QString existingInstalls = s.value("unreal/installs").toString();
    if (!existingInstalls.isEmpty()) {
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(existingInstalls.toUtf8(), &error);
        if (error.error == QJsonParseError::NoError) {
            QJsonArray array;
            if (doc.isArray())
                array = doc.array();
            else if (doc.isObject())
                array = doc.object().value("unrealInstalls").toArray();

            for (const QJsonValue &value : array) {
                if (!value.isObject())
                    continue;
                const QJsonObject entry = value.toObject();
                const QString version = entry.value("version").toString();
                if (!version.isEmpty())
                    legacy[version] = entry;
            }
        }
    }

    // EN: Keeps only the versions that are still configured (deletions included): drop
    //     legacy entries whose version was removed or emptied, keeping them would
    //     resurrect a stale engine on the next load().
    // FR: Ne conserve que les versions encore configurées (suppression comprise) :
    //     retirer les entrées héritées dont la version a été supprimée ou vidée, les
    //     garder ressusciterait un moteur périmé au prochain load().
    for (auto it = legacy.begin(); it != legacy.end(); ) {
        if (!m_ubtPaths.contains(it.key()) || m_ubtPaths.value(it.key()).isEmpty())
            it = legacy.erase(it);
        else
            ++it;
    }

    for (auto it = m_ubtPaths.constBegin(); it != m_ubtPaths.constEnd(); ++it) {
        if (it.value().isEmpty())
            continue;

        // EN: Only real files are exported to the legacy document; a broken path would
        //     mislead the older application.
        // FR: Seuls les fichiers réels sont exportés dans le document hérité ; un chemin
        //     cassé induirait en erreur l'ancienne application.
        const QFileInfo ubt(it.value());
        if (!ubt.isFile())
            continue;

        // EN: The legacy schema stores the engine root, not the UBT executable, so the
        //     path is projected back through enginePathForUbtPath().
        // FR: Le schéma hérité stocke la racine du moteur, pas l'exécutable UBT ; le
        //     chemin est donc reprojeté via enginePathForUbtPath().
        const QString enginePath = enginePathForUbtPath(it.value());
        if (enginePath.isEmpty())
            continue;

        QJsonObject entry;
        entry["version"]      = it.key();
        entry["displayName"]  = "UE " + it.key();
        entry["enginePath"]   = enginePath;
        entry["autoDetected"] = true;
        entry["obsolete"]     = false;
        legacy[it.key()] = entry;
    }

    if (legacy.isEmpty()) {
        // EN: No entry left: remove the key entirely rather than storing an empty array.
        // FR: Plus aucune entrée : supprimer la clé entièrement plutôt que stocker un
        //     tableau vide.
        s.remove("unreal/installs");
    } else {
        QJsonArray installs;
        for (auto it = legacy.constBegin(); it != legacy.constEnd(); ++it)
            installs.append(it.value());

        // EN: Compact (not indented) output: the document lives inside a registry value
        //     or an INI line, so every wasted byte matters.
        // FR: Sortie compacte (non indentée) : le document vit dans une valeur de
        //     registre ou une ligne INI, chaque octet inutile compte.
        QJsonObject root;
        root["unrealInstalls"] = installs;
        s.setValue("unreal/installs",
                   QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)));
    }

    s.setValue("general/defaultDistPath",       m_defaultDistPath);
    s.setValue("general/checkUpdatesOnStartup", m_checkUpdatesOnStartup);
    // EN: sync() forces the write now; without it QSettings may flush lazily at exit and
    //     a crash would lose the preference the user just changed.
    // FR: sync() force l'écriture immédiate ; sans lui QSettings peut vider paresseusement
    //     à la sortie et un crash perdrait la préférence que l'utilisateur vient de changer.
    s.sync();

    // EN: Reporting a persistence failure through qWarning only: the settings are still
    //     valid in memory, so the UI must not be blocked by a read-only registry.
    // FR: Un échec de persistance n'est signalé que par qWarning : les réglages restent
    //     valides en mémoire, l'UI ne doit donc pas être bloquée par un registre en
    //     lecture seule.
    if (s.status() != QSettings::NoError) {
        qWarning("SettingsManager: could not persist settings (QSettings error %d)",
                 static_cast<int>(s.status()));
    }
}

// ── EN: reset — clears everything ─────────────────────────────────────────────
// ── FR: reset : efface tout ───────────────────────────────────────────────────
/**
 * @brief EN: Wipes the whole QSettings scope and returns to factory defaults.
 *        FR: Efface tout le périmètre QSettings et revient aux valeurs d'usine.
 *
 * EN: The temporary QSettings object clears synchronously when destroyed, then the
 *     in-memory state is reset to match. Every base version is announced so QML
 *     fields visibly empty themselves.
 * FR: L'objet QSettings temporaire est vidé de façon synchrone à sa destruction, puis
 *     l'état en mémoire est remis en cohérence. Toutes les versions de base sont
 *     annoncées pour que les champs QML se vident visiblement.
 */
void SettingsManager::reset()
{
    QSettings{}.clear();
    m_ubtPaths.clear();
    m_defaultDistPath.clear();
    m_checkUpdatesOnStartup = true;

    for (const QString &version : baseVersions())
        notifyVersionChanged(version);
    emit defaultDistPathChanged();
    emit checkUpdatesOnStartupChanged();
    bumpRevision();
}

// ── EN: ubtPathForVersion — entry point for BuildRunner ───────────────────────
// ── FR: ubtPathForVersion : point d'entrée pour BuildRunner ───────────────────
/**
 * @brief EN: Returns the stored UBT path for a version tag.
 *        FR: Retourne le chemin UBT stocké pour une étiquette de version.
 *
 * @param ueVersion EN: Version tag. / FR: Étiquette de version.
 * @return EN: The path, or an empty string when unknown. / FR: Le chemin, ou une chaîne vide si inconnu.
 */
QString SettingsManager::ubtPathForVersion(const QString &ueVersion) const
{
    return m_ubtPaths.value(ueVersion);
}

/**
 * @brief EN: Checks that a version has a path pointing to an existing file.
 *        FR: Vérifie qu'une version a un chemin pointant vers un fichier existant.
 *
 * EN: The disk test is what makes the "UBT ready" badge trustworthy: a path typed by
 *     hand for an engine that was since uninstalled correctly reports false.
 * FR: Le test disque est ce qui rend le badge "UBT ready" fiable : un chemin saisi à la
 *     main pour un moteur depuis désinstallé renvoie correctement false.
 *
 * @param ueVersion EN: Version tag. / FR: Étiquette de version.
 * @return EN: true only when the file exists. / FR: true uniquement si le fichier existe.
 */
bool SettingsManager::isVersionConfigured(const QString &ueVersion) const
{
    const QString path = m_ubtPaths.value(ueVersion);
    return !path.isEmpty() && QFileInfo(path).isFile();
}

/**
 * @brief EN: Union of the base version list and every version present in the map.
 *        FR: Union de la liste de base et de toutes les versions présentes dans la map.
 *
 * EN: The result is sorted numerically, so extra versions such as "5.10" land after
 *     "5.9" instead of before it.
 * FR: Le résultat est trié numériquement, une version supplémentaire comme "5.10" se
 *     place donc après "5.9" et non avant.
 *
 * @return EN: Sorted, duplicate-free list. / FR: Liste triée sans doublon.
 */
QStringList SettingsManager::supportedUeVersions() const
{
    QStringList versions = baseVersions();
    for (auto it = m_ubtPaths.constBegin(); it != m_ubtPaths.constEnd(); ++it) {
        if (!it.key().isEmpty() && !versions.contains(it.key()))
            versions.append(it.key());
    }

    std::sort(versions.begin(), versions.end(), versionLess);
    return versions;
}

/**
 * @brief EN: Versions whose configured path is non-empty (no disk check).
 *        FR: Versions dont le chemin configuré est non vide (sans test disque).
 *
 * @return EN: Sorted list of version tags. / FR: Liste triée d'étiquettes de version.
 */
QStringList SettingsManager::configuredVersions() const
{
    QStringList versions;
    for (auto it = m_ubtPaths.constBegin(); it != m_ubtPaths.constEnd(); ++it) {
        if (!it.key().isEmpty() && !it.value().isEmpty())
            versions.append(it.key());
    }

    std::sort(versions.begin(), versions.end(), versionLess);
    return versions;
}

/**
 * @brief EN: Deletes the configuration of one version and persists the change.
 *        FR: Supprime la configuration d'une version et persiste le changement.
 *
 * EN: The early return keeps the function free of spurious signals when the UI deletes
 *     a version that was already absent.
 * FR: Le retour anticipé évite des signaux parasites quand l'UI supprime une version
 *     déjà absente.
 *
 * @param version EN: Version tag to forget. / FR: Étiquette de version à oublier.
 */
void SettingsManager::removeUbtPath(const QString &version)
{
    if (!m_ubtPaths.contains(version))
        return;

    m_ubtPaths.remove(version);
    save(); // EN: also removes the QSettings key and the legacy entry. / FR: supprime aussi la clé QSettings et l'entrée legacy
    // EN: save() already pruned the key; the notification is what makes the QML field
    //     clear itself and the revision refresh the version chips.
    // FR: save() a déjà élagué la clé ; la notification est ce qui vide le champ QML et
    //     rafraîchit les puces de version via la révision.
    notifyVersionChanged(version);
    bumpRevision();
}

// ── EN: Automatic detection of Unreal Engine installations ───────────────────
// ── FR: Détection automatique des installations Unreal Engine ────────────────
/**
 * @brief EN: Exposes the detected engines as a QML-friendly list of maps.
 *        FR: Expose les moteurs détectés sous forme de liste de maps exploitable en QML.
 *
 * EN: Each map contains `version`, `installPath`, `ubtPath` and `configured`; the last
 *     one uses isVersionConfigured() so the dialog can show a badge per row.
 * FR: Chaque map contient `version`, `installPath`, `ubtPath` et `configured` ; ce
 *     dernier utilise isVersionConfigured() pour que le dialogue affiche un badge par
 *     ligne.
 *
 * @return EN: One QVariantMap per engine. / FR: Une QVariantMap par moteur.
 */
QVariantList SettingsManager::detectedEngines() const
{
    QVariantList result;
    for (const DetectedEngine &engine : detectEngines()) {
        QVariantMap entry;
        entry["version"]     = engine.version;
        entry["installPath"] = engine.installDir;
        entry["ubtPath"]     = engine.ubtPath;
        entry["configured"]  = isVersionConfigured(engine.version);
        result.append(entry);
    }
    return result;
}

/**
 * @brief EN: Fills missing or broken UBT paths from detected installations.
 *        FR: Remplit les chemins UBT manquants ou cassés depuis les installations détectées.
 *
 * EN: A configured and existing path is treated as a deliberate user choice and is
 *     never replaced. Only empty values or paths whose file vanished are candidates.
 *     Persistence is batched: one save() for the whole run, then one notification per
 *     changed version, then a revision bump so the "configured" column refreshes.
 * FR: Un chemin configuré et existant est considéré comme un choix délibéré de
 *     l'utilisateur et n'est jamais remplacé. Seules les valeurs vides ou dont le
 *     fichier a disparu sont candidates. La persistance est groupée : un seul save()
 *     pour toute l'opération, puis une notification par version modifiée, puis une
 *     incrémentation de révision pour rafraîchir la colonne "configured".
 *
 * @return EN: Number of paths written during this call.
 *         FR: Nombre de chemins écrits pendant cet appel.
 */
int SettingsManager::autoCompleteUbtPaths()
{
    int configured = 0;
    QStringList changedVersions;

    for (const DetectedEngine &engine : detectEngines()) {
        const QString current = m_ubtPaths.value(engine.version);
        if (current.isEmpty() || !QFileInfo(current).isFile()) {
            if (current != engine.ubtPath) {
                m_ubtPaths[engine.version] = engine.ubtPath;
                changedVersions.append(engine.version);
                ++configured;
            }
        }
    }

    if (configured > 0) {
        save();
        for (const QString &version : changedVersions)
            notifyVersionChanged(version);
    }

    // EN: Also refreshes the "configured" state shown in the dialog.
    // FR: Rafraîchit aussi l'état "configured" affiché dans le dialogue.
    bumpRevision();
    return configured;
}

// ── EN: browseUbtPath — opens a dialog and updates the path ───────────────────
// ── FR: browseUbtPath : ouvre une boîte de dialogue et met à jour le chemin ───
/**
 * @brief EN: Native picker for the RunUBT executable of one version.
 *        FR: Sélecteur natif de l'exécutable RunUBT d'une version.
 *
 * EN: The dialog opens on the current value and only accepts batch scripts by default;
 *     the "All files" filter stays available for direct UnrealBuildTool.exe paths. The
 *     result is stored through setPath() (which saves and notifies), then
 *     ubtPathPicked() gives QML a dedicated refresh hook.
 * FR: Le dialogue s'ouvre sur la valeur courante et n'accepte par défaut que les
 *     scripts batch ; le filtre "All files" reste disponible pour pointer directement
 *     un UnrealBuildTool.exe. Le résultat est enregistré via setPath() (qui sauvegarde
 *     et notifie), puis ubtPathPicked() fournit au QML un point de rafraîchissement
 *     dédié.
 *
 * @param ueVersion EN: Version whose path is edited. / FR: Version dont le chemin est édité.
 */
void SettingsManager::browseUbtPath(const QString &ueVersion)
{
    const QString path = QFileDialog::getOpenFileName(
        nullptr,
        "Select RunUBT for UE " + ueVersion,
        m_ubtPaths.value(ueVersion),
        "Batch files (*.bat *.cmd);;All files (*)"
        );
    if (path.isEmpty())
        return;

    setPath(ueVersion, path);
    emit ubtPathPicked(ueVersion, path);
}

/**
 * @brief EN: Native picker for the default distribution folder.
 *        FR: Sélecteur natif du dossier de distribution par défaut.
 *
 * EN: Directory mode rather than file mode; an empty result means the user cancelled
 *     and leaves the current value untouched.
 * FR: Mode dossier plutôt que fichier ; un résultat vide signifie que l'utilisateur a
 *     annulé et laisse la valeur courante intacte.
 */
void SettingsManager::browseDefaultDistPath()
{
    const QString path = QFileDialog::getExistingDirectory(
        nullptr, "Select default output folder", m_defaultDistPath);
    if (!path.isEmpty())
        setDefaultDistPath(path);
}

// ── setPath / notifyVersionChanged / bumpRevision ────────────────────────────
/**
 * @brief EN: Unique mutation point for the version-to-path map.
 *        FR: Point de mutation unique de la map version → chemin.
 *
 * EN: The equality test is the debounce: QML text fields emit on every keystroke and
 *     each accepted change triggers a full QSettings sync, so writing only on a real
 *     difference keeps typing responsive. The order (map, save, notify, revision) makes
 *     observers always read a persisted state.
 * FR: Le test d'égalité fait office d'anti-rebond : les champs texte QML émettent à
 *     chaque frappe et chaque changement accepté déclenche un sync QSettings complet ;
 *     n'écrire que sur une vraie différence garde la saisie fluide. L'ordre (map,
 *     save, notifier, révision) garantit que les observateurs lisent toujours un état
 *     déjà persisté.
 *
 * @param version EN: Version tag. / FR: Étiquette de version.
 * @param path    EN: New path, empty clears the entry. / FR: Nouveau chemin, vide efface l'entrée.
 */
void SettingsManager::setPath(const QString &version, const QString &path)
{
    if (m_ubtPaths.value(version) == path)
        return;

    m_ubtPaths[version] = path;
    save();
    notifyVersionChanged(version);
    bumpRevision();
}

/**
 * @brief EN: Emits the per-version NOTIFY signal that matches a version tag.
 *        FR: Émet le signal NOTIFY par version correspondant à une étiquette de version.
 *
 * EN: A plain if/else chain because Qt signals cannot be emitted by name without the
 *     meta-object; versions above 5.8 intentionally emit nothing here and are covered
 *     by revisionChanged() instead.
 * FR: Une simple chaîne if/else car Qt ne permet pas d'émettre un signal par son nom
 *     sans passer par le méta-objet ; les versions au-delà de 5.8 n'émettent
 *     volontairement rien ici et sont couvertes par revisionChanged().
 *
 * @param version EN: Version tag to announce. / FR: Étiquette de version à annoncer.
 */
void SettingsManager::notifyVersionChanged(const QString &version)
{
    if      (version == "5.1") emit ubtPath51Changed();
    else if (version == "5.2") emit ubtPath52Changed();
    else if (version == "5.3") emit ubtPath53Changed();
    else if (version == "5.4") emit ubtPath54Changed();
    else if (version == "5.5") emit ubtPath55Changed();
    else if (version == "5.6") emit ubtPath56Changed();
    else if (version == "5.7") emit ubtPath57Changed();
    else if (version == "5.8") emit ubtPath58Changed();
}

/**
 * @brief EN: Increments the revision counter and notifies list-valued properties.
 *        FR: Incrémente le compteur de révision et notifie les propriétés listes.
 *
 * EN: `supportedVersions` and `configuredVersions` share this signal, so QML Repeaters
 *     rebuild whenever the set of versions changes, without a dedicated model.
 * FR: `supportedVersions` et `configuredVersions` partagent ce signal, les Repeater QML
 *     se reconstruisent donc dès que l'ensemble des versions change, sans modèle dédié.
 */
void SettingsManager::bumpRevision()
{
    ++m_revision;
    emit revisionChanged();
}

// ── EN: Getters / Setters ─────────────────────────────────────────────────────
// ── FR: Getters / Setters ─────────────────────────────────────────────────────
// EN: Each setter saves immediately and emits its signal. The eight version accessors
//     are pure delegations to the map and to setPath(); they exist only to give QML one
//     property per version.
// FR: Chaque setter sauvegarde immédiatement et émet son signal. Les huit accesseurs de
//     version délèguent purement à la map et à setPath() ; ils existent uniquement pour
//     offrir au QML une propriété par version.

QString SettingsManager::ubtPath51() const { return m_ubtPaths.value("5.1"); }
void SettingsManager::setUbtPath51(const QString &v) { setPath("5.1", v); }

QString SettingsManager::ubtPath52() const { return m_ubtPaths.value("5.2"); }
void SettingsManager::setUbtPath52(const QString &v) { setPath("5.2", v); }

QString SettingsManager::ubtPath53() const { return m_ubtPaths.value("5.3"); }
void SettingsManager::setUbtPath53(const QString &v) { setPath("5.3", v); }

QString SettingsManager::ubtPath54() const { return m_ubtPaths.value("5.4"); }
void SettingsManager::setUbtPath54(const QString &v) { setPath("5.4", v); }

QString SettingsManager::ubtPath55() const { return m_ubtPaths.value("5.5"); }
void SettingsManager::setUbtPath55(const QString &v) { setPath("5.5", v); }

QString SettingsManager::ubtPath56() const { return m_ubtPaths.value("5.6"); }
void SettingsManager::setUbtPath56(const QString &v) { setPath("5.6", v); }

QString SettingsManager::ubtPath57() const { return m_ubtPaths.value("5.7"); }
void SettingsManager::setUbtPath57(const QString &v) { setPath("5.7", v); }

QString SettingsManager::ubtPath58() const { return m_ubtPaths.value("5.8"); }
void SettingsManager::setUbtPath58(const QString &v) { setPath("5.8", v); }

QString SettingsManager::defaultDistPath() const { return m_defaultDistPath; }
/**
 * @brief EN: Records the default distribution folder and persists it.
 *        FR: Enregistre le dossier de distribution par défaut et le persiste.
 *
 * @param v EN: New folder path; identical values are ignored.
 *          FR: Nouveau dossier ; les valeurs identiques sont ignorées.
 */
void SettingsManager::setDefaultDistPath(const QString &v)
{
    if (m_defaultDistPath == v) return;
    m_defaultDistPath = v;
    save();
    emit defaultDistPathChanged();
    bumpRevision();
}

bool SettingsManager::checkUpdatesOnStartup() const { return m_checkUpdatesOnStartup; }
/**
 * @brief EN: Records the startup update-check preference and persists it.
 *        FR: Enregistre la préférence de vérification des mises à jour au démarrage et
 *        la persiste.
 *
 * EN: Unlike the paths, this setter does not bump the revision: no list is derived from
 *     a boolean, so only the dedicated signal is needed.
 * FR: Contrairement aux chemins, ce setter n'incrémente pas la révision : aucune liste
 *     n'est dérivée d'un booléen, seul le signal dédié est donc nécessaire.
 *
 * @param v EN: New flag value; identical values are ignored.
 *          FR: Nouvelle valeur du drapeau ; les valeurs identiques sont ignorées.
 */
void SettingsManager::setCheckUpdatesOnStartup(bool v)
{
    if (m_checkUpdatesOnStartup == v) return;
    m_checkUpdatesOnStartup = v;
    save();
    emit checkUpdatesOnStartupChanged();
}
