#ifndef JOBSTORAGE_H
#define JOBSTORAGE_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QList>

class BuildJob;
class BuildJobModel;

/*
 * ════════════════════════════════════════════════════════════════════
 *  JobStorage — Disk persistence of the build queue
 * ════════════════════════════════════════════════════════════════════
 *
 * EN:
 *  Reads and writes a jobs.json file in the application data folder,
 *  resolved automatically by Qt for each OS:
 *
 *    Windows : C:/Users/<user>/AppData/Roaming/Mecanes/PluginBuilderNextGen/jobs.json
 *    Linux   : ~/.local/share/Mecanes/PluginBuilderNextGen/jobs.json
 *    macOS   : ~/Library/Application Support/Mecanes/PluginBuilderNextGen/jobs.json
 *
 *  WHEN IT IS CALLED:
 *    - At application startup : load() fills BuildJobModel from the file
 *    - After each action       : BuildQueue calls save() after addJob,
 *                                removeJob, updateJob, etc.
 *
 * FR:
 *  Lit et écrit un fichier jobs.json dans le dossier de données
 *  de l'application, calculé automatiquement par Qt selon l'OS :
 *
 *    Windows : C:/Users/<user>/AppData/Roaming/Mecanes/PluginBuilderNextGen/jobs.json
 *    Linux   : ~/.local/share/Mecanes/PluginBuilderNextGen/jobs.json
 *    macOS   : ~/Library/Application Support/Mecanes/PluginBuilderNextGen/jobs.json
 *
 *  QUAND EST-ELLE APPELÉE :
 *    - Au démarrage de l'app : load() remplit BuildJobModel depuis le fichier
 *    - Après chaque action    : BuildQueue appelle save() après addJob,
 *                               removeJob, updateJob, etc.
 *
 *  jobs.json FORMAT / FORMAT jobs.json (example / exemple):
 *    {
 *      "jobs": [
 *        {
 *          "id": "a1b2c3d4-...",
 *          "name": "EOSAuth",
 *          "version": "1.0",
 *          "pluginPath": "C:/Projects/EOSAuth/EOSAuth.uplugin",
 *          "ueVersions": ["5.3", "5.4"],
 *          "platforms": ["Win64"],
 *          "status": "queued",
 *          ...
 *        }
 *      ]
 *    }
 * ════════════════════════════════════════════════════════════════════
 */


/**
 * @class JobStorage
 * @brief EN: Persistence layer that reads and writes the build queue as a single
 *        JSON document, with atomic writes, `.bak` rotation and quarantining of
 *        corrupt files.
 *        FR: Couche de persistance qui lit et écrit la file de builds dans un
 *        unique document JSON, avec écriture atomique, rotation `.bak` et mise en
 *        quarantaine des fichiers corrompus.
 *
 * EN: JobStorage sits between BuildJobModel (the live QAbstractListModel used by
 *     the queue) and one file, `jobs.json`, located in the platform application
 *     data directory. It contains no business logic: it only converts the model to
 *     JSON, writes it safely, reads it back and rebuilds BuildJob instances.
 * FR: JobStorage se place entre BuildJobModel (le QAbstractListModel vivant
 *     utilisé par la file) et un seul fichier, `jobs.json`, situé dans le dossier
 *     de données applicatif de la plateforme. Il ne contient aucune logique métier :
 *     il convertit le modèle en JSON, l'écrit de façon sûre, le relit et reconstruit
 *     les instances BuildJob.
 *
 * EN: Safety guarantees: (1) writes go through QSaveFile, so a crash cannot leave a
 *     half-written `jobs.json`; (2) the previous file is copied to `jobs.json.bak`
 *     before each save; (3) a file that cannot be parsed, or that exceeds the size
 *     or job-count limits, is renamed to `jobs.json.corrupt-<timestamp>` instead of
 *     being deleted; (4) a failed load never clears the in-memory queue.
 * FR: Garanties de sûreté : (1) les écritures passent par QSaveFile, un crash ne
 *     peut donc pas laisser un `jobs.json` à moitié écrit ; (2) le fichier précédent
 *     est copié en `jobs.json.bak` avant chaque sauvegarde ; (3) un fichier
 *     illisible, ou dépassant les limites de taille ou de nombre de jobs, est renommé
 *     en `jobs.json.corrupt-<horodatage>` au lieu d'être supprimé ; (4) un chargement
 *     raté ne vide jamais la file en mémoire.
 *
 * EN: The class is not thread-safe; it is meant to be used from the GUI thread only.
 * FR: La classe n'est pas réentrante ; elle est prévue pour le thread GUI uniquement.
 */
class JobStorage : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief EN: Builds the storage on the platform application data directory.
     *        FR: Construit le stockage sur le dossier de données applicatif de la plateforme.
     *
     * EN: The target directory comes from QStandardPaths::AppDataLocation, which Qt
     *     resolves per OS (Roaming AppData on Windows, ~/.local/share on Linux,
     *     ~/Library/Application Support on macOS). The directory is created eagerly
     *     so later saves cannot fail on a missing parent. If Qt returns an empty
     *     location, the file name degrades to a relative "jobs.json" in the current
     *     working directory instead of aborting.
     * FR: Le dossier cible vient de QStandardPaths::AppDataLocation, que Qt résout
     *     selon l'OS (Roaming AppData sous Windows, ~/.local/share sous Linux,
     *     ~/Library/Application Support sous macOS). Le dossier est créé
     *     immédiatement pour que les sauvegardes ultérieures n'échouent pas faute de
     *     parent. Si Qt renvoie un emplacement vide, le nom de fichier dégénère en
     *     "jobs.json" relatif au répertoire courant au lieu d'échouer.
     *
     * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
     */
    explicit JobStorage(QObject *parent = nullptr);
    /**
     * @brief EN: Builds the storage on an explicit file path (test / tooling hook).
     *        FR: Construit le stockage sur un chemin de fichier explicite (crochet
     *        pour les tests et l'outillage).
     *
     * EN: The parent directory of `filePath` is created if needed. This overload lets
     *     unit tests redirect persistence to a temporary directory without touching
     *     the user's real `jobs.json`.
     * FR: Le dossier parent de `filePath` est créé si nécessaire. Cette surcharge
     *     permet aux tests unitaires de rediriger la persistance vers un dossier
     *     temporaire sans toucher au vrai `jobs.json` de l'utilisateur.
     *
     * @param filePath EN: Complete path of the JSON file to manage.
     *                 FR: Chemin complet du fichier JSON à gérer.
     * @param parent   EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
     */
    // EN: Constructor used by tests to inject a temporary path.
    // FR: Constructeur utilisé par les tests pour injecter un chemin temporaire.
    explicit JobStorage(const QString &filePath, QObject *parent = nullptr);

    /**
     * @brief EN: Serialises every job of the model and writes the JSON file atomically.
     *        FR: Sérialise tous les jobs du modèle et écrit le fichier JSON de façon atomique.
     *
     * EN: The previous file, if any, is first copied to `<path>.bak`; the new content
     *     is then written through QSaveFile, which flushes to a temporary file and
     *     renames it only on commit. Any failure (no path, uncreatable directory,
     *     open error, short write, commit error) emits saveError() with a human
     *     readable reason and returns false, leaving the old file intact.
     * FR: Le fichier précédent, s'il existe, est d'abord copié en `<chemin>.bak` ;
     *     le nouveau contenu est ensuite écrit via QSaveFile, qui vide dans un fichier
     *     temporaire et ne le renomme qu'au commit. Toute erreur (chemin absent,
     *     dossier incréable, ouverture impossible, écriture partielle, échec du
     *     commit) émet saveError() avec une raison lisible et retourne false en
     *     laissant l'ancien fichier intact.
     *
     * @param model EN: Source model; its jobs are exported in order.
     *              FR: Modèle source ; ses jobs sont exportés dans l'ordre.
     * @return EN: true when the file was committed, false otherwise.
     *         FR: true si le fichier a été validé (commit), false sinon.
     */
    /*
     * EN: save — serialises every job of the model to JSON and writes the file.
     *     Returns false when the write fails (full disk, permissions...).
     *     On error, the saveError() signal is emitted.
     * FR: save : sérialise tous les jobs du modèle en JSON et écrit le fichier.
     *        Retourne false si l'écriture échoue (disque plein, droits...).
     *        En cas d'erreur, le signal saveError() est émis.
     */
    bool save(const BuildJobModel *model);

    /**
     * @brief EN: Reads the JSON file and repopulates the model with the jobs found.
     *        FR: Lit le fichier JSON et repeuple le modèle avec les jobs trouvés.
     *
     * EN: A missing file is not an error (first launch): the method returns true and
     *     leaves the model untouched. Any job whose persisted status was "building"
     *     is demoted to "queued", because a build cannot survive an application
     *     restart. If the file is larger than 16 MiB or cannot be parsed, the file is
     *     quarantined and the existing in-memory queue is preserved.
     * FR: Un fichier absent n'est pas une erreur (premier lancement) : la méthode
     *     retourne true et laisse le modèle intact. Tout job dont le statut persisté
     *     était "building" est rétrogradé en "queued", car un build ne survit pas au
     *     redémarrage de l'application. Si le fichier dépasse 16 Mio ou est illisible,
     *     il est mis en quarantaine et la file en mémoire est conservée.
     *
     * @param model EN: Destination model, fully replaced only on success.
     *              FR: Modèle de destination, entièrement remplacé en cas de succès seulement.
     * @return EN: true when the file is absent or successfully parsed, false on error.
     *         FR: true si le fichier est absent ou correctement analysé, false en cas d'erreur.
     */
    /*
     * EN: load — reads the JSON file and repopulates the model with the jobs found.
     *     Jobs whose status was "building" are reset to "queued" because the build was
     *     interrupted by the application shutdown.
     *     Returns false if the file does not exist or is corrupt.
     *     (implementation note: an absent file is treated as a normal first launch and
     *     returns true; only an unreadable or corrupt file returns false.)
     * FR: load : lit le fichier JSON et remplit le modèle avec les jobs trouvés.
     *        Les jobs dont le status était "building" sont remis à "queued"
     *        car le build a été interrompu par la fermeture de l'app.
     *        Retourne false si le fichier n'existe pas ou est corrompu.
     *        (note d'implémentation : un fichier absent est traité comme un premier
     *        lancement normal et retourne true ; seul un fichier illisible ou corrompu
     *        retourne false.)
     */
    bool load(BuildJobModel *model);

    /**
     * @brief EN: Returns the absolute path of the managed `jobs.json` file.
     *        FR: Retourne le chemin absolu du fichier `jobs.json` géré.
     *
     * EN: Mainly used by the UI to display or open the storage location. Marked
     *     Q_INVOKABLE so QML can call it directly (Tools → Open logs style actions).
     * FR: Sert surtout à l'UI pour afficher ou ouvrir l'emplacement du stockage.
     *     Marquée Q_INVOKABLE pour être appelable directement depuis le QML (actions
     *     du type Tools → Open logs).
     *
     * @return EN: The path stored at construction time; possibly empty if the
     *             injected path was empty.
     *         FR: Le chemin mémorisé à la construction ; éventuellement vide si le
     *             chemin injecté était vide.
     */
    /*
     * EN: storagePath — returns the full path of the jobs.json file.
     *     Useful to display it in the UI (Tools → Open logs menu).
     *     Q_INVOKABLE → callable from QML when needed.
     * FR: storagePath : retourne le chemin complet du fichier jobs.json.
     *              Utile pour l'afficher dans l'UI (menu Tools → Open logs).
     *              Q_INVOKABLE → appelable depuis le QML si besoin.
     */
    Q_INVOKABLE QString storagePath() const;

    /**
     * @brief EN: Writes the model to a user-chosen file, reusing the same JSON format
     *        and atomic write path as save().
     *        FR: Écrit le modèle vers un fichier choisi par l'utilisateur, en
     *        réutilisant le même format JSON et la même écriture atomique que save().
     *
     * EN: A ".json" extension is appended when missing (case-insensitive check), so
     *     the exported file is directly importable and shareable between machines.
     * FR: L'extension ".json" est ajoutée si elle manque (test insensible à la casse),
     *     afin que le fichier exporté soit directement réimportable et partageable
     *     entre machines.
     *
     * @param model    EN: Source model. / FR: Modèle source.
     * @param filePath EN: Destination path; ".json" is appended if absent.
     *                 FR: Chemin de destination ; ".json" est ajouté s'il est absent.
     * @return EN: true when the file was committed, false on invalid input or I/O error.
     *         FR: true si le fichier a été validé, false si l'entrée est invalide ou
     *         en cas d'erreur d'E/S.
     */
    /*
     * EN: exportToFile / importFromFile — for the Data → Export / Import menu.
     *     Same JSON format, but to a path chosen by the user.
     *     Lets a queue be shared between machines.
     * FR: exportToFile / importFromFile : pour le menu Data → Export / Import.
     * Même format JSON, mais vers un chemin choisi par l'utilisateur.
     * Permet de partager une queue entre machines.
     */
    bool exportToFile  (const BuildJobModel *model, const QString &filePath);
    /**
     * @brief EN: Loads a previously exported file into the model, without touching
     *        the managed `jobs.json` and without quarantining anything.
     *        FR: Charge un fichier précédemment exporté dans le modèle, sans toucher
     *        au `jobs.json` géré et sans mettre quoi que ce soit en quarantaine.
     *
     * EN: The same 16 MiB / 5000-job limits and the "building → queued" demotion
     *     apply. On any error the current model is preserved and loadError() is
     *     emitted; the file is never renamed, since it belongs to the user.
     * FR: Les mêmes limites de 16 Mio / 5000 jobs et la rétrogradation
     *     "building → queued" s'appliquent. En cas d'erreur le modèle courant est
     *     conservé et loadError() est émis ; le fichier n'est jamais renommé, car il
     *     appartient à l'utilisateur.
     *
     * @param model    EN: Destination model. / FR: Modèle de destination.
     * @param filePath EN: Path of the file to import. / FR: Chemin du fichier à importer.
     * @return EN: true when the file was parsed and the model replaced, false otherwise.
     *         FR: true si le fichier a été analysé et le modèle remplacé, false sinon.
     */
    bool importFromFile(BuildJobModel       *model, const QString &filePath);

signals:
    /**
     * @brief EN: Emitted whenever a write fails, with the reason in plain English.
     *        FR: Émis à chaque échec d'écriture, avec la raison en clair.
     *
     * EN: Covers a missing destination, an uncreatable directory, an open failure, a
     *     short write and a failed commit.
     * FR: Couvre une destination absente, un dossier incréable, un échec d'ouverture,
     *     une écriture partielle et un commit raté.
     *
     * @param reason EN: Human readable cause, suitable for a log or a status bar.
     *               FR: Cause lisible, utilisable dans un log ou une barre d'état.
     */
    // EN: Emitted if save() or load() fails, with the reason in plain text.
    // FR: Émis si save() ou load() échoue, avec la raison en clair
    void saveError(const QString &reason);
    /**
     * @brief EN: Emitted when the stored file cannot be read, parsed, or when it
     *        exceeds the size or job-count limits.
     *        FR: Émis quand le fichier stocké ne peut être lu, analysé, ou quand il
     *        dépasse les limites de taille ou de nombre de jobs.
     *
     * EN: Also emitted if quarantining the corrupt file fails (locked file), and by
     *     importFromFile() when the user-chosen file is invalid.
     * FR: Émis aussi si la mise en quarantaine du fichier corrompu échoue (fichier
     *     verrouillé), et par importFromFile() lorsque le fichier choisi est invalide.
     *
     * @param reason EN: Human readable cause. / FR: Cause lisible.
     */
    void loadError(const QString &reason);

private:
    // EN: Path computed once in the constructor, reused afterwards.
    // FR: Chemin calculé une fois dans le constructeur, réutilisé ensuite
    QString m_filePath; ///< EN: Absolute path of `jobs.json`, resolved once in the constructor and reused by every read/write. / FR: Chemin absolu de `jobs.json`, résolu une fois dans le constructeur et réutilisé par toutes les lectures/écritures.

    /**
     * @brief EN: Parses a JSON payload into freshly allocated BuildJob objects.
     *        FR: Analyse une charge JSON en objets BuildJob fraîchement alloués.
     *
     * EN: Accepts both the current root object `{ "schemaVersion": 1, "jobs": [...] }`
     *     and the legacy root array produced by older exports. Non-object array
     *     entries and entries BuildJob::fromJson() rejects are skipped. Duplicate or
     *     empty identifiers are rewritten with a new UUID so the model invariant holds.
     * FR: Accepte à la fois l'objet racine actuel `{ "schemaVersion": 1, "jobs": [...] }`
     *     et le tableau racine hérité des anciens exports. Les éléments non-objets et
     *     ceux rejetés par BuildJob::fromJson() sont ignorés. Les identifiants
     *     dupliqués ou vides sont réécrits avec un nouvel UUID pour préserver
     *     l'invariant du modèle.
     *
     * @param data EN: Raw bytes read from the file. / FR: Octets bruts lus dans le fichier.
     * @param out  EN: Receives the parsed jobs; cleared first, then appended to.
     *             FR: Reçoit les jobs analysés ; vidé d'abord, puis rempli.
     * @return EN: false when the JSON is malformed or has an unexpected shape.
     *         FR: false si le JSON est malformé ou de forme inattendue.
     */
    // EN: Private helpers: separation between business logic and the JSON format.
    // FR: Helpers privés : séparation entre la logique métier et le format JSON
    bool             parseJson    (const QByteArray &data, QList<BuildJob*> &out);
    /**
     * @brief EN: Builds the complete JSON document (indented) from the model.
     *        FR: Construit le document JSON complet (indenté) à partir du modèle.
     *
     * EN: Each job is delegated to BuildJob::toJson(); the root also carries
     *     `"schemaVersion": 1` so future migrations can branch on it.
     * FR: Chaque job est délégué à BuildJob::toJson() ; la racine porte aussi
     *     `"schemaVersion": 1` afin que les futures migrations puissent s'y brancher.
     *
     * @param model EN: Model to serialise; assumed non-null by the caller.
     *              FR: Modèle à sérialiser ; supposé non nul par l'appelant.
     * @return EN: UTF-8 JSON bytes, indented for human readability and diffs.
     *         FR: Octets JSON UTF-8, indentés pour la lisibilité et les diffs.
     */
    QByteArray       serializeJson(const BuildJobModel *model) const;
    /**
     * @brief EN: Writes `data` to `filePath` atomically, rotating the previous file
     *        to `<filePath>.bak` first.
     *        FR: Écrit `data` dans `filePath` de façon atomique, en faisant d'abord
     *        tourner le fichier précédent vers `<filePath>.bak`.
     *
     * EN: Shared by save() and exportToFile(). The directory is created on demand,
     *     stale backups are removed before copying, and QSaveFile guarantees that the
     *     destination is either the old content or the new one, never a truncated mix.
     * FR: Partagée par save() et exportToFile(). Le dossier est créé à la demande,
     *     les sauvegardes obsolètes sont supprimées avant la copie, et QSaveFile
     *     garantit que la destination contient soit l'ancien contenu, soit le nouveau,
     *     jamais un mélange tronqué.
     *
     * @param data     EN: Serialised JSON payload. / FR: Charge JSON sérialisée.
     * @param filePath EN: Destination file. / FR: Fichier de destination.
     * @return EN: true on successful commit, false after emitting saveError().
     *         FR: true si le commit réussit, false après émission de saveError().
     */
    bool             writeJsonFile(const QByteArray &data, const QString &filePath);
    /**
     * @brief EN: Renames the managed file to `jobs.json.corrupt-<yyyyMMdd-HHmmss>`
     *        so the bad content can be inspected later.
     *        FR: Renomme le fichier géré en `jobs.json.corrupt-<yyyyMMdd-HHmmss>`
     *        afin que le contenu fautif puisse être inspecté plus tard.
     *
     * EN: Called only after a parse or size failure on load(). If the rename fails
     *     (file locked by another process), the original is left in place and
     *     loadError() reports it; nothing is ever deleted.
     * FR: Appelée uniquement après un échec d'analyse ou de taille lors du
     *     chargement initial. Si le renommage échoue (fichier verrouillé par un autre
     *     processus), l'original est laissé en place et loadError() le signale ; rien
     *     n'est jamais supprimé.
     */
    void             quarantineCorruptFile();
};

#endif // JOBSTORAGE_H
