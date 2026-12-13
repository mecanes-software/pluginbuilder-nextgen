// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "UnrealInstallRegistry.h"

#include "core/exec/UatCommandBuilder.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStorageInfo>
#include <algorithm>

namespace pb {

// ── UnrealInstall ─────────────────────────────────────────────────────────

/*!
 * \brief EN: Checks the one thing that makes an installation drivable: RunUAT.bat.
 *        FR: Verifie la seule chose qui rend une installation pilotable : RunUAT.bat.
 *
 * EN: The path is resolved through UatCommandBuilder so the probe and the
 *     actual build agree on where the script lives. An empty engine root is
 *     rejected before touching the filesystem.
 * FR: Le chemin est resolu via UatCommandBuilder afin que la sonde et le build
 *     reel s accordent sur l emplacement du script. Une racine vide est
 *     rejetee avant tout acces au systeme de fichiers.
 *
 * \return EN: True when RunUAT.bat exists under the engine root.
 *         FR: Vrai quand RunUAT.bat existe sous la racine de l engine.
 */
bool UnrealInstall::isUsable() const
{
    if (enginePath.isEmpty())
        return false;
    return QFileInfo::exists(UatCommandBuilder::runUatPath(enginePath));
}

/*!
 * \brief EN: Falls back to a generated "UE <version>" label.
 *        FR: Se rabat sur un libelle genere "UE <version>".
 * \return EN: displayName when set, otherwise "UE <version>".
 *         FR: displayName s il est defini, sinon "UE <version>".
 */
QString UnrealInstall::effectiveDisplayName() const
{
    if (!displayName.isEmpty())
        return displayName;
    return QStringLiteral("UE ") + version;
}

/*!
 * \brief EN: Writes the five persistent fields, keyed by their JSON names.
 *        FR: Ecrit les cinq champs persistants, avec leurs noms JSON.
 * \return EN: A flat JSON object; no nesting is used.
 *         FR: Un objet JSON plat ; aucune imbrication n est utilisee.
 */
QJsonObject UnrealInstall::toJson() const
{
    return QJsonObject{
        { QStringLiteral("version"),      version },
        { QStringLiteral("displayName"),  displayName },
        { QStringLiteral("enginePath"),   enginePath },
        { QStringLiteral("obsolete"),     obsolete },
        { QStringLiteral("autoDetected"), autoDetected },
    };
}

/*!
 * \brief EN: Reads the five fields, tolerating anything missing.
 *        FR: Lit les cinq champs, en tolerant tout absent.
 *
 * EN: Unknown keys are ignored and absent boolean fields default to false, so
 *     an older settings file does not need migrating.
 * FR: Les cles inconnues sont ignorees et les booleens absents valent false,
 *     si bien qu un ancien fichier de reglages n a pas besoin de migration.
 *
 * \param obj EN: Object to read. / FR: Objet a lire.
 * \return EN: The installation described by \a obj.
 *         FR: L installation decrite par \a obj.
 */
UnrealInstall UnrealInstall::fromJson(const QJsonObject &obj)
{
    UnrealInstall v;
    v.version      = obj.value(QStringLiteral("version")).toString();
    v.displayName  = obj.value(QStringLiteral("displayName")).toString();
    v.enginePath   = obj.value(QStringLiteral("enginePath")).toString();
    v.obsolete     = obj.value(QStringLiteral("obsolete")).toBool(false);
    v.autoDetected = obj.value(QStringLiteral("autoDetected")).toBool(false);
    return v;
}

// ── UnrealInstallRegistry ─────────────────────────────────────────────────

/*!
 * \brief EN: Builds an empty registry; settings are loaded later.
 *        FR: Construit un registre vide ; les reglages sont charges ensuite.
 * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
 */
UnrealInstallRegistry::UnrealInstallRegistry(QObject *parent)
    : QObject(parent)
{
}

/*!
 * \brief EN: Linear scan by version label.
 *        FR: Parcours lineaire par libelle de version.
 *
 * EN: The list is short (a handful of engines), so a hash would cost more in
 *     memory and invalidation than it saves in lookups.
 * FR: La liste est courte (quelques engines), un hash couterait donc plus en
 *     memoire et en invalidation qu il n economiserait en recherches.
 *
 * \param version EN: Version label to locate. / FR: Libelle de version a localiser.
 * \return EN: The matching index, or -1. / FR: L index correspondant, ou -1.
 */
int UnrealInstallRegistry::indexOf(const QString &version) const
{
    for (int i = 0; i < m_installs.size(); ++i) {
        if (m_installs.at(i).version == version)
            return i;
    }
    return -1;
}

/*!
 * \brief EN: Membership test built on indexOf().
 *        FR: Test d appartenance construit sur indexOf().
 * \param version EN: Version label to look for. / FR: Libelle de version recherche.
 * \return EN: True when the version is registered.
 *         FR: Vrai quand la version est enregistree.
 */
bool UnrealInstallRegistry::contains(const QString &version) const
{
    return indexOf(version) >= 0;
}

/*!
 * \brief EN: Returns the engine root stored for a version.
 *        FR: Renvoie la racine d engine stockee pour une version.
 * \param version EN: Version label to resolve. / FR: Libelle de version a resoudre.
 * \return EN: The engine path, or an empty string when unknown.
 *         FR: Le chemin d engine, ou une chaine vide si inconnu.
 */
QString UnrealInstallRegistry::enginePathFor(const QString &version) const
{
    const int i = indexOf(version);
    return i >= 0 ? m_installs.at(i).enginePath : QString();
}

/*!
 * \brief EN: Builds the list the version picker should offer.
 *        FR: Construit la liste que le selecteur de version doit proposer.
 *
 * EN: Two conditions are required: not obsolete (the user keeps the entry but
 *     does not want new builds on it) and actually usable (RunUAT.bat exists).
 *     Obsolete-but-usable entries therefore stay resolvable for old jobs
 *     without being offered again.
 * FR: Deux conditions sont requises : non obsolete (l utilisateur garde
 *     l entree mais ne veut plus de nouveaux builds dessus) et reellement
 *     utilisable (RunUAT.bat existe). Une entree obsolete mais utilisable
 *     reste donc resolvable pour les anciens jobs sans etre proposee a nouveau.
 *
 * \return EN: Usable, non-obsolete installations in version order.
 *         FR: Les installations utilisables et non obsoletes, dans l ordre des versions.
 */
QList<UnrealInstall> UnrealInstallRegistry::selectableInstalls() const
{
    QList<UnrealInstall> out;
    for (const UnrealInstall &v : m_installs) {
        if (!v.obsolete && v.isUsable())
            out.append(v);
    }
    return out;
}

/*!
 * \brief EN: Inserts or replaces an installation, normalising its inputs first.
 *        FR: Insere ou remplace une installation, en normalisant d abord ses entrees.
 *
 * EN: Normalisation is what makes the version a reliable identity: trailing
 *     spaces are trimmed and a native engine path is rewritten with forward
 *     slashes and no trailing slash. An update that would not change anything
 *     returns false without emitting changed().
 * FR: La normalisation est ce qui rend la version fiable comme identite : les
 *     espaces finaux sont rognes et un chemin natif est reecrit avec des slashs
 *     et sans slash final. Une mise a jour sans effet renvoie false sans emettre
 *     changed().
 *
 * \param install EN: Installation to add or replace. / FR: Installation a ajouter ou remplacer.
 * \return EN: True when the registry actually changed.
 *         FR: Vrai quand le registre a reellement change.
 */
bool UnrealInstallRegistry::addOrUpdate(const UnrealInstall &install)
{
    if (install.version.trimmed().isEmpty())
        return false;

    UnrealInstall copy = install;
    copy.version    = copy.version.trimmed();
    copy.enginePath = QDir::fromNativeSeparators(copy.enginePath.trimmed());
    while (copy.enginePath.endsWith(QLatin1Char('/')))
        copy.enginePath.chop(1);

    const int i = indexOf(copy.version);
    if (i >= 0) {
        if (m_installs.at(i) == copy)
            return false;
        m_installs[i] = copy;
    } else {
        m_installs.append(copy);
        sortInstalls();
    }

    emit changed();
    return true;
}

/*!
 * \brief EN: Removes one version from the registry.
 *        FR: Retire une version du registre.
 * \param version EN: Version label to remove. / FR: Libelle de version a retirer.
 * \return EN: False when the version was not registered.
 *         FR: Faux quand la version n etait pas enregistree.
 */
bool UnrealInstallRegistry::remove(const QString &version)
{
    const int i = indexOf(version);
    if (i < 0)
        return false;
    m_installs.removeAt(i);
    emit changed();
    return true;
}

/*!
 * \brief EN: Toggles the obsolete flag of one entry.
 *        FR: Bascule le drapeau obsolete d une entree.
 *
 * EN: Obsolete entries are hidden from new builds but kept in the list and in
 *     JSON, because an old job may still need to resolve its engine path.
 * FR: Les entrees obsoletes sont masquees des nouveaux builds mais conservees
 *     dans la liste et en JSON, car un ancien job peut encore devoir resoudre
 *     son chemin d engine.
 *
 * \param version EN: Version label to update. / FR: Libelle de version a mettre a jour.
 * \param obsolete EN: New obsolete state. / FR: Nouvel etat obsolete.
 * \return EN: False when the version is unknown or already in that state.
 *         FR: Faux quand la version est inconnue ou deja dans cet etat.
 */
bool UnrealInstallRegistry::setObsolete(const QString &version, bool obsolete)
{
    const int i = indexOf(version);
    if (i < 0 || m_installs.at(i).obsolete == obsolete)
        return false;
    m_installs[i].obsolete = obsolete;
    emit changed();
    return true;
}

/*!
 * \brief EN: Empties the registry, signalling only on a real change.
 *        FR: Vide le registre, en signalant uniquement un vrai changement.
 */
void UnrealInstallRegistry::clear()
{
    if (m_installs.isEmpty())
        return;
    m_installs.clear();
    emit changed();
}

/*!
 * \brief EN: Adds only the detected versions that are still missing.
 *        FR: N ajoute que les versions detectees encore absentes.
 *
 * EN: A version already present is skipped outright, whatever its path: an
 *     auto-detected installation must never overwrite a path the user chose.
 *     The `autoDetected` flag is set on the copy, not on the input. Sorting and
 *     the change signal happen once, after the whole batch.
 * FR: Une version deja presente est ignoree d office, quel que soit son chemin :
 *     une installation detectee automatiquement ne doit jamais ecraser un chemin
 *     choisi par l utilisateur. Le drapeau `autoDetected` est pose sur la copie,
 *     pas sur l entree d origine. Le tri et le signal de changement ont lieu une
 *     seule fois, apres le lot complet.
 *
 * \param detected EN: Installations found on the machine.
 *                 FR: Installations trouvees sur la machine.
 * \return EN: How many versions were added.
 *         FR: Combien de versions ont ete ajoutees.
 */
int UnrealInstallRegistry::mergeDetected(const QList<UnrealInstall> &detected)
{
    int added = 0;
    for (const UnrealInstall &v : detected) {
        // EN: A path the user set themselves is never overwritten.
        // FR: Un chemin choisi par l utilisateur n est jamais ecrase.
        if (v.version.isEmpty() || contains(v.version))
            continue;
        UnrealInstall copy = v;
        copy.autoDetected = true;
        m_installs.append(copy);
        ++added;
    }

    if (added > 0) {
        sortInstalls();
        emit changed();
    }
    return added;
}

/*!
 * \brief EN: Sorts versions with a numeric-aware collator.
 *        FR: Trie les versions avec un collateur sensible aux nombres.
 *
 * EN: Plain string sorting would place "5.10" before "5.9"; the collator's
 *     numeric mode compares the digit runs by value, which is the order users
 *     expect from engine releases.
 * FR: Un tri de chaines placerait "5.10" avant "5.9" ; le mode numerique du
 *     collateur compare les suites de chiffres par valeur, ce qui correspond a
 *     l ordre attendu par les utilisateurs pour les versions d engine.
 */
void UnrealInstallRegistry::sortInstalls()
{
    // EN: Natural ordering so "5.10" sorts after "5.9", not before it.
    // FR: Ordre naturel pour que "5.10" se classe apres "5.9", et non avant.
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);

    std::sort(m_installs.begin(), m_installs.end(),
              [&collator](const UnrealInstall &a, const UnrealInstall &b) {
                  return collator.compare(a.version, b.version) < 0;
              });
}

/*!
 * \brief EN: Wraps the installations in a single-key JSON object.
 *        FR: Enveloppe les installations dans un objet JSON a une seule cle.
 * \return EN: {"unrealInstalls": [ ... ]} / FR: {"unrealInstalls": [ ... ]}
 */
QJsonObject UnrealInstallRegistry::toJson() const
{
    QJsonArray array;
    for (const UnrealInstall &v : m_installs)
        array.append(v.toJson());
    return QJsonObject{ { QStringLiteral("unrealInstalls"), array } };
}

/*!
 * \brief EN: Rebuilds the list from stored JSON.
 *        FR: Reconstruit la liste depuis du JSON stocke.
 *
 * EN: The registry is replaced wholesale, not merged: this is a load, so what
 *     was persisted is the truth. Entries without a version are dropped rather
 *     than kept as unusable ghosts, and the result is sorted before signalling.
 * FR: Le registre est remplace en bloc, pas fusionne : c est un chargement,
 *     ce qui a ete persiste fait donc foi. Les entrees sans version sont
 *     ecartees plutot que conservees comme des fantomes inutilisables, et le
 *     resultat est trie avant le signal.
 *
 * \param obj EN: Object produced by toJson(). / FR: Objet produit par toJson().
 */
void UnrealInstallRegistry::loadFromJson(const QJsonObject &obj)
{
    m_installs.clear();
    const QJsonArray array = obj.value(QStringLiteral("unrealInstalls")).toArray();
    for (const QJsonValue &v : array) {
        const UnrealInstall install = UnrealInstall::fromJson(v.toObject());
        if (!install.version.isEmpty())
            m_installs.append(install);
    }
    sortInstalls();
    emit changed();
}

// ── UnrealDetector ────────────────────────────────────────────────────────

/*!
 * \brief EN: Extracts "major.minor" from the last path component.
 *        FR: Extrait "majeur.mineur" du dernier composant du chemin.
 *
 * EN: Only the leaf is examined, so a parent folder that happens to contain a
 *     number cannot be mistaken for the engine version. The patch component
 *     Epic appends ("5.4.0") is dropped: every other layer speaks "5.4".
 * FR: Seul le dernier composant est examine, afin qu un dossier parent
 *     contenant un nombre ne soit pas pris pour la version de l engine. Le
 *     composant de correctif ajoute par Epic ("5.4.0") est retire : toutes les
 *     autres couches parlent "5.4".
 *
 * \param enginePath EN: Path to inspect. / FR: Chemin a inspecter.
 * \return EN: The version label, or empty when none is recognisable.
 *         FR: Le libelle de version, ou vide quand aucun n est reconnaissable.
 */
QString UnrealDetector::versionFromPath(const QString &enginePath)
{
    // EN: Matches "UE_5.4", "UE_5.10", "UE 5.4" and bare "5.4" directory names.
    // FR: Reconnait "UE_5.4", "UE_5.10", "UE 5.4" et les noms de dossier "5.4" nus.
    static const QRegularExpression re(
        QStringLiteral(R"((?:UE[_ ]?)?(\d+\.\d+(?:\.\d+)?)$)"),
        QRegularExpression::CaseInsensitiveOption);

    QString path = QDir::fromNativeSeparators(enginePath);
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);

    const QString leaf = path.section(QLatin1Char('/'), -1);
    const auto match = re.match(leaf);
    if (!match.hasMatch())
        return {};

    // EN: Epic ships "5.4.0"; the label used everywhere else is "5.4".
    // FR: Epic livre "5.4.0" ; le libelle utilise partout ailleurs est "5.4".
    const QString full = match.captured(1);
    const QStringList parts = full.split(QLatin1Char('.'));
    if (parts.size() >= 2)
        return parts.at(0) + QLatin1Char('.') + parts.at(1);
    return full;
}

/*!
 * \brief EN: Builds the conventional Launcher manifest path on Windows.
 *        FR: Construit le chemin conventionnel du manifeste du Launcher sous Windows.
 *
 * EN: ProgramData is read from the environment so a relocated or non-C: system
 *     drive still works; the conventional "C:/ProgramData" is only a fallback.
 * FR: ProgramData est lu depuis l environnement afin qu un disque systeme
 *     deplace ou non-C: fonctionne encore ; "C:/ProgramData" n est qu un repli.
 *
 * \return EN: The manifest path on Windows, empty on other platforms.
 *         FR: Le chemin du manifeste sous Windows, vide sur les autres plateformes.
 */
QString UnrealDetector::defaultLauncherManifestPath()
{
#ifdef Q_OS_WIN
    const QString programData =
        qEnvironmentVariable("ProgramData", QStringLiteral("C:/ProgramData"));
    return QDir::fromNativeSeparators(programData)
           + QStringLiteral("/Epic/UnrealEngineLauncher/LauncherInstalled.dat");
#else
    return {};
#endif
}

/*!
 * \brief EN: Scans one directory for Unreal Engine installations.
 *        FR: Analyse un dossier pour y trouver des installations Unreal Engine.
 *
 * EN: Only the immediate subdirectories are considered. A folder is accepted
 *     when its name carries an engine version and it contains a usable
 *     RunUAT.bat; everything else is ignored silently. This is the fallback
 *     for engines missing from Epic's registry or Launcher manifest.
 * FR: Seuls les sous-dossiers immediats sont consideres. Un dossier est accepte
 *     quand son nom porte une version d engine et qu il contient un RunUAT.bat
 *     utilisable ; tout le reste est ignore silencieusement. C est le repli
 *     pour les engines absents du registre Epic ou du manifeste du Launcher.
 *
 * \param root EN: Folder containing `UE_5.x` subdirectories.
 *             FR: Dossier contenant les sous-dossiers `UE_5.x`.
 * \return EN: Usable installations found directly under \a root.
 *         FR: Installations utilisables trouvees directement sous \a root.
 */
QList<UnrealInstall> UnrealDetector::scanInstallRoot(const QString &root)
{
    QList<UnrealInstall> out;
    if (root.isEmpty())
        return out;

    QDir dir(root);
    if (!dir.exists())
        return out;

    const QStringList folders =
        dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &folder : folders) {
        const QString version = versionFromPath(folder);
        if (version.isEmpty())
            continue;

        UnrealInstall install;
        install.version      = version;
        install.displayName  = QStringLiteral("UE ") + version;
        install.enginePath   = QDir::cleanPath(dir.absoluteFilePath(folder));
        install.autoDetected = true;

        // EN: A folder without RunUAT.bat is not an engine we can drive.
        // FR: Un dossier sans RunUAT.bat n est pas un engine que nous pouvons piloter.
        if (install.isUsable())
            out.append(install);
    }

    return out;
}

/*!
 * \brief EN: Conventional folders that may contain Engine installations.
 *        FR: Dossiers conventionnels pouvant contenir des installations d Engine.
 *
 * EN: The Program Files locations cover standard Launcher installs. Every
 *     ready, writable local volume is also probed at `<drive>/Epic Games` and
 *     `<drive>/Program Files/Epic Games`, so an engine installed on D: or E:
 *     is found without hard-coding drive letters. Network shares are skipped:
 *     a disconnected mapping can block directory enumeration.
 * FR: Les emplacements Program Files couvrent les installations Launcher
 *     standard. Chaque volume local pret et inscriptible est aussi sonde a
 *     `<lecteur>/Epic Games` et `<lecteur>/Program Files/Epic Games`, afin
 *     qu un engine installe sur D: ou E: soit trouve sans coder les lettres de
 *     lecteur en dur. Les partages reseau sont ignores : une connexion coupee
 *     peut bloquer l enumeration des dossiers.
 *
 * \return EN: Normalised, de-duplicated candidate roots.
 *         FR: Racines candidates normalisees et dedoublonnees.
 */
QStringList UnrealDetector::commonInstallRoots()
{
    QStringList roots;

    auto add = [&roots](const QString &path) {
        if (path.isEmpty())
            return;
        const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
        if (clean.isEmpty() || clean == QLatin1String("."))
            return;
        if (!roots.contains(clean, Qt::CaseInsensitive))
            roots << clean;
    };

#ifdef Q_OS_WIN
    // EN: ProgramFiles, ProgramFiles(x86) and ProgramW6432 cover 64-bit and
    //     32-bit Launcher installations.
    // FR: ProgramFiles, ProgramFiles(x86) et ProgramW6432 couvrent les
    //     installations Launcher 64 bits et 32 bits.
    for (const char *variable : { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432" }) {
        const QString base = qEnvironmentVariable(variable);
        if (!base.isEmpty())
            add(base + QStringLiteral("/Epic Games"));
    }
#endif

    for (const QStorageInfo &storage : QStorageInfo::mountedVolumes()) {
        if (!storage.isValid() || !storage.isReady() || storage.isReadOnly())
            continue;
        const QString fsType = QString::fromUtf8(storage.fileSystemType());
        if (fsType.compare(QStringLiteral("Network"), Qt::CaseInsensitive) == 0)
            continue;

        const QString root = storage.rootPath();
        if (root.isEmpty())
            continue;

        add(root + QStringLiteral("/Epic Games"));
        add(root + QStringLiteral("/Program Files/Epic Games"));
    }

    return roots;
}

/*!
 * \brief EN: Reads the Launcher manifest and keeps its engine entries.
 *        FR: Lit le manifeste du Launcher et en retient les entrees d engine.
 *
 * EN: Every failure mode is silent and yields an empty list: the manifest is a
 *     convenience, not a requirement, and a machine without Epic's launcher
 *     must still start the application normally.
 * FR: Chaque mode d echec est silencieux et donne une liste vide : le manifeste
 *     est un confort, pas une exigence, et une machine sans launcher Epic doit
 *     tout de meme demarrer l application normalement.
 *
 * \param datPath EN: Manifest path, typically from defaultLauncherManifestPath().
 *                FR: Chemin du manifeste, typiquement issu de defaultLauncherManifestPath().
 * \return EN: One entry per engine whose name or location carries a version.
 *         FR: Une entree par engine dont le nom ou l emplacement porte une version.
 */
QList<UnrealInstall> UnrealDetector::parseLauncherManifest(const QString &datPath)
{
    QList<UnrealInstall> out;

    QFile file(datPath);
    if (!file.open(QIODevice::ReadOnly))
        return out;

    QJsonParseError err {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return out;

    // EN: The manifest lists every Launcher-installed artifact; engines are the
    //     entries whose AppName looks like "UE_5.4".
    // FR: Le manifeste liste tout artefact installe par le Launcher ; les engines
    //     sont les entrees dont l AppName ressemble a "UE_5.4".
    const QJsonArray list =
        doc.object().value(QStringLiteral("InstallationList")).toArray();

    for (const QJsonValue &value : list) {
        const QJsonObject entry = value.toObject();
        const QString location  = entry.value(QStringLiteral("InstallLocation")).toString();
        const QString appName   = entry.value(QStringLiteral("AppName")).toString();

        if (location.isEmpty())
            continue;

        QString version = versionFromPath(appName);
        if (version.isEmpty())
            version = versionFromPath(location);
        if (version.isEmpty())
            continue;

        UnrealInstall install;
        install.version      = version;
        install.displayName  = QStringLiteral("UE ") + version;
        install.enginePath   = QDir::fromNativeSeparators(location);
        install.autoDetected = true;
        out.append(install);
    }

    return out;
}

/*!
 * \brief EN: Combines every discovery source into one de-duplicated list.
 *        FR: Combine toutes les sources de decouverte en une liste dedoublonnee.
 *
 * EN: The Launcher manifest is consulted first, then (on Windows) the Epic
 *     registry keys, which is where source builds and non-Launcher installs
 *     register themselves. Finally the conventional install folders are
 *     scanned, which is the fallback that finds an engine Epic's metadata no
 *     longer lists -- UE 5.8 on a machine whose registry stops at 5.7, for
 *     example. The first source to report a version wins, so a Launcher path is
 *     preferred over a registry or folder duplicate. Entries are only kept when
 *     RunUAT.bat actually exists.
 * FR: Le manifeste du Launcher est consulte d abord, puis (sous Windows) les
 *     cles de registre Epic, ou les builds depuis les sources et les
 *     installations hors Launcher s enregistrent. Enfin, les dossiers
 *     d installation conventionnels sont balayes : c est le repli qui trouve un
 *     engine que les metadonnees d Epic ne listent plus -- UE 5.8 sur une
 *     machine dont le registre s arrete a 5.7, par exemple. La premiere source
 *     a signaler une version l emporte, donc un chemin Launcher est prefere a un
 *     doublon du registre ou d un dossier. Les entrees ne sont retenues que si
 *     RunUAT.bat existe vraiment.
 *
 * \return EN: Every usable installation found, de-duplicated by version.
 *         FR: Toutes les installations utilisables trouvees, dedoublonnees par version.
 */
QList<UnrealInstall> UnrealDetector::detectAll()
{
    QList<UnrealInstall> out;
    QStringList seen;

    auto append = [&out, &seen](const UnrealInstall &v) {
        if (v.version.isEmpty() || seen.contains(v.version))
            return;
        // EN: A path without RunUAT.bat is not an engine we can drive.
        // FR: Un chemin sans RunUAT.bat n est pas un engine que nous pouvons piloter.
        if (!v.isUsable())
            return;
        seen << v.version;
        out.append(v);
    };

    for (const UnrealInstall &v : parseLauncherManifest(defaultLauncherManifestPath()))
        append(v);

#ifdef Q_OS_WIN
    // EN: Source builds and non-Launcher installs register themselves here.
    // FR: Les builds depuis les sources et les installations hors Launcher s enregistrent ici.
    QSettings epic(QStringLiteral(R"(HKEY_LOCAL_MACHINE\SOFTWARE\EpicGames\Unreal Engine)"),
                   QSettings::NativeFormat);
    const QStringList keys = epic.childGroups();
    for (const QString &key : keys) {
        const QString dir =
            epic.value(key + QStringLiteral("/InstalledDirectory")).toString();
        if (dir.isEmpty())
            continue;

        UnrealInstall install;
        // EN: Registry keys are already version labels; parse them when possible, keep them otherwise.
        // FR: Les cles de registre sont deja des libelles de version ; les analyser si possible, les garder sinon.
        install.version      = versionFromPath(key).isEmpty() ? key : versionFromPath(key);
        install.displayName  = QStringLiteral("UE ") + install.version;
        install.enginePath   = QDir::fromNativeSeparators(dir);
        install.autoDetected = true;
        append(install);
    }
#endif

    // EN: Last resort: scan the conventional folders. This is what finds an
    //     engine the registry and the Launcher manifest no longer mention.
    // FR: Dernier recours : balayer les dossiers conventionnels. C est ce qui
    //     trouve un engine que le registre et le manifeste du Launcher ne
    //     mentionnent plus.
    for (const QString &root : commonInstallRoots()) {
        for (const UnrealInstall &install : scanInstallRoot(root))
            append(install);
    }

    return out;
}

} // namespace pb
