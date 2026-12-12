#include "buildjob.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QUuid>

/**
 * @brief EN: File-local constants and helpers used for defensive input and JSON validation.
 *        FR: Constantes et fonctions locales au fichier, utilisées pour la validation défensive des entrées et du JSON.
 */
namespace {
constexpr int kMaxNameLength    = 200;  ///< EN: Maximum stored length of a job name. / FR: Longueur maximale stockée pour le nom d'un job.
constexpr int kMaxVersionLength = 64;   ///< EN: Maximum stored length of a version string. / FR: Longueur maximale stockée pour une chaîne de version.
constexpr int kMaxPathLength    = 4096; ///< EN: Maximum stored length of a filesystem path. / FR: Longueur maximale stockée pour un chemin de fichier.
constexpr int kMaxTargets       = 32;   ///< EN: Maximum number of UE versions or platforms kept in a list. / FR: Nombre maximal de versions UE ou de plateformes conservées dans une liste.

/**
 * @brief EN: Trims, de-duplicates and truncates a list of build targets.
 *        FR: Nettoie, déduplique et tronque une liste de cibles de build.
 *
 * EN: Empty entries are dropped, duplicates are removed while preserving the order of the
 *     first occurrence, and the result is capped at kMaxTargets entries.
 * FR: Les entrées vides sont supprimées, les doublons éliminés en conservant l'ordre de la
 *     première occurrence, et le résultat est limité à kMaxTargets entrées.
 *
 * @param input EN: Raw list coming from JSON or QML. / FR: Liste brute venant du JSON ou du QML.
 * @return EN: A cleaned list safe to store and display. / FR: Une liste nettoyée, sûre à stocker et à afficher.
 */
QStringList sanitizeList(const QStringList &input)
{
    QStringList out;
    QSet<QString> seen;
    for (const QString &raw : input) {
        // EN: Trim first so whitespace-only entries are treated as empty.
        // FR: On nettoie d'abord pour que les entrées composées uniquement d'espaces soient traitées comme vides.
        const QString value = raw.trimmed();
        // EN: Drop empty values and duplicates, keeping the first occurrence order.
        // FR: On écarte les valeurs vides et les doublons, en conservant l'ordre de première occurrence.
        if (value.isEmpty() || seen.contains(value))
            continue;
        seen.insert(value);
        out.append(value);
        // EN: The hard cap protects the UI and persistence from oversized lists.
        // FR: La limite dure protège l'UI et la persistance contre des listes démesurées.
        if (out.size() >= kMaxTargets)
            break;
    }
    return out;
}
} // namespace

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildJob — The record of a build job
 *  FR: BuildJob — La fiche d'un job de build
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: This is the raw data of a job: the plugin to build, its targets,
 *      its packaging options, and its current state (status / progress).
 *  FR: C'est la donnée brute d'un job : le plugin à builder, ses targets,
 *      ses options de packaging, et son état courant (status / progress).
 *
 *  EN: ROLE: store the information. No logic here.
 *  FR: RÔLE : stocker les infos. Pas de logique ici.
 *
 *  EN: WHO USES IT:
 *    - BuildJobModel  → to fill the list displayed in the sidebar
 *    - BuildQueue     → to create, modify and delete jobs
 *    - BuildRunner    → to read pluginPath, ueVersions, platforms...
 *    - JobStorage     → to serialize/deserialize to JSON
 *  FR: QUI L'UTILISE :
 *    - BuildJobModel  → pour remplir la liste affichée dans la sidebar
 *    - BuildQueue     → pour créer, modifier et supprimer des jobs
 *    - BuildRunner    → pour lire pluginPath, ueVersions, platforms...
 *    - JobStorage     → pour sérialiser/désérialiser en JSON
 *
 *  EN: LIFECYCLE:
 *    1. Created by BuildQueue::addJob()
 *    2. Added to BuildJobModel (QML list)
 *    3. Its status goes from "queued" → "building" → "done"/"failed"
 *       through the setters called by BuildRunner
 *    4. Removed via BuildQueue::removeJob()
 *    5. Saved/reloaded by JobStorage
 *  FR: CYCLE DE VIE :
 *    1. Créé par BuildQueue::addJob()
 *    2. Ajouté à BuildJobModel (liste QML)
 *    3. Son status passe de "queued" → "building" → "done"/"failed"
 *       via les setters appelés par BuildRunner
 *    4. Supprimé via BuildQueue::removeJob()
 *    5. Sauvegardé/rechargé par JobStorage
 * ════════════════════════════════════════════════════════════════════
 */


/**
 * @brief EN: Creates a job and generates its unique identifier.
 *        FR: Crée un job et génère son identifiant unique.
 *
 * EN: The member initializer list creates a random UUID (without braces) so every job is
 *     uniquely identifiable before it is persisted or added to a model.
 * FR: La liste d'initialisation des membres crée un UUID aléatoire (sans accolades) afin que
 *     chaque job soit identifiable de façon unique avant d'être persisté ou ajouté à un modèle.
 *
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
BuildJob::BuildJob(QObject *parent)
    : QObject{parent}, m_id{ QUuid::createUuid().toString(QUuid::WithoutBraces) }
{

}

// ── EN: isKnownStatus — filters statuses coming from an untrusted file ───────
// ── FR: isKnownStatus — filtre les statuts venant d'un fichier non fiable ────
/**
 * @brief EN: Whitelists the six lifecycle statuses accepted by the application.
 *        FR: Vérifie par liste blanche les six statuts de cycle de vie acceptés par l'application.
 *
 * EN: This prevents arbitrary strings loaded from jobs.json (or written from QML) from
 *     reaching the UI and the build state machine.
 * FR: Cela empêche des chaînes arbitraires chargées depuis jobs.json (ou écrites depuis le QML)
 *     d'atteindre l'UI et la machine à états du build.
 *
 * @param status EN: Status string to validate. / FR: Chaîne de statut à valider.
 * @return EN: true if the status matches one of the JobStatus constants. / FR: true si le statut correspond à l'une des constantes de JobStatus.
 */
bool BuildJob::isKnownStatus(const QString &status)
{
    return status == JobStatus::Queued
        || status == JobStatus::Building
        || status == JobStatus::Done
        || status == JobStatus::Failed
        || status == JobStatus::Cancelled
        || status == JobStatus::Partial;
}

/**
 * @brief EN: Adopts an existing UUID instead of the one generated by the constructor.
 *        FR: Adopte un UUID existant à la place de celui généré par le constructeur.
 *
 * EN: Used during deserialization to keep stable identifiers across restarts. Empty strings
 *     and strings that do not parse as a valid QUuid are silently ignored.
 * FR: Utilisé à la désérialisation pour conserver des identifiants stables entre les redémarrages.
 *     Les chaînes vides et celles qui ne se parsent pas comme un QUuid valide sont ignorées.
 *
 * @param id EN: Candidate UUID string. / FR: Chaîne UUID candidate.
 */
void BuildJob::assignId(const QString &id)
{
    // EN: Validate before overwriting so a corrupted file cannot inject an invalid id.
    // FR: On valide avant d'écraser pour qu'un fichier corrompu ne puisse pas injecter un id invalide.
    if (!id.isEmpty() && QUuid::fromString(id) != QUuid{})
        m_id = id;
}

// ── EN: fromJson — rebuilds a BuildJob from a JSON object (JobStorage) ────────
// ── FR: fromJson — reconstruit un BuildJob depuis un objet JSON (JobStorage) ──
/**
 * @brief EN: Rebuilds a BuildJob from a JSON object, validating every field defensively.
 *        FR: Reconstruit un BuildJob depuis un objet JSON en validant chaque champ de façon défensive.
 *
 * EN: The function never trusts the file contents: identifiers are checked, strings are
 *     trimmed and capped, enumerations are whitelisted, paths are normalized, progress is
 *     clamped and target lists are sanitized. Invalid values fall back to the same defaults
 *     as a freshly created job.
 * FR: La fonction ne fait jamais confiance au contenu du fichier : les identifiants sont
 *     vérifiés, les chaînes nettoyées et tronquées, les énumérations filtrées par liste blanche,
 *     les chemins normalisés, la progression bornée et les listes de cibles nettoyées. Les
 *     valeurs invalides retombent sur les mêmes défauts qu'un job fraîchement créé.
 *
 * @param obj EN: JSON object produced by toJson(). / FR: Objet JSON produit par toJson().
 * @param parent EN: Optional Qt parent forwarded to the new BuildJob. / FR: Parent Qt optionnel transmis au nouveau BuildJob.
 * @return EN: A newly allocated BuildJob; the caller owns it until it is added to a model. / FR: Un BuildJob alloué ; l'appelant le possède jusqu'à son ajout à un modèle.
 */
BuildJob* BuildJob::fromJson(const QJsonObject &obj, QObject *parent)
{
    // EN: Start from the constructor defaults, then overwrite only with validated values.
    // FR: On part des défauts du constructeur, puis on n'écrase qu'avec des valeurs validées.
    auto *job = new BuildJob(parent);

    // EN: A missing or malformed UUID is discarded so the constructor-generated id is kept.
    // FR: Un identifiant absent ou invalide est régénéré pour éviter les doublons.
    const QString id = obj.value("id").toString().trimmed();
    if (!id.isEmpty() && QUuid::fromString(id) != QUuid{})
        job->m_id = id;

    // EN: Names are trimmed and capped; an empty name gets a readable placeholder.
    // FR: Les noms sont nettoyés et tronqués ; un nom vide reçoit un libellé de remplacement lisible.
    job->m_name         = obj.value("name").toString().trimmed().left(kMaxNameLength);
    if (job->m_name.isEmpty())
        job->m_name = "Untitled";

    // EN: Version and paths are trimmed and length-limited; paths are normalized with QDir::cleanPath().
    // FR: La version et les chemins sont nettoyés et limités en longueur ; les chemins sont normalisés via QDir::cleanPath().
    job->m_version      = obj.value("version").toString("1.0").left(kMaxVersionLength);
    const QString pluginPath = obj.value("pluginPath").toString().trimmed().left(kMaxPathLength);
    const QString distPath   = obj.value("distPath").toString().trimmed().left(kMaxPathLength);
    // EN: An empty path stays empty instead of being turned into the current directory by cleanPath().
    // FR: Un chemin vide reste vide au lieu d'être transformé en répertoire courant par cleanPath().
    job->m_pluginPath = pluginPath.isEmpty() ? QString{} : QDir::cleanPath(pluginPath);
    job->m_distPath   = distPath.isEmpty()   ? QString{} : QDir::cleanPath(distPath);

    // EN: Only "Debug" is accepted as a profile; everything else is normalized to "Production".
    // FR: Seul "Debug" est accepté comme profil ; tout le reste est normalisé en "Production".
    job->m_buildProfile = obj.value("buildProfile").toString("Production");
    if (job->m_buildProfile != "Debug")
        job->m_buildProfile = "Production";

    // EN: Priority is whitelisted to the three values understood by BuildQueue.
    // FR: La priorité est filtrée par liste blanche parmi les trois valeurs comprises par BuildQueue.
    job->m_priority     = obj.value("priority").toString("Normal");
    if (job->m_priority != "High" && job->m_priority != "Urgent")
        job->m_priority = "Normal";

    // EN: Boolean options use per-option defaults when the key is absent or not a boolean.
    // FR: Les options booléennes utilisent un défaut propre à chaque option si la clé est absente ou non booléenne.
    job->m_optFAB       = obj.value("optFAB").toBool(false);
    job->m_optZIP       = obj.value("optZIP").toBool(true);
    job->m_optCleanInter= obj.value("optCleanInter").toBool(true);
    job->m_optCleanBin  = obj.value("optCleanBin").toBool(false);
    job->m_optValidation= obj.value("optValidation").toBool(true);

    // EN: FAB is a preset: it implies ZIP packaging and both Intermediate/Binaries cleanups.
    // FR: FAB est un preset : il implique ZIP + nettoyage Intermediate/Binaries.
    if (job->m_optFAB) {
        job->m_optZIP = true;
        job->m_optCleanInter = true;
        job->m_optCleanBin = true;
    }

    // EN: Unknown statuses are coerced to "queued"; progress is clamped to 0-100.
    // FR: Les statuts inconnus sont ramenés à "queued" ; la progression est bornée à 0-100.
    const QString status = obj.value("status").toString(JobStatus::Queued);
    job->m_status        = isKnownStatus(status) ? status : QString(JobStatus::Queued);
    // EN: qBound guarantees the value stays displayable even if the file contains garbage.
    // FR: qBound garantit que la valeur reste affichable même si le fichier contient des données aberrantes.
    job->m_progress      = qBound(0, obj.value("progress").toInt(0), 100);
    // EN: Messages are capped at 500 characters to keep the card layout stable.
    // FR: Les messages sont limités à 500 caractères pour garder une mise en page de carte stable.
    job->m_message       = obj.value("message").toString("Waiting for worker").left(500);

    // EN: Read each JSON array into a QStringList, then trim, de-duplicate and cap it.
    // FR: On lit chaque tableau JSON dans une QStringList, puis on la nettoie, déduplique et tronque.
    QStringList versions;
    for (const auto &v : obj.value("ueVersions").toArray())
        versions << v.toString();
    job->m_ueVersions = sanitizeList(versions);

    QStringList platforms;
    for (const auto &v : obj.value("platforms").toArray())
        platforms << v.toString();
    job->m_platforms = sanitizeList(platforms);

    return job;
}

// ── EN: toJson — serializes this BuildJob for persistence (JobStorage) ───────
// ── FR: toJson — sérialise ce BuildJob pour la persistance (JobStorage) ───────
/**
 * @brief EN: Serializes the job into a JSON object that mirrors the persisted schema.
 *        FR: Sérialise le job dans un objet JSON qui reflète le schéma persisté.
 *
 * EN: The key names are part of the on-disk contract and must stay in sync with fromJson().
 *     Target lists are written as JSON arrays of strings.
 * FR: Les noms de clés font partie du contrat sur disque et doivent rester synchronisés avec
 *     fromJson(). Les listes de cibles sont écrites sous forme de tableaux JSON de chaînes.
 *
 * @return EN: A JSON object containing every persisted field. / FR: Un objet JSON contenant tous les champs persistés.
 */
QJsonObject BuildJob::toJson() const
{
    // EN: Scalar fields are stored under stable camelCase keys read back by fromJson().
    // FR: Les champs scalaires sont stockés sous des clés camelCase stables relues par fromJson().
    QJsonObject obj;
    obj["id"]           = m_id;
    obj["name"]         = m_name;
    obj["version"]      = m_version;
    obj["pluginPath"]   = m_pluginPath;
    obj["distPath"]     = m_distPath;
    obj["buildProfile"] = m_buildProfile;
    obj["priority"]     = m_priority;
    obj["optFAB"]       = m_optFAB;
    obj["optZIP"]       = m_optZIP;
    obj["optCleanInter"]= m_optCleanInter;
    obj["optCleanBin"]  = m_optCleanBin;
    obj["optValidation"]= m_optValidation;
    obj["status"]       = m_status;
    obj["progress"]     = m_progress;
    obj["message"]      = m_message;

    // EN: Convert the internal QStringList targets into JSON arrays for jobs.json.
    // FR: On convertit les listes de cibles QStringList internes en tableaux JSON pour jobs.json.
    QJsonArray ueArr, platArr;
    for (const auto &v : m_ueVersions)  ueArr   << v;
    for (const auto &v : m_platforms)   platArr << v;
    obj["ueVersions"] = ueArr;
    obj["platforms"]  = platArr;

    return obj;
}

// ── EN: Setters — each setter checks that the value changed before emitting ───
// ── FR: Setters — chaque setter vérifie que la valeur change avant d'émettre ──
/**
 * @brief EN: Sets the job name after trimming and capping it at 200 characters.
 *        FR: Définit le nom du job après nettoyage et limitation à 200 caractères.
 *
 * EN: Emits nameChanged() only when the resulting value actually differs, avoiding
 *     needless QML re-evaluations.
 * FR: N'émet nameChanged() que si la valeur résultante diffère réellement, ce qui évite
 *     des réévaluations QML inutiles.
 *
 * @param v EN: Raw name. / FR: Nom brut.
 */
void BuildJob::setName(const QString &v)
{
    const QString value = v.trimmed().left(kMaxNameLength);
    if (m_name == value) return;
    m_name = value;
    emit nameChanged();
}

/**
 * @brief EN: Sets the version after trimming and capping it at 64 characters.
 *        FR: Définit la version après nettoyage et limitation à 64 caractères.
 * @param v EN: Raw version string. / FR: Chaîne de version brute.
 */
void BuildJob::setVersion(const QString &v)
{
    const QString value = v.trimmed().left(kMaxVersionLength);
    if (m_version == value) return;
    m_version = value;
    emit versionChanged();
}

/**
 * @brief EN: Sets the plugin path, normalizing it with QDir::cleanPath().
 *        FR: Définit le chemin du plugin en le normalisant via QDir::cleanPath().
 *
 * EN: The value is trimmed and capped at 4096 characters first; an empty input stays
 *     empty rather than being turned into the current directory.
 * FR: La valeur est d'abord nettoyée et limitée à 4096 caractères ; une entrée vide reste
 *     vide au lieu d'être transformée en répertoire courant.
 *
 * @param v EN: Raw plugin path. / FR: Chemin brut du plugin.
 */
void BuildJob::setPluginPath(const QString &v)
{ const QString raw = v.trimmed().left(kMaxPathLength); const QString value = raw.isEmpty() ? QString{} : QDir::cleanPath(raw); if (m_pluginPath == value) return; m_pluginPath = value; emit pluginPathChanged(); }

/**
 * @brief EN: Sets the distribution path, normalizing it with QDir::cleanPath().
 *        FR: Définit le chemin de distribution en le normalisant via QDir::cleanPath().
 *
 * EN: Same trimming, length cap and empty-string handling as setPluginPath().
 * FR: Même nettoyage, limitation de longueur et gestion de la chaîne vide que setPluginPath().
 *
 * @param v EN: Raw output path. / FR: Chemin de sortie brut.
 */
void BuildJob::setDistPath(const QString &v)
{ const QString raw = v.trimmed().left(kMaxPathLength); const QString value = raw.isEmpty() ? QString{} : QDir::cleanPath(raw); if (m_distPath == value) return; m_distPath = value; emit distPathChanged(); }

/**
 * @brief EN: Sets the UE version list after sanitizing it (trim, de-duplicate, cap at 32).
 *        FR: Définit la liste des versions UE après nettoyage (trim, déduplication, limite à 32).
 * @param v EN: Raw version list. / FR: Liste brute des versions.
 */
void BuildJob::setUeVersions(const QStringList &v)
{ const QStringList value = sanitizeList(v); if (m_ueVersions == value) return; m_ueVersions = value; emit ueVersionsChanged(); }

/**
 * @brief EN: Sets the platform list after sanitizing it (trim, de-duplicate, cap at 32).
 *        FR: Définit la liste des plateformes après nettoyage (trim, déduplication, limite à 32).
 * @param v EN: Raw platform list. / FR: Liste brute des plateformes.
 */
void BuildJob::setPlatforms(const QStringList &v)
{ const QStringList value = sanitizeList(v); if (m_platforms == value) return; m_platforms = value; emit platformsChanged(); }

/**
 * @brief EN: Sets the build profile, accepting only "Debug" and falling back to "Production".
 *        FR: Définit le profil de build, en acceptant uniquement "Debug" et en retombant sur "Production".
 * @param v EN: Requested profile. / FR: Profil demandé.
 */
void BuildJob::setBuildProfile(const QString &v)
{ const QString value = (v == "Debug") ? QStringLiteral("Debug") : QStringLiteral("Production"); if (m_buildProfile == value) return; m_buildProfile = value; emit buildProfileChanged(); }

/**
 * @brief EN: Sets the priority, keeping "High"/"Urgent" and normalizing everything else to "Normal".
 *        FR: Définit la priorité, conserve "High"/"Urgent" et normalise tout le reste en "Normal".
 * @param v EN: Requested priority. / FR: Priorité demandée.
 */
void BuildJob::setPriority(const QString &v)
{ const QString value = (v == "High" || v == "Urgent") ? v : QStringLiteral("Normal"); if (m_priority == value) return; m_priority = value; emit priorityChanged(); }

/**
 * @brief EN: Sets the FAB preset flag and applies its implied options.
 *        FR: Définit l'indicateur du preset FAB et applique les options qu'il implique.
 *
 * EN: Because FAB is a preset, enabling it forces ZIP packaging, Intermediate cleanup and
 *     Binaries cleanup. Each forced option emits its own signal only when it actually changes,
 *     so the QML checkboxes stay coherent even if the FAB flag itself was already true.
 * FR: FAB étant un preset, l'activer force le packaging ZIP, le nettoyage d'Intermediate et
 *     celui de Binaries. Chaque option forcée n'émet son signal que si elle change réellement,
 *     afin que les cases à cocher QML restent cohérentes même si FAB était déjà vrai.
 *
 * @param v EN: true to enable the preset. / FR: true pour activer le preset.
 */
void BuildJob::setOptFAB(bool v)
{
    // EN: Apply the preset side effects before updating the flag itself.
    // FR: Preset FAB : cocher FAB coche ZIP + clean Intermediate + clean Binaries.
    if (v) {
        if (!m_optZIP) { m_optZIP = true; emit optZIPChanged(); }
        if (!m_optCleanInter) { m_optCleanInter = true; emit optCleanInterChanged(); }
        if (!m_optCleanBin) { m_optCleanBin = true; emit optCleanBinChanged(); }
    }

    if (m_optFAB == v) return;
    m_optFAB = v;
    emit optFABChanged();
}

/**
 * @brief EN: Enables or disables ZIP packaging, emitting optZIPChanged() on change.
 *        FR: Active ou désactive le packaging ZIP, en émettant optZIPChanged() en cas de changement.
 * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
 */
void BuildJob::setOptZIP(bool v)
{ if (m_optZIP == v) return; m_optZIP = v; emit optZIPChanged(); }

/**
 * @brief EN: Enables or disables Intermediate cleanup, emitting optCleanInterChanged() on change.
 *        FR: Active ou désactive le nettoyage d'Intermediate, en émettant optCleanInterChanged() en cas de changement.
 * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
 */
void BuildJob::setOptCleanInter(bool v)
{ if (m_optCleanInter == v) return; m_optCleanInter = v; emit optCleanInterChanged(); }

/**
 * @brief EN: Enables or disables Binaries cleanup, emitting optCleanBinChanged() on change.
 *        FR: Active ou désactive le nettoyage de Binaries, en émettant optCleanBinChanged() en cas de changement.
 * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
 */
void BuildJob::setOptCleanBin(bool v)
{ if (m_optCleanBin == v) return; m_optCleanBin = v; emit optCleanBinChanged(); }

/**
 * @brief EN: Enables or disables the validation step, emitting optValidationChanged() on change.
 *        FR: Active ou désactive l'étape de validation, en émettant optValidationChanged() en cas de changement.
 * @param v EN: New flag value. / FR: Nouvelle valeur de l'indicateur.
 */
void BuildJob::setOptValidation(bool v)
{ if (m_optValidation == v) return; m_optValidation = v; emit optValidationChanged(); }

/**
 * @brief EN: Sets the lifecycle status, whitelisting it through isKnownStatus().
 *        FR: Définit l'état du cycle de vie en le filtrant via isKnownStatus().
 *
 * EN: Unknown values are coerced to "queued" so QML never receives an unexpected state.
 * FR: Les valeurs inconnues sont ramenées à "queued" afin que le QML ne reçoive jamais un état inattendu.
 *
 * @param v EN: Requested status. / FR: Statut demandé.
 */
void BuildJob::setStatus(const QString &v)
{ const QString value = isKnownStatus(v) ? v : QString(JobStatus::Queued); if (m_status == value) return; m_status = value; emit statusChanged(); }

/**
 * @brief EN: Sets the completion percentage, clamped to the inclusive 0-100 range.
 *        FR: Définit le pourcentage d'avancement, borné à l'intervalle inclusif 0-100.
 *
 * EN: Clamping protects the progress bar from out-of-range values produced by external tools.
 * FR: Le bornage protège la barre de progression contre les valeurs hors plage produites par des outils externes.
 *
 * @param v EN: Requested percentage. / FR: Pourcentage demandé.
 */
void BuildJob::setProgress(int v)
{ v = qBound(0, v, 100); if (m_progress == v) return; m_progress = v; emit progressChanged(); }

/**
 * @brief EN: Sets the status message, truncated to 500 characters.
 *        FR: Définit le message de statut, tronqué à 500 caractères.
 * @param v EN: New message text. / FR: Nouveau texte de message.
 */
void BuildJob::setMessage(const QString &v)
{ const QString value = v.left(500); if (m_message == value) return; m_message = value; emit messageChanged(); }
