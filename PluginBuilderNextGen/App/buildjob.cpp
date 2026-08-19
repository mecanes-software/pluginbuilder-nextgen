#include "buildjob.h"

#include <QUuid>
#include <QJsonObject>
#include <QJsonArray>

/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildJob — La fiche d'un job de build
 * ════════════════════════════════════════════════════════════════════
 *
 *  C'est la donnée brute d'un job : le plugin à builder, ses targets,
 *  ses options de packaging, et son état courant (status / progress).
 *
 *  RÔLE : stocker les infos. Pas de logique ici.
 *
 *  QUI L'UTILISE :
 *    - BuildJobModel  → pour remplir la liste affichée dans la sidebar
 *    - BuildQueue     → pour créer, modifier et supprimer des jobs
 *    - BuildRunner    → pour lire pluginPath, ueVersions, platforms...
 *    - JobStorage     → pour sérialiser/désérialiser en JSON
 *
 *  CYCLE DE VIE :
 *    1. Créé par BuildQueue::addJob()
 *    2. Ajouté à BuildJobModel (liste QML)
 *    3. Son status passe de "queued" → "building" → "done"/"failed"
 *       via les setters appelés par BuildRunner
 *    4. Supprimé via BuildQueue::removeJob()
 *    5. Sauvegardé/rechargé par JobStorage
 * ════════════════════════════════════════════════════════════════════
 */


BuildJob::BuildJob(QObject *parent)
    : QObject{parent}, m_id{ QUuid::createUuid().toString(QUuid::WithoutBraces) }
{

}

// ── fromJson : reconstruit un BuildJob depuis un objet JSON (JobStorage) ──────
BuildJob* BuildJob::fromJson(const QJsonObject &obj, QObject *parent)
{
    auto *job = new BuildJob(parent);
    // On écrase l'UUID généré par le constructeur avec celui du fichier
    job->m_id           = obj["id"].toString();
    job->m_name         = obj["name"].toString();
    job->m_version      = obj["version"].toString("1.0");
    job->m_pluginPath   = obj["pluginPath"].toString();
    job->m_distPath     = obj["distPath"].toString();
    job->m_buildProfile = obj["buildProfile"].toString("Production");
    job->m_priority     = obj["priority"].toString("Normal");
    job->m_optFAB       = obj["optFAB"].toBool(true);
    job->m_optZIP       = obj["optZIP"].toBool(true);
    job->m_optCleanInter= obj["optCleanInter"].toBool(true);
    job->m_optCleanBin  = obj["optCleanBin"].toBool(false);
    job->m_optValidation= obj["optValidation"].toBool(true);
    job->m_status       = obj["status"].toString("queued");
    job->m_progress     = obj["progress"].toInt(0);
    job->m_message      = obj["message"].toString("Waiting for worker");
    job->m_lastOutputPath = obj["lastOutputPath"].toString();

    // Relit les listes depuis les tableaux JSON
    for (const auto &v : obj["ueVersions"].toArray())
        job->m_ueVersions << v.toString();
    for (const auto &v : obj["platforms"].toArray())
        job->m_platforms << v.toString();

    return job;
}

// ── toJson : sérialise ce BuildJob pour la persistance (JobStorage) ───────────
QJsonObject BuildJob::toJson() const
{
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
    obj["lastOutputPath"] = m_lastOutputPath;

    QJsonArray ueArr, platArr;
    for (const auto &v : m_ueVersions)  ueArr   << v;
    for (const auto &v : m_platforms)   platArr << v;
    obj["ueVersions"] = ueArr;
    obj["platforms"]  = platArr;

    return obj;
}

// ── Setters : chaque setter vérifie que la valeur change avant d'émettre ──────
void BuildJob::setName(const QString &v)
{ if (m_name == v) return; m_name = v; emit nameChanged(); }

void BuildJob::setVersion(const QString &v)
{ if (m_version == v) return; m_version = v; emit versionChanged(); }

void BuildJob::setPluginPath(const QString &v)
{ if (m_pluginPath == v) return; m_pluginPath = v; emit pluginPathChanged(); }

void BuildJob::setDistPath(const QString &v)
{ if (m_distPath == v) return; m_distPath = v; emit distPathChanged(); }

void BuildJob::setUeVersions(const QStringList &v)
{ if (m_ueVersions == v) return; m_ueVersions = v; emit ueVersionsChanged(); }

void BuildJob::setPlatforms(const QStringList &v)
{ if (m_platforms == v) return; m_platforms = v; emit platformsChanged(); }

void BuildJob::setBuildProfile(const QString &v)
{ if (m_buildProfile == v) return; m_buildProfile = v; emit buildProfileChanged(); }

void BuildJob::setPriority(const QString &v)
{ if (m_priority == v) return; m_priority = v; emit priorityChanged(); }

void BuildJob::setOptFAB(bool v)
{ if (m_optFAB == v) return; m_optFAB = v; emit optFABChanged(); }

void BuildJob::setOptZIP(bool v)
{ if (m_optZIP == v) return; m_optZIP = v; emit optZIPChanged(); }

void BuildJob::setOptCleanInter(bool v)
{ if (m_optCleanInter == v) return; m_optCleanInter = v; emit optCleanInterChanged(); }

void BuildJob::setOptCleanBin(bool v)
{ if (m_optCleanBin == v) return; m_optCleanBin = v; emit optCleanBinChanged(); }

void BuildJob::setOptValidation(bool v)
{ if (m_optValidation == v) return; m_optValidation = v; emit optValidationChanged(); }

void BuildJob::setStatus(const QString &v)
{ if (m_status == v) return; m_status = v; emit statusChanged(); }

void BuildJob::setProgress(int v)
{ if (m_progress == v) return; m_progress = v; emit progressChanged(); }

void BuildJob::setMessage(const QString &v)
{ if (m_message == v) return; m_message = v; emit messageChanged(); }

void BuildJob::setLastOutputPath(const QString &v)
{ if (m_lastOutputPath == v) return; m_lastOutputPath = v; emit lastOutputPathChanged(); }
