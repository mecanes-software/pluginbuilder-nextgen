#include "jobstorage.h"
#include "buildjob.h"
#include "buildjobmodel.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

// ── EN: Constructor — computes the file path once / FR: Constructeur — calcule le chemin du fichier une seule fois ──
/**
 * @brief EN: Computes the jobs.json path, creates the folder and arms the debounce timer.
 *        FR: Calcule le chemin de jobs.json, crée le dossier et arme la minuterie de regroupement.
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
JobStorage::JobStorage(QObject *parent)
    : QObject{parent}
{
    const QString dir = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);

    QDir{}.mkpath(dir);

    m_filePath = dir + QStringLiteral("/jobs.json");

    // EN: Saves are grouped: typing in the form must not trigger a full disk write.
    //     Close calls are merged into a single write.
    // FR: La sauvegarde est groupee : une frappe dans le formulaire ne doit pas
    // declencher une ecriture disque complete. Les appels rapproches sont
    // fusionnes en une seule ecriture.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(300);
    connect(&m_saveTimer, &QTimer::timeout, this, [this]() {
        if (m_pendingModel)
            writeNow(m_pendingModel);
    });
}

/**
 * @brief EN: Writes a pending save before the object disappears.
 *        FR: Écrit une sauvegarde en attente avant la disparition de l'objet.
 */
JobStorage::~JobStorage()
{
    // EN: A save still pending at shutdown would be lost.
    // FR: Une sauvegarde en attente au moment de quitter serait perdue.
    if (m_saveTimer.isActive() && m_pendingModel) {
        m_saveTimer.stop();
        writeNow(m_pendingModel);
    }
}

// ── EN: storagePath — returns the path (callable from QML) / FR: storagePath — retourne le chemin (appelable depuis le QML) ──
/// @brief EN: Returns the absolute path of jobs.json. / FR: Retourne le chemin absolu de jobs.json.
QString JobStorage::storagePath() const
{
    return m_filePath;
}

// ── EN: save — schedules a grouped write / FR: save — programme une ecriture groupee ──────
/**
 * @brief EN: Stores the model as pending and restarts the debounce timer.
 *        FR: Mémorise le modèle en attente et relance la minuterie de regroupement.
 *
 * EN: Every call within the debounce window collapses into one write, which is what keeps
 *     per-field edits cheap.
 * FR: Chaque appel dans la fenêtre de regroupement se fond en une seule écriture, ce qui
 *     garde les éditions champ par champ peu coûteuses.
 *
 * @param model EN: Model to persist; null is rejected. / FR: Modèle à persister ; nul est refusé.
 * @return EN: true when the save was scheduled. / FR: true lorsque la sauvegarde a été programmée.
 */
bool JobStorage::save(const BuildJobModel *model)
{
    if (!model)
        return false;

    m_pendingModel = model;
    m_saveTimer.start();
    return true;
}

// ── EN: flush — forces an immediate write of a pending save / FR: flush — force l ecriture immediate d une sauvegarde en attente ──
/**
 * @brief EN: Writes the pending model right away, ignoring the debounce delay.
 *        FR: Écrit immédiatement le modèle en attente, sans attendre le délai de regroupement.
 * @return EN: true when there was nothing to write or the write succeeded. / FR: true s'il n'y avait rien à écrire ou si l'écriture a réussi.
 */
bool JobStorage::flush()
{
    if (!m_pendingModel)
        return true;
    m_saveTimer.stop();
    return writeNow(m_pendingModel);
}

/**
 * @brief EN: Writes the model atomically through QSaveFile.
 *        FR: Écrit le modèle de façon atomique via QSaveFile.
 *
 * EN: QSaveFile writes to a temporary file and only replaces the target on commit. A crash
 *     or a power cut mid-write therefore leaves the previous jobs.json intact, where a plain
 *     QFile opened in WriteOnly would already have truncated it and lost the user's queue.
 * FR: QSaveFile ecrit dans un fichier temporaire et ne remplace la cible qu au
 * commit. Un plantage ou une coupure en cours d ecriture laisse donc l ancien
 * jobs.json intact, la ou un QFile ouvert en WriteOnly aurait deja tronque le
 * fichier et perdu toute la file de l utilisateur.
 *
 * @param model EN: Model to serialize; null is rejected. / FR: Modèle à sérialiser ; nul est refusé.
 * @return EN: true when every byte was written and committed. / FR: true lorsque tous les octets ont été écrits et validés.
 */
bool JobStorage::writeNow(const BuildJobModel *model)
{
    if (!model)
        return false;

    m_pendingModel = nullptr;

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        emit saveError(tr("Cannot open file for writing: %1").arg(m_filePath));
        return false;
    }

    const QByteArray payload = serializeJson(model);
    if (file.write(payload) != payload.size()) {
        // EN: Without cancelWriting, commit() would publish a truncated file.
        // FR: Sans cancelWriting, commit() publierait un fichier tronque.
        file.cancelWriting();
        emit saveError(tr("Could not write the whole file: %1").arg(m_filePath));
        return false;
    }

    if (!file.commit()) {
        emit saveError(tr("Could not save jobs: %1").arg(file.errorString()));
        return false;
    }

    return true;
}

// ── EN: load — reads the file and fills the model / FR: load — lit le fichier et remplit le modele ──
/**
 * @brief EN: Parses jobs.json, revives interrupted jobs and replaces the model content.
 *        FR: Analyse jobs.json, réveille les jobs interrompus et remplace le contenu du modèle.
 * @param model EN: Model to fill; null is rejected. / FR: Modèle à remplir ; nul est refusé.
 * @return EN: true when there was no file or the file was loaded. / FR: true lorsqu'il n'y avait pas de fichier ou que le fichier a été chargé.
 */
bool JobStorage::load(BuildJobModel *model)
{
    if (!model)
        return false;

    QFile file(m_filePath);
    if (!file.exists())
        return true;   // EN: No error when the file does not exist yet. / FR: Pas d'erreur si le fichier n'existe pas encore.

    if (!file.open(QIODevice::ReadOnly)) {
        emit loadError(tr("Cannot open file for reading: %1").arg(m_filePath));
        return false;
    }

    const QList<BuildJob*> jobs = parseJson(file.readAll());

    /*
     * EN: Resume after interruption: a job left in "building" belongs to a session that
     *     ended before its tasks finished. Putting it back in the queue rather than in
     *     failure lets the user re-run it without recreating it.
     * FR: Reprise apres interruption : un job laisse en "building" correspond a
     *     une session qui s est terminee sans que ses taches finissent. Le
     *     remettre en file plutot qu en echec permet de le relancer sans avoir a
     *     le recreer.
     */
    for (auto *job : jobs) {
        if (job->status() == QLatin1String("building")) {
            job->setStatus(QStringLiteral("queued"));
            job->setProgress(0);
            job->setMessage(tr("Interrupted, ready to build again"));
        }
    }

    model->replaceAll(jobs);
    return true;
}

// ── EN: exportToFile / importFromFile — same logic, different path / FR: exportToFile / importFromFile — meme logique, chemin different ──
/**
 * @brief EN: Writes the model to an arbitrary file chosen by the user.
 *        FR: Écrit le modèle dans un fichier arbitraire choisi par l'utilisateur.
 * @param model EN: Model to export; null is rejected. / FR: Modèle à exporter ; nul est refusé.
 * @param filePath EN: Destination file. / FR: Fichier de destination.
 * @return EN: true when the file was written and committed. / FR: true lorsque le fichier a été écrit et validé.
 */
bool JobStorage::exportToFile(const BuildJobModel *model, const QString &filePath)
{
    if (!model || filePath.isEmpty())
        return false;

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    const QByteArray payload = serializeJson(model);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

/**
 * @brief EN: Replaces the model with the jobs read from a user-chosen file.
 *        FR: Remplace le modèle par les jobs lus dans un fichier choisi par l'utilisateur.
 * @param model EN: Model to replace; null is rejected. / FR: Modèle à remplacer ; nul est refusé.
 * @param filePath EN: Source file. / FR: Fichier source.
 * @return EN: true when at least one job was imported. / FR: true lorsqu'au moins un job a été importé.
 */
bool JobStorage::importFromFile(BuildJobModel *model, const QString &filePath)
{
    if (!model)
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QList<BuildJob*> jobs = parseJson(file.readAll());

    // EN: An unreadable or empty file must not wipe the existing queue.
    // FR: Un fichier illisible ou vide ne doit pas effacer la file existante.
    if (jobs.isEmpty())
        return false;

    model->replaceAll(jobs);
    return true;
}

// ── EN: serializeJson — builds the JSON from the model / FR: serializeJson — construit le JSON depuis le modele ──
/**
 * @brief EN: Wraps every job object into the {"jobs": [...]} document.
 *        FR: Enveloppe chaque objet job dans le document {"jobs": [...]}.
 * @param model EN: Model to serialize. / FR: Modèle à sérialiser.
 * @return EN: Indented UTF-8 JSON bytes, ready to be written. / FR: Octets JSON UTF-8 indentés, prêts à être écrits.
 */
QByteArray JobStorage::serializeJson(const BuildJobModel *model) const
{
    QJsonArray array;
    for (const auto *job : model->jobs())
        array.append(job->toJson());

    QJsonDocument doc(QJsonObject{ {QStringLiteral("jobs"), array} });
    return doc.toJson(QJsonDocument::Indented);
}

// ── EN: parseJson — rebuilds the job list from JSON / FR: parseJson — reconstruit la liste de jobs depuis le JSON ──
/**
 * @brief EN: Parses the document and rebuilds one BuildJob per entry.
 *        FR: Analyse le document et reconstruit un BuildJob par entrée.
 *
 * EN: A parse error is reported through loadError() and yields an empty list, never a
 *     partially loaded queue.
 * FR: Une erreur d'analyse est signalée via loadError() et produit une liste vide, jamais
 *     une file partiellement chargée.
 *
 * @param data EN: Raw JSON bytes of jobs.json. / FR: Octets JSON bruts de jobs.json.
 * @return EN: The rebuilt jobs, possibly empty on error. / FR: Les jobs reconstruits, éventuellement vides en cas d'erreur.
 */
QList<BuildJob*> JobStorage::parseJson(const QByteArray &data)
{
    QList<BuildJob*> result;
    QJsonParseError err {};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);

    if (err.error != QJsonParseError::NoError) {
        emit loadError(tr("JSON parse error: %1").arg(err.errorString()));
        return result;
    }

    const QJsonObject root = doc.object();

    for (const auto &v : root[QStringLiteral("jobs")].toArray()) {
        auto *job = BuildJob::fromJson(v.toObject(), this);
        if (job)
            result.append(job);
    }
    return result;
}
