#include "buildjobmodel.h"


BuildJobModel::BuildJobModel(QObject *parent)
    : QAbstractListModel{parent}
{}

// ── rowCount : nombre de jobs dans la liste ───────────────────────────────────
int BuildJobModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_jobs.size();
}

// ── data : Qt appelle cette méthode pour chaque cellule visible ───────────────
// index.row() = numéro du job, role = quel champ on veut
QVariant BuildJobModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_jobs.size()) return {};

    const BuildJob *job = m_jobs.at(index.row());

    switch (role) {
    case IdRole:           return job->id();
    case NameRole:         return job->name();
    case VersionRole:      return job->version();
    case PluginPathRole:   return job->pluginPath();
    case DistPathRole:     return job->distPath();
    case UeVersionsRole:   return job->ueVersions();
    case PlatformsRole:    return job->platforms();
    case BuildProfileRole: return job->buildProfile();
    case PriorityRole:     return job->priority();
    case OptFABRole:       return job->optFAB();
    case OptZIPRole:       return job->optZIP();
    case OptCleanInterRole:return job->optCleanInter();
    case OptCleanBinRole:  return job->optCleanBin();
    case OptValidationRole:return job->optValidation();
    case StatusRole:       return job->status();
    case ProgressRole:     return job->progress();
    case MessageRole:      return job->message();
    case UeVersionsStrRole: return job->ueVersions().join(",");
    case PlatformsStrRole:  return job->platforms().join(",");
    case MetaRole: {
        // Construit "UE 5.3, 5.4 · Win64, Linux" à la volée pour la card
        return "UE " + job->ueVersions().join(", ")
               + " · " + job->platforms().join(", ");
    }
    default: return {};
    }
}

// ── setData : modification depuis le QML (peu utilisé, BuildQueue s'en charge) ─
bool BuildJobModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() >= m_jobs.size()) return false;

    BuildJob *job = m_jobs.at(index.row());

    switch (role) {
    case StatusRole:   job->setStatus  (value.toString()); break;
    case ProgressRole: job->setProgress(value.toInt());    break;
    case MessageRole:  job->setMessage (value.toString()); break;
    default: return false;
    }

    emit dataChanged(index, index, {role});
    return true;
}

// ── roleNames : mappe les entiers de l'enum vers les noms QML ─────────────────
// Grâce à cette méthode, model.name fonctionne dans le QML
QHash<int, QByteArray> BuildJobModel::roleNames() const
{
    return {
        { IdRole,           "jobId"        },
        { NameRole,         "name"         },
        { VersionRole,      "version"      },
        { PluginPathRole,   "pluginPath"   },
        { DistPathRole,     "distPath"     },
        { UeVersionsRole,   "ueVersions"   },
        { PlatformsRole,    "platforms"    },
        { BuildProfileRole, "buildProfile" },
        { PriorityRole,     "priority"     },
        { OptFABRole,       "optFAB"       },
        { OptZIPRole,       "optZIP"       },
        { OptCleanInterRole,"optCleanInter"},
        { OptCleanBinRole,  "optCleanBin"  },
        { OptValidationRole,"optValidation"},
        { StatusRole,       "status"       },
        { ProgressRole,     "progress"     },
        { MessageRole,      "message"      },
        { MetaRole,         "meta"         },
        { UeVersionsStrRole, "ueVersionsStr" },
        { PlatformsStrRole,  "platformsStr"  },
    };
}

// ── addJob : ajoute un job en fin de liste ────────────────────────────────────
void BuildJobModel::addJob(BuildJob *job)
{
    if (!job) return;
    const int row = m_jobs.size();
    beginInsertRows({}, row, row);
    m_jobs.append(job);
    connectJob(job, row);
    endInsertRows();
    emit countChanged();
}

// ── removeJob : cherche par UUID et supprime ──────────────────────────────────
void BuildJobModel::removeJob(const QString &id)
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i]->id() == id) {
            beginRemoveRows({}, i, i);
            m_jobs[i]->deleteLater();  // Supprime l'objet Qt proprement
            m_jobs.removeAt(i);
            endRemoveRows();
            emit countChanged();
            return;
        }
    }
}

// ── jobById : retrouve un job par son UUID ────────────────────────────────────
BuildJob* BuildJobModel::jobById(const QString &id) const
{
    for (auto *job : m_jobs)
        if (job->id() == id) return job;
    return nullptr;
}

// ── jobAt : accès par index (0-based) ────────────────────────────────────────
BuildJob* BuildJobModel::jobAt(int index) const
{
    if (index < 0 || index >= m_jobs.size()) return nullptr;
    return m_jobs.at(index);
}

// ── clear : vide toute la liste ───────────────────────────────────────────────
void BuildJobModel::clear()
{
    beginResetModel();
    qDeleteAll(m_jobs);
    m_jobs.clear();
    endResetModel();
    emit countChanged();
}

int BuildJobModel::rowOf(const QString &id) const
{
    for (int i = 0; i < m_jobs.size(); ++i)
        if (m_jobs[i]->id() == id) return i;
    return -1;
}

// ── replaceAll : utilisé par JobStorage au chargement initial ─────────────────
void BuildJobModel::replaceAll(const QList<BuildJob*> &jobs)
{
    beginResetModel();
    qDeleteAll(m_jobs);
    m_jobs = jobs;
    for (int i = 0; i < m_jobs.size(); ++i)
        connectJob(m_jobs[i], i);
    endResetModel();
    emit countChanged();
}

// ── connectJob : quand un BuildJob change → le modèle notifie le QML ─────────
// Sans cette connexion, job->setProgress(62) ne mettrait pas à jour la card
void BuildJobModel::connectJob(BuildJob *job, int row)
{
    // Lambda capturant l'index initial du job
    // À améliorer plus tard : l'index peut changer si d'autres jobs sont supprimés
    auto notify = [this, job]() {
        const int r = m_jobs.indexOf(job);
        if (r >= 0) {
            const QModelIndex idx = index(r);
            emit dataChanged(idx, idx);  // Force Qt à relire toutes les colonnes
        }
    };

    // Connecte TOUS les signaux du job au même slot
    connect(job, &BuildJob::nameChanged,        this, notify);
    connect(job, &BuildJob::statusChanged,      this, notify);
    connect(job, &BuildJob::progressChanged,    this, notify);
    connect(job, &BuildJob::messageChanged,     this, notify);
    connect(job, &BuildJob::ueVersionsChanged,  this, notify);
    connect(job, &BuildJob::platformsChanged,   this, notify);
    connect(job, &BuildJob::buildProfileChanged,this, notify);
    connect(job, &BuildJob::priorityChanged,    this, notify);
}
