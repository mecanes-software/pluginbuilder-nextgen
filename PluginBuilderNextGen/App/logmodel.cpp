#include "logmodel.h"

#include <QClipboard>
#include <QGuiApplication>

// ══════════════════════════════════════════════════════════════════════════
//  LogEntryModel — stockage brut
// ══════════════════════════════════════════════════════════════════════════

LogEntryModel::LogEntryModel(QObject *parent)
    : QAbstractListModel{parent}
{
}

int LogEntryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_entries.size());
}

QVariant LogEntryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return {};

    const LogEntry &e = m_entries.at(index.row());

    switch (role) {
    case TimestampRole:  return e.timestamp;
    case LevelRole:      return e.level;
    case MessageRole:    return e.message;
    case JobIdRole:      return e.jobId;
    case TimeStringRole: return e.timestamp.toString(QStringLiteral("hh:mm:ss"));
    default:             return {};
    }
}

QHash<int, QByteArray> LogEntryModel::roleNames() const
{
    return {
        { TimestampRole,  "timestamp"  },
        { LevelRole,      "level"      },
        { MessageRole,    "message"    },
        { JobIdRole,      "jobId"      },
        { TimeStringRole, "timeString" }
    };
}

void LogEntryModel::append(const QString &jobId, const QString &level, const QString &message)
{
    // Trim first, so the insertion below is a plain single-row append with no
    // other structural change in flight.
    trimToCap();

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level     = level;
    entry.message   = message;
    entry.jobId     = jobId;

    const int row = int(m_entries.size());
    beginInsertRows({}, row, row);
    m_entries.append(entry);
    endInsertRows();
}

void LogEntryModel::trimToCap()
{
    if (m_maxEntries <= 0 || m_entries.size() < m_maxEntries)
        return;

    // Remove enough rows to leave room for one more.
    const int excess = int(m_entries.size()) - m_maxEntries + 1;
    beginRemoveRows({}, 0, excess - 1);
    m_entries.remove(0, excess);
    endRemoveRows();
}

void LogEntryModel::clearAll()
{
    if (m_entries.isEmpty())
        return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

void LogEntryModel::clearForJob(const QString &jobId)
{
    // Walk backwards and drop contiguous runs, so the view is told exactly
    // which rows disappeared instead of being reset wholesale.
    int end = int(m_entries.size()) - 1;
    while (end >= 0) {
        if (m_entries.at(end).jobId != jobId) {
            --end;
            continue;
        }
        int start = end;
        while (start > 0 && m_entries.at(start - 1).jobId == jobId)
            --start;

        beginRemoveRows({}, start, end);
        m_entries.remove(start, end - start + 1);
        endRemoveRows();

        end = start - 1;
    }
}

void LogEntryModel::setMaxEntries(int max)
{
    m_maxEntries = qMax(1, max);
    // Applying a smaller cap must take effect right away, not on next append.
    if (int(m_entries.size()) > m_maxEntries) {
        const int excess = int(m_entries.size()) - m_maxEntries;
        beginRemoveRows({}, 0, excess - 1);
        m_entries.remove(0, excess);
        endRemoveRows();
    }
}

// ══════════════════════════════════════════════════════════════════════════
//  LogModel — vue filtree
// ══════════════════════════════════════════════════════════════════════════

LogModel::LogModel(QObject *parent)
    : QSortFilterProxyModel{parent}
    , m_source(new LogEntryModel(this))
{
    setSourceModel(m_source);

    // The proxy's own row count is what QML sees, so mirror every change.
    connect(this, &QAbstractItemModel::rowsInserted, this, &LogModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,  this, &LogModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,   this, &LogModel::countChanged);
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return QSortFilterProxyModel::rowCount(parent);
}

void LogModel::appendLine(const QString &jobId, const QString &level, const QString &message)
{
    // Qt decides whether the new row is visible under the current filter;
    // there is no bookkeeping left to get wrong.
    m_source->append(jobId, level, message);
}

void LogModel::clear()
{
    m_source->clearAll();
}

void LogModel::clearForJob(const QString &jobId)
{
    m_source->clearForJob(jobId);
}

void LogModel::setFilter(const QString &jobId)
{
    if (m_jobFilter == jobId)
        return;
    m_jobFilter = jobId;
    invalidateFilter();
    emit filterChanged();
    emit countChanged();
}

void LogModel::clearFilter()
{
    setFilter(QString());
}

// ── Copie ─────────────────────────────────────────────────────────────────

QString LogModel::lineText(int row) const
{
    if (row < 0 || row >= rowCount())
        return {};

    const QModelIndex idx = index(row, 0);
    return QStringLiteral("%1 [%2] %3")
        .arg(data(idx, LogEntryModel::TimeStringRole).toString(),
             data(idx, LogEntryModel::LevelRole).toString(),
             data(idx, LogEntryModel::MessageRole).toString());
}

QString LogModel::allText() const
{
    const int count = rowCount();

    QStringList lines;
    lines.reserve(count);
    for (int row = 0; row < count; ++row)
        lines << lineText(row);

    return lines.join(QLatin1Char('\n'));
}

int LogModel::copyAll() const
{
    const int count = rowCount();
    if (count == 0)
        return 0;   // Never wipe the clipboard over an empty log.

    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(allText());
    return count;
}

bool LogModel::copyLine(int row) const
{
    const QString text = lineText(row);
    if (text.isEmpty())
        return false;

    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
    return true;
}

bool LogModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_jobFilter.isEmpty())
        return true;   // No filter: everything is visible.

    const QModelIndex index = m_source->index(sourceRow, 0, sourceParent);
    return m_source->data(index, LogEntryModel::JobIdRole).toString() == m_jobFilter;
}
