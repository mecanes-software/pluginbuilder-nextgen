#include "jobstorage.h"
#include "buildjob.h"
#include "buildjobmodel.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <utility>

namespace {
// EN: Hard ceiling on the size of the JSON payload accepted at load/import time, so
//     a hostile or truncated file cannot exhaust memory before parsing.
// FR: Plafond strict de la taille de la charge JSON acceptée au chargement/import,
//     afin qu'un fichier hostile ou tronqué ne puisse pas épuiser la mémoire avant
//     l'analyse.
constexpr qint64 kMaxJsonSize = 16 * 1024 * 1024; // 16 MiB
// EN: Hard ceiling on the number of jobs rebuilt from a single file: protects the
//     model, the QML view and the on-disk size from runaway queues.
// FR: Plafond strict du nombre de jobs reconstruits depuis un fichier : protège le
//     modèle, la vue QML et la taille sur disque contre les files emballées.
constexpr int    kMaxJobs     = 5000;
}

// ── EN: Constructors ──────────────────────────────────────────────────────────
// ── FR: Constructeurs ─────────────────────────────────────────────────────────
/**
 * @brief EN: Constructor using QStandardPaths::AppDataLocation.
 *        FR: Constructeur utilisant QStandardPaths::AppDataLocation.
 *
 * EN: The directory is created immediately; if the location is empty (rare, broken
 *     environment) the path degrades to a relative "jobs.json".
 * FR: Le dossier est créé immédiatement ; si l'emplacement est vide (environnement
 *     cassé, cas rare), le chemin dégénère en "jobs.json" relatif.
 *
 * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
 */
JobStorage::JobStorage(QObject *parent)
    : QObject{parent}
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    if (!dir.isEmpty())
        QDir{}.mkpath(dir);

    m_filePath = dir.isEmpty() ? QStringLiteral("jobs.json")
                               : dir + QStringLiteral("/jobs.json");
}

/**
 * @brief EN: Constructor with an explicit file path (tests, tools).
 *        FR: Constructeur avec chemin de fichier explicite (tests, outils).
 *
 * EN: Creates the parent directory when it does not exist yet so the first save()
 *     does not have to deal with a missing tree.
 * FR: Crée le dossier parent s'il n'existe pas encore afin que le premier save()
 *     n'ait pas à gérer une arborescence manquante.
 *
 * @param filePath EN: Full path of the JSON file. / FR: Chemin complet du fichier JSON.
 * @param parent   EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
 */
JobStorage::JobStorage(const QString &filePath, QObject *parent)
    : QObject{parent}
    , m_filePath{filePath}
{
    const QFileInfo info(m_filePath);
    if (!info.absolutePath().isEmpty())
        QDir{}.mkpath(info.absolutePath());
}

// ── EN: storagePath — returns the path (callable from QML) ────────────────────
// ── FR: storagePath : retourne le chemin (appelable depuis le QML) ────────────
/**
 * @brief EN: Accessor for the managed file path, callable from QML.
 *        FR: Accesseur du chemin géré, appelable depuis le QML.
 *
 * @return EN: The path resolved at construction time. / FR: Le chemin résolu à la construction.
 */
QString JobStorage::storagePath() const
{
    return m_filePath;
}

// ── EN: writeJsonFile — atomic write + backup of the previous version ────────
// ── FR: writeJsonFile : écriture atomique + sauvegarde de l'ancienne version ───
/**
 * @brief EN: Atomic write with `.bak` rotation, shared by save() and exportToFile().
 *        FR: Écriture atomique avec rotation `.bak`, partagée par save() et exportToFile().
 *
 * EN: Order matters:
 *       1. reject an empty path;
 *       2. create the destination directory;
 *       3. copy the current file to `<path>.bak` (old backup removed first) so the
 *          previous queue can be restored by hand after a bad save;
 *       4. write through QSaveFile, which uses a temporary file and renames it on
 *          commit, so the destination is never truncated or half-written.
 * FR: L'ordre compte :
 *       1. rejeter un chemin vide ;
 *       2. créer le dossier de destination ;
 *       3. copier le fichier courant en `<chemin>.bak` (ancienne sauvegarde supprimée
 *          d'abord) afin de pouvoir restaurer à la main la file précédente après une
 *          mauvaise sauvegarde ;
 *       4. écrire via QSaveFile, qui passe par un fichier temporaire et le renomme au
 *          commit, la destination n'est donc jamais tronquée ni à moitié écrite.
 *
 * @param data     EN: Serialised JSON payload. / FR: Charge JSON sérialisée.
 * @param filePath EN: Destination file. / FR: Fichier de destination.
 * @return EN: true only when commit() succeeded. / FR: true uniquement si commit() a réussi.
 */
bool JobStorage::writeJsonFile(const QByteArray &data, const QString &filePath)
{
    if (filePath.isEmpty()) {
        // EN: Nothing to write to; report instead of silently succeeding.
        // FR: Aucune destination ; signaler au lieu de réussir silencieusement.
        emit saveError("No destination file configured");
        return false;
    }

    const QFileInfo info(filePath);
    // EN: QSaveFile does not create missing directories, so do it here.
    // FR: QSaveFile ne crée pas les dossiers manquants, on s'en charge ici.
    if (!QDir{}.mkpath(info.absolutePath())) {
        emit saveError("Cannot create directory: " + info.absolutePath());
        return false;
    }

    // EN: Keeps the previous version so it can be recovered by hand; the backup is
    //     best-effort, a failed copy does not block the new save.
    // FR: Conserve la version précédente pour permettre une récupération manuelle ; la
    //     sauvegarde est au mieux, une copie ratée ne bloque pas la nouvelle sauvegarde.
    if (QFile::exists(filePath)) {
        const QString backup = filePath + QStringLiteral(".bak");
        QFile::remove(backup);
        QFile::copy(filePath, backup);
    }

    QSaveFile file(filePath);
    // EN: The temporary file lives next to the target, so the final rename stays on
    //     the same volume and is therefore atomic.
    // FR: Le fichier temporaire est créé à côté de la cible, le renommage final reste
    //     donc sur le même volume et est de ce fait atomique.
    if (!file.open(QIODevice::WriteOnly)) {
        emit saveError("Cannot open file for writing: " + filePath);
        return false;
    }

    // EN: A short write means the disk is full or the file hit a quota: cancel so the
    //     previous content is kept rather than replaced by a truncated document.
    // FR: Une écriture partielle signifie disque plein ou quota atteint : on annule
    //     pour conserver le contenu précédent au lieu de le remplacer par un document
    //     tronqué.
    if (file.write(data) != data.size()) {
        emit saveError("Short write: " + file.errorString());
        file.cancelWriting();
        return false;
    }

    // EN: commit() flushes, fsyncs and renames; only now is the new file in place.
    // FR: commit() vide, synchronise et renomme ; c'est seulement maintenant que le
    //     nouveau fichier est en place.
    if (!file.commit()) {
        emit saveError("Commit failed: " + file.errorString());
        return false;
    }

    return true;
}

// ── EN: save — serialises the model and writes the JSON file atomically ──────
// ── FR: save : sérialise le modèle et écrit le fichier JSON de façon atomique ───
/**
 * @brief EN: Serialises the model and persists it to the managed `jobs.json`.
 *        FR: Sérialise le modèle et le persiste dans le `jobs.json` géré.
 *
 * EN: Defensive against a null model (returns false silently, since there is nothing
 *     meaningful to report). All I/O errors surface through saveError() from
 *     writeJsonFile().
 * FR: Défensif face à un modèle nul (retourne false silencieusement, car il n'y a
 *     rien d'utile à signaler). Toutes les erreurs d'E/S remontent via saveError()
 *     depuis writeJsonFile().
 *
 * @param model EN: Model to persist. / FR: Modèle à persister.
 * @return EN: true when the file was committed. / FR: true si le fichier a été validé.
 */
bool JobStorage::save(const BuildJobModel *model)
{
    if (!model)
        return false;

    return writeJsonFile(serializeJson(model), m_filePath);
}

// ── EN: load — reads the file and fills the model ─────────────────────────────
// ── FR: load : lit le fichier et remplit le modèle ────────────────────────────
/**
 * @brief EN: Loads the managed `jobs.json` into the model.
 *        FR: Charge le `jobs.json` géré dans le modèle.
 *
 * EN: Failure policy: a missing file is a normal first launch (true, no signal); an
 *     oversized or unparsable file is quarantined and reported (false); in every
 *     error case the model is left untouched, so the session never loses the queue
 *     that is currently displayed.
 * FR: Politique d'échec : un fichier absent est un premier lancement normal (true,
 *     aucun signal) ; un fichier trop gros ou illisible est mis en quarantaine et
 *     signalé (false) ; dans tous les cas d'erreur le modèle est laissé intact, la
 *     session ne perd donc jamais la file actuellement affichée.
 *
 * @param model EN: Destination model. / FR: Modèle de destination.
 * @return EN: true if absent or loaded, false on I/O or schema error.
 *         FR: true s'il est absent ou chargé, false en cas d'erreur d'E/S ou de schéma.
 */
bool JobStorage::load(BuildJobModel *model)
{
    if (!model)
        return false;

    QFile file(m_filePath);
    // EN: Missing file = first run, the queue simply starts empty (not an error).
    // FR: Fichier absent = premier lancement, la file démarre simplement vide (ce
    //     n'est pas une erreur).
    if (!file.exists())
        return true; // EN: not an error when the file does not exist yet. / FR: Pas d'erreur si le fichier n'existe pas encore

    if (!file.open(QIODevice::ReadOnly)) {
        emit loadError("Cannot open file for reading: " + m_filePath);
        return false;
    }

    // EN: Size check happens before readAll() so a huge file is never loaded in RAM.
    // FR: Le contrôle de taille précède readAll() pour qu'un fichier énorme ne soit
    //     jamais chargé en RAM.
    if (file.size() > kMaxJsonSize) {
        file.close();
        emit loadError("jobs.json is too large (limit 16 MiB)");
        quarantineCorruptFile();
        return false;
    }

    const QByteArray data = file.readAll();
    file.close(); // EN: required before a rename on Windows. / FR: indispensable avant un renommage sous Windows
    // EN: Windows refuses to rename an open file, so the handle is released before
    //     quarantineCorruptFile() can move it.
    // FR: Windows refuse de renommer un fichier ouvert, le descripteur est donc
    //     libéré avant que quarantineCorruptFile() puisse le déplacer.

    QList<BuildJob*> jobs;
    if (!parseJson(data, jobs)) {
        // EN: Keep the current queue alive: a bad file must never look like "no jobs".
        // FR: Garder la file courante vivante : un mauvais fichier ne doit jamais
        //     ressembler à "aucun job".
        quarantineCorruptFile();
        return false; // EN: never empty the existing queue on an error. / FR: Ne jamais vider la file existante sur une erreur
    }

    // EN: Resets "building" jobs to "queued" (the build was interrupted): a build cannot
    //     survive a restart, so any persisted "building" status is a lie.
    // FR: Remet les jobs "building" à "queued" (le build a été interrompu) : un build ne
    //     survit pas à un redémarrage, tout statut "building" persisté est mensonger.
    for (BuildJob *job : std::as_const(jobs)) {
        if (job->status() == JobStatus::Building)
            job->setStatus(JobStatus::Queued);
    }

    model->replaceAll(jobs);
    return true;
}

// ── EN: exportToFile / importFromFile — same logic, different path ────────────
// ── FR: exportToFile / importFromFile : même logique, chemin différent ────────
/**
 * @brief EN: Exports the model to a user-selected file (Data → Export).
 *        FR: Exporte le modèle vers un fichier choisi par l'utilisateur (Data → Export).
 *
 * EN: Adds a ".json" suffix when the picker returned a bare name, then reuses the
 *     atomic writer, backup included.
 * FR: Ajoute un suffixe ".json" quand le sélecteur a renvoyé un nom nu, puis réutilise
 *     l'écriture atomique, sauvegarde `.bak` comprise.
 *
 * @param model    EN: Source model. / FR: Modèle source.
 * @param filePath EN: Destination chosen by the user. / FR: Destination choisie par l'utilisateur.
 * @return EN: true when committed. / FR: true si le fichier a été validé.
 */
bool JobStorage::exportToFile(const BuildJobModel *model, const QString &filePath)
{
    if (!model || filePath.isEmpty())
        return false;

    QString target = filePath;
    // EN: Normalise the extension so the exported file is recognised by the import
    //     filter on any platform.
    // FR: Normalise l'extension pour que le fichier exporté soit reconnu par le filtre
    //     d'import, quelle que soit la plateforme.
    if (!target.endsWith(".json", Qt::CaseInsensitive))
        target += QStringLiteral(".json");

    return writeJsonFile(serializeJson(model), target);
}

/**
 * @brief EN: Imports a queue file produced by exportToFile() or by another machine.
 *        FR: Importe un fichier de file produit par exportToFile() ou par une autre
 *        machine.
 *
 * EN: Same limits and status normalisation as load(), but never quarantines the
 *     file and never touches the managed storage; on error the current model stays
 *     exactly as it was.
 * FR: Mêmes limites et même normalisation de statut que load(), mais ne met jamais
 *     le fichier en quarantaine et ne touche pas au stockage géré ; en cas d'erreur
 *     le modèle courant reste exactement tel quel.
 *
 * @param model    EN: Destination model. / FR: Modèle de destination.
 * @param filePath EN: File selected by the user. / FR: Fichier choisi par l'utilisateur.
 * @return EN: true when parsed and applied. / FR: true si analysé et appliqué.
 */
bool JobStorage::importFromFile(BuildJobModel *model, const QString &filePath)
{
    if (!model || filePath.isEmpty())
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit loadError("Cannot open file for reading: " + filePath);
        return false;
    }

    if (file.size() > kMaxJsonSize) {
        emit loadError("Import file is too large (limit 16 MiB)");
        return false;
    }

    QList<BuildJob*> jobs;
    // EN: Not quarantined: the imported file is the user's own file, not our storage.
    // FR: Pas de quarantaine : le fichier importé appartient à l'utilisateur, ce n'est
    //     pas notre stockage.
    if (!parseJson(file.readAll(), jobs))
        return false; // EN: the existing model is preserved. / FR: Le modèle existant est conservé

    for (BuildJob *job : std::as_const(jobs)) {
        if (job->status() == JobStatus::Building)
            job->setStatus(JobStatus::Queued);
    }

    model->replaceAll(jobs);
    return true;
}

// ── EN: serializeJson — builds the JSON from the model ────────────────────────
// ── FR: serializeJson : construit le JSON depuis le modèle ────────────────────
/**
 * @brief EN: Converts the whole model into an indented JSON document.
 *        FR: Convertit tout le modèle en document JSON indenté.
 *
 * EN: The root object carries `schemaVersion` so a future format change can be
 *     detected, plus the `jobs` array. Indented output keeps the file diffable and
 *     manually repairable; the model is only read, never modified.
 * FR: L'objet racine porte `schemaVersion` pour qu'un futur changement de format soit
 *     détectable, ainsi que le tableau `jobs`. La sortie indentée garde le fichier
 *     diffable et réparable à la main ; le modèle est seulement lu, jamais modifié.
 *
 * @param model EN: Model to serialise (non-null). / FR: Modèle à sérialiser (non nul).
 * @return EN: UTF-8 JSON bytes ready to be written. / FR: Octets JSON UTF-8 prêts à écrire.
 */
QByteArray JobStorage::serializeJson(const BuildJobModel *model) const
{
    QJsonArray array;
    for (const auto *job : model->jobs())
        array.append(job->toJson());

    QJsonObject root;
    root["schemaVersion"] = 1;
    root["jobs"] = array;

    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

// ── EN: parseJson — rebuilds the job list from the JSON ───────────────────────
// ── FR: parseJson : reconstruit la liste de jobs depuis le JSON ───────────────
/**
 * @brief EN: Rebuilds BuildJob instances from raw JSON bytes.
 *        FR: Reconstruit les instances BuildJob à partir des octets JSON bruts.
 *
 * EN: Accepts two shapes for backward compatibility: the legacy root array and the
 *     current root object with a `jobs` array. Unknown layers are rejected with a
 *     precise loadError(). Refuses more than kMaxJobs entries before allocating
 *     anything, then silently skips malformed elements instead of failing the whole
 *     file, which is more forgiving for hand-edited queues.
 * FR: Accepte deux formes pour la compatibilité ascendante : le tableau racine
 *     hérité et l'objet racine actuel avec un tableau `jobs`. Les formes inconnues
 *     sont rejetées avec un loadError() précis. Refuse plus de kMaxJobs entrées avant
 *     toute allocation, puis ignore silencieusement les éléments malformés au lieu de
 *     faire échouer tout le fichier, ce qui est plus tolérant pour les files éditées
 *     à la main.
 *
 * @param data EN: Raw file content. / FR: Contenu brut du fichier.
 * @param out  EN: Output list; cleared at entry, ownership transferred to the caller.
 *             FR: Liste de sortie ; vidée à l'entrée, propriété transférée à l'appelant.
 * @return EN: true even when individual jobs were skipped; false on a fatal schema error.
 *         FR: true même si des jobs individuels ont été ignorés ; false sur une erreur
 *         de schéma fatale.
 */
bool JobStorage::parseJson(const QByteArray &data, QList<BuildJob*> &out)
{
    out.clear();

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError) {
        emit loadError("JSON parse error: " + err.errorString());
        return false;
    }

    QJsonArray jobsArray;
    if (doc.isArray()) {
        // EN: Backward compatibility with old exports (root = array): version 0 files
        //     were a bare array of jobs; still accepted on read.
        // FR: Compatibilité avec les anciens exports (racine = tableau) : les fichiers
        //     version 0 étaient un simple tableau de jobs ; toujours acceptés en lecture.
        jobsArray = doc.array();
    } else if (doc.isObject()) {
        const QJsonObject root = doc.object();
        // EN: Current format: the `jobs` key is mandatory and must be an array.
        // FR: Format actuel : la clé `jobs` est obligatoire et doit être un tableau.
        if (!root.contains("jobs") || !root.value("jobs").isArray()) {
            emit loadError("JSON schema error: missing 'jobs' array");
            return false;
        }
        jobsArray = root.value("jobs").toArray();
    } else {
        emit loadError("JSON schema error: root must be an object or an array");
        return false;
    }

    if (jobsArray.size() > kMaxJobs) {
        emit loadError("Too many jobs in file (limit 5000)");
        return false;
    }

    QSet<QString> ids;
    for (const auto &value : jobsArray) {
        if (!value.isObject())
            continue;

        BuildJob *job = BuildJob::fromJson(value.toObject());
        if (!job)
            continue;

        // EN: Ensures id uniqueness (old files may contain empty or duplicated IDs):
        //     duplicate ids would make remove/update target the wrong job, so a fresh
        //     UUID is assigned before the job enters the model.
        // FR: Garantit l'unicité des identifiants (les anciens fichiers peuvent contenir
        //     des IDs vides ou dupliqués) : des identifiants dupliqués feraient cibler le
        //     mauvais job par remove/update, un UUID neuf est donc attribué avant l'entrée
        //     dans le modèle.
        if (ids.contains(job->id()))
            job->assignId(QUuid::createUuid().toString(QUuid::WithoutBraces));
        ids.insert(job->id());

        out.append(job);
    }

    return true;
}

// ── EN: quarantineCorruptFile — keeps the faulty file for diagnosis ──────────
// ── FR: quarantineCorruptFile : conserve le fichier fautif pour diagnostic ───
/**
 * @brief EN: Moves the unreadable file aside instead of deleting it.
 *        FR: Met de côté le fichier illisible au lieu de le supprimer.
 *
 * EN: The suffix is a local timestamp (`yyyyMMdd-HHmmss`), so repeated failures keep
 *     every generation and a support request can recover the user's queue by hand.
 *     The rename is the last resort: on failure the original stays untouched and the
 *     error is forwarded to loadError().
 * FR: Le suffixe est un horodatage local (`yyyyMMdd-HHmmss`), ainsi les échecs
 *     répétés conservent chaque génération et une demande de support peut récupérer
 *     la file à la main. Le renommage est le dernier recours : en cas d'échec
 *     l'original reste intact et l'erreur est transmise à loadError().
 */
void JobStorage::quarantineCorruptFile()
{
    if (m_filePath.isEmpty() || !QFile::exists(m_filePath))
        return;

    const QString suffix = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString target = m_filePath + ".corrupt-" + suffix;
    if (!QFile::rename(m_filePath, target)) {
        // EN: If the rename fails (file locked), the original is kept.
        // FR: Si le renommage échoue (fichier verrouillé), on garde l'original.
        emit loadError("Could not quarantine corrupt file: " + m_filePath);
    }
}
