// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "UnrealInstall.h"

#include <QList>
#include <QObject>

namespace pb {

/*!
 * \brief EN: The set of Unreal Engine installations the user can build against.
 *        FR: L ensemble des installations d Unreal Engine avec lesquelles l utilisateur peut construire.
 *
 * EN: Replaces the five hard-coded ubtPath5x properties. Installations are
 *     added, edited and removed at runtime and persisted as JSON, so a new
 *     engine release only needs a path, never a rebuild.
 *
 *     Identity is the version string: adding "5.4" twice updates the existing
 *     entry rather than creating a duplicate, which is what makes merging
 *     auto-detected installations with hand-added ones safe.
 *
 * FR: Remplace les cinq proprietes ubtPath5x codees en dur. Les installations
 *     sont ajoutees, modifiees et supprimees a l execution puis persistees en
 *     JSON : une nouvelle version d engine ne demande qu un chemin, jamais
 *     une recompilation.
 *
 *     L identite est la chaine de version : ajouter "5.4" deux fois met a
 *     jour l entree existante au lieu de creer un doublon, ce qui rend sure
 *     la fusion des installations detectees avec celles saisies a la main.
 */
class UnrealInstallRegistry : public QObject
{
    Q_OBJECT

public:
    /*!
     * \brief EN: Creates an empty registry.
     *        FR: Cree un registre vide.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit UnrealInstallRegistry(QObject *parent = nullptr);

    // ── Query ─────────────────────────────────────────────────────────────

    /*!
     * \brief EN: Every installation, including obsolete and unusable ones.
     *        FR: Toutes les installations, y compris obsoletes et inutilisables.
     * \return EN: The internal list, sorted by version. / FR: La liste interne, triee par version.
     */
    QList<UnrealInstall> installs() const { return m_installs; }

    /*!
     * \brief EN: Installations that are usable and not marked obsolete.
     *        FR: Installations utilisables et non marquees obsoletes.
     *
     * EN: This is what the build UI offers: a path without RunUAT.bat or an
     *     installation the user retired never appears in the version picker.
     * FR: C est ce que propose l UI de build : un chemin sans RunUAT.bat ou une
     *     installation mise au rebut n apparait jamais dans le selecteur.
     *
     * \return EN: The selectable installations, in version order.
     *         FR: Les installations selectionnables, dans l ordre des versions.
     */
    QList<UnrealInstall> selectableInstalls() const;

    /*!
     * \brief EN: Engine root for \a version, or empty when unknown.
     *        FR: Racine de l engine pour \a version, ou vide si inconnue.
     * \param version EN: Version label such as "5.4". / FR: Libelle de version tel que "5.4".
     * \return EN: The stored engine path, or an empty string.
     *         FR: Le chemin d engine stocke, ou une chaine vide.
     */
    QString enginePathFor(const QString &version) const;

    /*!
     * \brief EN: True when \a version is already registered.
     *        FR: Vrai quand \a version est deja enregistree.
     * \param version EN: Version label to look for. / FR: Libelle de version recherche.
     * \return EN: True when the version exists. / FR: Vrai quand la version existe.
     */
    bool contains(const QString &version) const;

    /*!
     * \brief EN: Number of registered installations.
     *        FR: Nombre d installations enregistrees.
     * \return EN: The list size, as an int for QML. / FR: La taille de la liste, en int pour QML.
     */
    int  count() const { return int(m_installs.size()); }

    // ── Mutation ──────────────────────────────────────────────────────────

    /*!
     * \brief EN: Add \a install, or update the existing entry with the same version.
     *        FR: Ajoute \a install, ou met a jour l entree de meme version.
     *
     * EN: The version is trimmed and the engine path is normalised (native
     *     separators, no trailing slash) before comparison, so "5.4 " and
     *     "C:/UE_5.4/" land on the existing entry. No signal is emitted when
     *     nothing changed.
     * FR: La version est rognee et le chemin d engine normalise (separateurs
     *     natifs, sans slash final) avant comparaison, afin que "5.4 " et
     *     "C:/UE_5.4/" retombent sur l entree existante. Aucun signal n est
     *     emis quand rien n a change.
     *
     * \param install EN: Installation to add or replace. / FR: Installation a ajouter ou remplacer.
     * \return EN: true when something actually changed.
     *         FR: true quand quelque chose a reellement change.
     */
    bool addOrUpdate(const UnrealInstall &install);

    /*!
     * \brief EN: Removes the installation registered under \a version.
     *        FR: Retire l installation enregistree sous \a version.
     * \param version EN: Version label to remove. / FR: Libelle de version a retirer.
     * \return EN: True when an entry was removed. / FR: Vrai quand une entree a ete retiree.
     */
    bool remove(const QString &version);

    /*!
     * \brief EN: Marks an installation obsolete, or brings it back.
     *        FR: Marque une installation obsolete, ou la reactive.
     *
     * EN: Obsolete entries are kept so old jobs still resolve their engine
     *     path; they are simply hidden from new builds.
     * FR: Les entrees obsoletes sont conservees pour que les anciens jobs
     *     resolvent encore leur chemin d engine ; elles sont seulement masquees
     *     des nouveaux builds.
     *
     * \param version EN: Version label to update. / FR: Libelle de version a mettre a jour.
     * \param obsolete EN: New obsolete state. / FR: Nouvel etat obsolete.
     * \return EN: True when the state actually changed.
     *         FR: Vrai quand l etat a reellement change.
     */
    bool setObsolete(const QString &version, bool obsolete);

    /*!
     * \brief EN: Removes every installation.
     *        FR: Retire toutes les installations.
     *
     * EN: Emits changed() only when the registry was not already empty.
     * FR: N emet changed() que si le registre n etait pas deja vide.
     */
    void clear();

    /*!
     * \brief EN: Merge detected installations into the registry.
     *        FR: Fusionne les installations detectees dans le registre.
     *
     * EN: Hand-edited entries win: a detected installation never overwrites a
     *     path the user set themselves, it only fills in versions that are
     *     missing. Returns the number of entries added.
     * FR: Les entrees editees a la main l emportent : une installation detectee
     *     n ecrase jamais un chemin choisi par l utilisateur, elle ne comble que
     *     les versions manquantes. Renvoie le nombre d entrees ajoutees.
     *
     * \param detected EN: Installations found by UnrealDetector.
     *                 FR: Installations trouvees par UnrealDetector.
     * \return EN: How many versions were newly added.
     *         FR: Combien de versions ont ete ajoutees.
     */
    int mergeDetected(const QList<UnrealInstall> &detected);

    // ── Persistence ───────────────────────────────────────────────────────

    /*!
     * \brief EN: Serialises the registry for settings storage.
     *        FR: Serialise le registre pour le stockage des reglages.
     * \return EN: {"unrealInstalls": [...]} / FR: {"unrealInstalls": [...]}
     */
    QJsonObject toJson() const;

    /*!
     * \brief EN: Replaces the registry contents from stored JSON.
     *        FR: Remplace le contenu du registre depuis du JSON stocke.
     *
     * EN: Entries without a version are skipped, the list is re-sorted and
     *     changed() is emitted, even when the load produced the same set.
     * FR: Les entrees sans version sont ignorees, la liste est retriee et
     *     changed() est emis, meme si le chargement a produit le meme ensemble.
     *
     * \param obj EN: Object previously produced by toJson().
     *            FR: Objet precedemment produit par toJson().
     */
    void        loadFromJson(const QJsonObject &obj);

signals:
    /*!
     * \brief EN: Emitted whenever the installation list or one of its entries changes.
     *        FR: Emis des que la liste des installations ou l une de ses entrees change.
     */
    void changed();

private:
    /*!
     * \brief EN: Index of \a version, or -1.
     *        FR: Index de \a version, ou -1.
     * \param version EN: Version label to locate. / FR: Libelle de version a localiser.
     * \return EN: The list index, or -1 when absent. / FR: L index dans la liste, ou -1 si absent.
     */
    int indexOf(const QString &version) const;

    /*!
     * \brief EN: Keep the list ordered by version, newest engine last.
     *        FR: Garde la liste triee par version, l engine le plus recent en dernier.
     *
     * EN: Uses a numeric-aware collator so "5.10" follows "5.9" instead of
     *     sorting before it as plain text would.
     * FR: Utilise un collateur sensible aux nombres pour que "5.10" suive
     *     "5.9" au lieu de le preceder comme le ferait un tri texte.
     */
    void sortInstalls();

    //! EN: Installations, kept sorted by version. / FR: Installations, triees par version.
    QList<UnrealInstall> m_installs;
};

/*!
 * \brief EN: Finds Unreal Engine installations already present on the machine.
 *        FR: Trouve les installations d Unreal Engine deja presentes sur la machine.
 *
 * EN: Pure discovery, kept separate from the registry so it can be tested by
 *     pointing it at fixture data instead of the real system. Three sources are
 *     consulted on Windows: the Epic Launcher's LauncherInstalled.dat, the
 *     per-version registry keys Epic writes for engine associations, and the
 *     conventional install folders (`Program Files/Epic Games`, `<drive>/Epic
 *     Games`). The folder scan is the fallback that finds an engine Epic's
 *     metadata no longer lists.
 *
 *     This is a convenience the legacy application never had -- there, every
 *     path was typed by hand.
 *
 * FR: Pure decouverte, separee du registre pour pouvoir etre testee en la
 *     pointant vers des donnees de fixture plutot que vers le systeme reel.
 *     Trois sources sont consultees sous Windows : le LauncherInstalled.dat de
 *     l Epic Launcher, les cles de registre par version qu Epic ecrit pour les
 *     associations d engine, et les dossiers d installation conventionnels
 *     (`Program Files/Epic Games`, `<lecteur>/Epic Games`). Le balayage des
 *     dossiers est le repli qui trouve un engine que les metadonnees d Epic ne
 *     listent plus.
 *
 *     C est un confort que le logiciel legacy n avait pas : chaque chemin y
 *     etait saisi a la main.
 */
class UnrealDetector
{
public:
    /*!
     * \brief EN: Everything findable on this machine, de-duplicated by version.
     *        FR: Tout ce qui est trouvable sur cette machine, dedoublonne par version.
     *
     * EN: Consults the Launcher manifest, the Epic registry keys (on Windows)
     *     and the conventional install folders. Only entries with a usable
     *     RunUAT.bat survive; the first source to report a version wins.
     * FR: Consulte le manifeste du Launcher, les cles de registre Epic (sous
     *     Windows) et les dossiers d installation conventionnels. Seules les
     *     entrees avec un RunUAT.bat utilisable sont retenues ; la premiere
     *     source a signaler une version l emporte.
     *
     * \return EN: Detected installations, empty when nothing usable was found.
     *         FR: Installations detectees, vide quand rien d utilisable n a ete trouve.
     */
    static QList<UnrealInstall> detectAll();

    /*!
     * \brief EN: Installations listed in the Epic Launcher manifest at \a datPath.
     *        FR: Installations listees dans le manifeste Epic Launcher a \a datPath.
     *
     * EN: Parses LauncherInstalled.dat and keeps entries whose `AppName` (or
     *     install location) carries an engine version. A missing, unreadable
     *     or malformed file yields an empty list rather than an error.
     * FR: Analyse LauncherInstalled.dat et retient les entrees dont `AppName`
     *     (ou le chemin d installation) porte une version d engine. Un fichier
     *     absent, illisible ou malforme donne une liste vide plutot qu une erreur.
     *
     * \param datPath EN: Path to LauncherInstalled.dat. / FR: Chemin de LauncherInstalled.dat.
     * \return EN: The installations found in the manifest.
     *         FR: Les installations trouvees dans le manifeste.
     */
    static QList<UnrealInstall> parseLauncherManifest(const QString &datPath);

    /*!
     * \brief EN: Default location of the Epic Launcher manifest, or empty.
     *        FR: Emplacement par defaut du manifeste Epic Launcher, ou vide.
     *
     * EN: Resolves %ProgramData%/Epic/UnrealEngineLauncher/LauncherInstalled.dat
     *     on Windows; other platforms have no Launcher manifest.
     * FR: Resout %ProgramData%/Epic/UnrealEngineLauncher/LauncherInstalled.dat
     *     sous Windows ; les autres plateformes n ont pas de manifeste Launcher.
     *
     * \return EN: The manifest path on Windows, an empty string elsewhere.
     *         FR: Le chemin du manifeste sous Windows, une chaine vide ailleurs.
     */
    static QString defaultLauncherManifestPath();

    /*!
     * \brief EN: Scans one directory for Unreal Engine installations.
     *        FR: Analyse un dossier pour y trouver des installations Unreal Engine.
     *
     * EN: Looks at the immediate subdirectories, keeps those whose name carries
     *     an engine version (`UE_5.8`, `5.8`, ...), and accepts them only when
     *     RunUAT.bat exists. This is what finds an engine that Epic's registry
     *     and Launcher manifest no longer mention -- for example UE 5.8 when the
     *     registry stops at 5.7 and LauncherInstalled.dat is absent.
     * FR: Examine les sous-dossiers immediats, retient ceux dont le nom porte
     *     une version d engine (`UE_5.8`, `5.8`, ...) et ne les accepte que si
     *     RunUAT.bat existe. C est ce qui trouve un engine que le registre Epic
     *     et le manifeste du Launcher ne mentionnent plus -- par exemple UE 5.8
     *     quand le registre s arrete a 5.7 et que LauncherInstalled.dat est absent.
     *
     * \param root EN: Folder containing `UE_5.x` subdirectories.
     *             FR: Dossier contenant les sous-dossiers `UE_5.x`.
     * \return EN: Usable installations found directly under \a root.
     *         FR: Installations utilisables trouvees directement sous \a root.
     */
    static QList<UnrealInstall> scanInstallRoot(const QString &root);

    /*!
     * \brief EN: Conventional folders that may contain Engine installations.
     *        FR: Dossiers conventionnels pouvant contenir des installations d Engine.
     *
     * EN: Covers the Program Files locations and every ready, writable local
     *     volume (`<drive>/Epic Games`, `<drive>/Program Files/Epic Games`).
     *     Network shares are skipped because a disconnected mapping can block
     *     directory enumeration.
     * FR: Couvre les emplacements Program Files et chaque volume local pret et
     *     inscriptible (`<lecteur>/Epic Games`, `<lecteur>/Program Files/Epic Games`).
     *     Les partages reseau sont ignores car une connexion coupee peut bloquer
     *     l enumeration des dossiers.
     *
     * \return EN: Normalised, de-duplicated candidate roots.
     *         FR: Racines candidates normalisees et dedoublonnees.
     */
    static QStringList commonInstallRoots();

    /*!
     * \brief EN: Derive a version label from an install path.
     *        FR: Derive un libelle de version depuis un chemin d installation.
     *
     * EN: "C:/Program Files/Epic Games/UE_5.4" yields "5.4". Returns empty when
     *     the path carries no recognisable version.
     * FR: "C:/Program Files/Epic Games/UE_5.4" donne "5.4". Renvoie vide quand
     *     le chemin ne porte aucune version reconnaissable.
     *
     * \param enginePath EN: Engine root or a leaf directory name.
     *                   FR: Racine d engine ou nom de dossier terminal.
     * \return EN: "major.minor", or empty when no version was found.
     *         FR: "majeur.mineur", ou vide quand aucune version n a ete trouvee.
     */
    static QString versionFromPath(const QString &enginePath);
};

} // namespace pb
