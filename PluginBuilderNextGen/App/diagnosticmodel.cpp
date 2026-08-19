#include "diagnosticmodel.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

using namespace pb;

// ══════════════════════════════════════════════════════════════════════════
//  DiagnosticEntryModel — stockage
// ══════════════════════════════════════════════════════════════════════════

DiagnosticEntryModel::DiagnosticEntryModel(QObject *parent)
    : QAbstractListModel{parent}
{
}

int DiagnosticEntryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_entries.size());
}

QVariant DiagnosticEntryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return {};

    const Entry &e = m_entries.at(index.row());

    switch (role) {
    case JobIdRole:    return e.jobId;
    case FileRole:     return e.file;
    case FileNameRole: return e.fileName;
    case LineRole:     return e.line;
    case ColumnRole:   return e.column;
    case LevelRole:    return e.level;
    case MessageRole:  return e.message;
    case LocationRole:
        // The compact form the panel shows: "Auth.cpp:120".
        return e.line > 0 ? (e.fileName + QLatin1Char(':') + QString::number(e.line))
                          : e.fileName;
    default: return {};
    }
}

QHash<int, QByteArray> DiagnosticEntryModel::roleNames() const
{
    return {
        { JobIdRole,    "jobId"    },
        { FileRole,     "file"     },
        { FileNameRole, "fileName" },
        { LineRole,     "line"     },
        { ColumnRole,   "column"   },
        { LevelRole,    "level"    },
        { MessageRole,  "message"  },
        { LocationRole, "location" },
    };
}

void DiagnosticEntryModel::append(const QString &jobId, const OutputParser::Diagnostic &d)
{
    trimToCap();

    Entry entry;
    entry.jobId    = jobId;
    entry.file     = d.file;
    entry.fileName = QFileInfo(d.file).fileName();
    entry.line     = d.line;
    entry.column   = d.column;
    entry.level    = toKey(d.level);
    entry.message  = d.message;

    if (entry.fileName.isEmpty())
        entry.fileName = d.file;

    const int row = int(m_entries.size());
    beginInsertRows({}, row, row);
    m_entries.append(entry);
    endInsertRows();
}

void DiagnosticEntryModel::trimToCap()
{
    if (m_maxEntries <= 0 || m_entries.size() < m_maxEntries)
        return;
    const int excess = int(m_entries.size()) - m_maxEntries + 1;
    beginRemoveRows({}, 0, excess - 1);
    m_entries.remove(0, excess);
    endRemoveRows();
}

void DiagnosticEntryModel::clearAll()
{
    if (m_entries.isEmpty())
        return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

void DiagnosticEntryModel::clearForJob(const QString &jobId)
{
    // Same contiguous-run removal as the log model: the view learns exactly
    // which rows went away instead of being reset wholesale.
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

void DiagnosticEntryModel::setMaxEntries(int max)
{
    m_maxEntries = qMax(1, max);
    if (int(m_entries.size()) > m_maxEntries) {
        const int excess = int(m_entries.size()) - m_maxEntries;
        beginRemoveRows({}, 0, excess - 1);
        m_entries.remove(0, excess);
        endRemoveRows();
    }
}

// ══════════════════════════════════════════════════════════════════════════
//  DiagnosticModel — vue filtree
// ══════════════════════════════════════════════════════════════════════════

DiagnosticModel::DiagnosticModel(QObject *parent)
    : QSortFilterProxyModel{parent}
    , m_source(new DiagnosticEntryModel(this))
{
    setSourceModel(m_source);

    connect(this, &QAbstractItemModel::rowsInserted, this, &DiagnosticModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,  this, &DiagnosticModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,   this, &DiagnosticModel::countChanged);
}

int DiagnosticModel::rowCount(const QModelIndex &parent) const
{
    return QSortFilterProxyModel::rowCount(parent);
}

int DiagnosticModel::errorCount() const
{
    int n = 0;
    for (int row = 0; row < rowCount(); ++row) {
        if (data(index(row, 0), DiagnosticEntryModel::LevelRole).toString()
            == QLatin1String("ERROR"))
            ++n;
    }
    return n;
}

bool DiagnosticModel::ingest(const QString &jobId, const QString &message)
{
    const auto diagnostic = OutputParser::parseDiagnostic(message);
    if (!diagnostic)
        return false;
    m_source->append(jobId, *diagnostic);
    return true;
}

void DiagnosticModel::clear()
{
    m_source->clearAll();
}

void DiagnosticModel::clearForJob(const QString &jobId)
{
    m_source->clearForJob(jobId);
}

void DiagnosticModel::setFilter(const QString &jobId)
{
    if (m_jobFilter == jobId)
        return;
    m_jobFilter = jobId;
    invalidateFilter();
    emit countChanged();
}

void DiagnosticModel::clearFilter()
{
    setFilter(QString());
}

void DiagnosticModel::revealFile(int row) const
{
    if (row < 0 || row >= rowCount())
        return;

    const QString path =
        data(index(row, 0), DiagnosticEntryModel::FileRole).toString();

    const QFileInfo info(path);
    if (!info.exists())
        return;   // The compiler may report a path from another machine.

    QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

bool DiagnosticModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_jobFilter.isEmpty())
        return true;

    const QModelIndex idx = m_source->index(sourceRow, 0, sourceParent);
    return m_source->data(idx, DiagnosticEntryModel::JobIdRole).toString() == m_jobFilter;
}
