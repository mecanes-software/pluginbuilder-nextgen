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

// ── Constructeur : calcule le chemin du fichier une seule fois ────────────────
JobStorage::JobStorage(QObject *parent)
    : QObject{parent}
{
    const QString dir = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);

    QDir{}.mkpath(dir);

    m_filePath = dir + QStringLiteral("/jobs.json");

    // La sauvegarde est groupee : une frappe dans le formulaire ne doit pas
    // declencher une ecriture disque complete. Les appels rapproches sont
    // fusionnes en une seule ecriture.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(300);
    connect(&m_saveTimer, &QTimer::timeout, this, [this]() {
        if (m_pendingModel)
            writeNow(m_pendingModel);
    });
}

JobStorage::~JobStorage()
{
    // Une sauvegarde en attente au moment de quitter serait perdue.
    if (m_saveTimer.isActive() && m_pendingModel) {
        m_saveTimer.stop();
        writeNow(m_pendingModel);
    }
}

// ── storagePath : retourne le chemin (appelable depuis le QML) ────────────────
QString JobStorage::storagePath() const
{
    return m_filePath;
}

// ── save : programme une ecriture groupee ────────────────────────────────────
bool JobStorage::save(const BuildJobModel *model)
{
    if (!model)
        return false;

    m_pendingModel = model;
    m_saveTimer.start();
    return true;
}

// ── flush : force l ecriture immediate d une sauvegarde en attente ───────────
bool JobStorage::flush()
{
    if (!m_pendingModel)
        return true;
    m_saveTimer.stop();
    return writeNow(m_pendingModel);
}

/*
 * writeNow : ecriture atomique.
 *
 * QSaveFile ecrit dans un fichier temporaire et ne remplace la cible qu au
 * commit. Un plantage ou une coupure en cours d ecriture laisse donc l ancien
 * jobs.json intact, la ou un QFile ouvert en WriteOnly aurait deja tronque le
 * fichier et perdu toute la file de l utilisateur.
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
        // Sans cancelWriting, commit() publierait un fichier tronque.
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

// ── load : lit le fichier et remplit le modele ────────────────────────────────
bool JobStorage::load(BuildJobModel *model)
{
    if (!model)
        return false;

    QFile file(m_filePath);
    if (!file.exists())
        return true;   // Pas d'erreur si le fichier n'existe pas encore

    if (!file.open(QIODevice::ReadOnly)) {
        emit loadError(tr("Cannot open file for reading: %1").arg(m_filePath));
        return false;
    }

    const QList<BuildJob*> jobs = parseJson(file.readAll());

    /*
     * Reprise apres interruption : un job laisse en "building" correspond a
     * une session qui s est terminee sans que ses taches finissent. Le
     * remettre en file plutot qu en echec permet de le relancer sans avoir a
     * le recreer.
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

// ── exportToFile / importFromFile : meme logique, chemin different ───────────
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

bool JobStorage::importFromFile(BuildJobModel *model, const QString &filePath)
{
    if (!model)
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QList<BuildJob*> jobs = parseJson(file.readAll());

    // Un fichier illisible ou vide ne doit pas effacer la file existante.
    if (jobs.isEmpty())
        return false;

    model->replaceAll(jobs);
    return true;
}

// ── serializeJson : construit le JSON depuis le modele ────────────────────────
QByteArray JobStorage::serializeJson(const BuildJobModel *model) const
{
    QJsonArray array;
    for (const auto *job : model->jobs())
        array.append(job->toJson());

    QJsonDocument doc(QJsonObject{ {QStringLiteral("jobs"), array} });
    return doc.toJson(QJsonDocument::Indented);
}

// ── parseJson : reconstruit la liste de jobs depuis le JSON ───────────────────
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
