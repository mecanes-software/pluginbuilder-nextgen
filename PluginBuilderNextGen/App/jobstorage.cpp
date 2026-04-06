#include "jobstorage.h"
#include "buildjob.h"
#include "buildjobmodel.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStandardPaths>
#include <QDir>

// ── Constructeur : calcule le chemin du fichier une seule fois ────────────────
JobStorage::JobStorage(QObject *parent)
    : QObject{parent}
{
    const QString dir = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);

    // Crée le dossier s'il n'existe pas encore
    QDir{}.mkpath(dir);

    m_filePath = dir + "/jobs.json";
}

// ── storagePath : retourne le chemin (appelable depuis le QML) ────────────────
QString JobStorage::storagePath() const
{
    return m_filePath;
}

// ── save : sérialise le modèle et écrit le fichier JSON ───────────────────────
bool JobStorage::save(const BuildJobModel *model)
{
    if (!model) return false;

    QFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        emit saveError("Cannot open file for writing: " + m_filePath);
        return false;
    }

    file.write(serializeJson(model));
    return true;
}

// ── load : lit le fichier et remplit le modèle ────────────────────────────────
bool JobStorage::load(BuildJobModel *model)
{
    if (!model) return false;

    QFile file(m_filePath);
    if (!file.exists()) return true;   // Pas d'erreur si le fichier n'existe pas encore

    if (!file.open(QIODevice::ReadOnly)) {
        emit loadError("Cannot open file for reading: " + m_filePath);
        return false;
    }

    const QList<BuildJob*> jobs = parseJson(file.readAll());

    // Remet les jobs "building" à "queued" (le build a été interrompu)
    for (auto *job : jobs)
        if (job->status() == "building") job->setStatus("queued");

    model->replaceAll(jobs);
    return true;
}

// ── exportToFile / importFromFile : même logique, chemin différent ────────────
bool JobStorage::exportToFile(const BuildJobModel *model, const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(serializeJson(model));
    return true;
}

bool JobStorage::importFromFile(BuildJobModel *model, const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    model->replaceAll(parseJson(file.readAll()));
    return true;
}

// ── serializeJson : construit le JSON depuis le modèle ────────────────────────
QByteArray JobStorage::serializeJson(const BuildJobModel *model) const
{
    QJsonArray array;
    for (const auto *job : model->jobs())
        array.append(job->toJson());

    QJsonDocument doc(QJsonObject{ {"jobs", array} });
    return doc.toJson(QJsonDocument::Indented);
}

// ── parseJson : reconstruit la liste de jobs depuis le JSON ───────────────────
QList<BuildJob*> JobStorage::parseJson(const QByteArray &data)
{
    QList<BuildJob*> result;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);

    if (err.error != QJsonParseError::NoError) {
        emit loadError("JSON parse error: " + err.errorString());
        return result;
    }

    const QJsonObject root = doc.object();

    for (const auto &v : root["jobs"].toArray()) {
        auto *job = BuildJob::fromJson(v.toObject(), this);
        if (job) result.append(job);
    }
    return result;
}
