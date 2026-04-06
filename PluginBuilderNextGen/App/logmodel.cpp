#include "logmodel.h"

// ── Constructeur ──────────────────────────────────────────────────────────────
LogModel::LogModel(QObject *parent)
    : QAbstractListModel{parent}
{}

// ── rowCount : combien de lignes sont visibles (selon le filtre actif) ────────
int LogModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    // Si filtre actif → seulement les indices filtrés, sinon toutes les entrées
    return m_currentFilter.isEmpty() ? m_entries.size() : m_filteredIndices.size();
}

// ── data : retourne la valeur d'une cellule pour un rôle donné ────────────────
QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) return {};

    // Récupère l'entrée réelle selon que le filtre est actif ou non
    int realIndex = m_currentFilter.isEmpty()
                        ? index.row()
                        : m_filteredIndices.value(index.row(), -1);

    if (realIndex < 0 || realIndex >= m_entries.size()) return {};

    const LogEntry &e = m_entries[realIndex];

    switch (role) {
    case TimestampRole:  return e.timestamp;
    case LevelRole:      return e.level;
    case MessageRole:    return e.message;
    case JobIdRole:      return e.jobId;
    case TimeStringRole: return e.timestamp.toString("hh:mm:ss");
    default:             return {};
    }
}

// ── roleNames : mappe les entiers vers les noms utilisables dans le QML ───────
QHash<int, QByteArray> LogModel::roleNames() const
{
    return {
        { TimestampRole,  "timestamp"  },
        { LevelRole,      "level"      },
        { MessageRole,    "message"    },
        { JobIdRole,      "jobId"      },
        { TimeStringRole, "timeString" }
    };
}

// ── appendLine : ajoute une ligne de log (appelée par BuildQueue) ─────────────
void LogModel::appendLine(const QString &jobId, const QString &level, const QString &message)
{
    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level     = level;
    entry.message   = message;
    entry.jobId     = jobId;

    // Supprime les entrées les plus anciennes si la limite est dépassée
    if (m_entries.size() >= m_maxEntries) {
        beginRemoveRows({}, 0, 0);
        m_entries.removeFirst();
        endRemoveRows();
        // Recalcule les indices filtrés après suppression
        rebuildFilter();
    }

    // Ajoute la nouvelle entrée en fin de liste
    const int newRow = rowCount();
    beginInsertRows({}, newRow, newRow);
    m_entries.append(entry);

    // Si filtre actif et que ce job correspond → l'ajouter aux indices visibles
    if (!m_currentFilter.isEmpty() && jobId == m_currentFilter)
        m_filteredIndices.append(m_entries.size() - 1);

    endInsertRows();
    emit countChanged();
}

// ── clear : vide tout le log (bouton "Clear" dans le panel) ──────────────────
void LogModel::clear()
{
    beginResetModel();
    m_entries.clear();
    m_filteredIndices.clear();
    endResetModel();
    emit countChanged();
}

// ── clearForJob : supprime seulement les lignes d'un job spécifique ──────────
void LogModel::clearForJob(const QString &jobId)
{
    beginResetModel();
    m_entries.erase(
        std::remove_if(m_entries.begin(), m_entries.end(),
                       [&](const LogEntry &e){ return e.jobId == jobId; }),
        m_entries.end()
        );
    rebuildFilter();
    endResetModel();
    emit countChanged();
}

// ── setFilter : active le filtre pour n'afficher qu'un job ───────────────────
void LogModel::setFilter(const QString &jobId)
{
    m_currentFilter = jobId;
    rebuildFilter();
}

// ── clearFilter : désactive le filtre → tout le log est visible ──────────────
void LogModel::clearFilter()
{
    m_currentFilter.clear();
    beginResetModel();
    m_filteredIndices.clear();
    endResetModel();
}

// ── rebuildFilter : recalcule les indices visibles selon le filtre courant ────
void LogModel::rebuildFilter()
{
    beginResetModel();
    m_filteredIndices.clear();
    if (!m_currentFilter.isEmpty()) {
        for (int i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].jobId == m_currentFilter)
                m_filteredIndices.append(i);
        }
    }
    endResetModel();
}
