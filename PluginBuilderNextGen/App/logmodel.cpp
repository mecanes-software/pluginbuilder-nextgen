#include "logmodel.h"

#include <QClipboard>
#include <QGuiApplication>

// ══════════════════════════════════════════════════════════════════════════
//  EN: LogEntryModel — raw storage / FR: LogEntryModel — stockage brut
// ══════════════════════════════════════════════════════════════════════════

/// @brief EN: Creates an empty log storage. / FR: Crée un stockage de journal vide.
LogEntryModel::LogEntryModel(QObject *parent)
    : QAbstractListModel{parent}
{
}

/// @brief EN: Returns the number of stored lines. / FR: Retourne le nombre de lignes stockées.
int LogEntryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_entries.size());
}

/**
 * @brief EN: Returns one role of one stored line.
 *        FR: Retourne un rôle d'une ligne stockée.
 * @param index EN: Row of the line. / FR: Ligne de journal.
 * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
 * @return EN: The requested value, or an invalid QVariant. / FR: La valeur demandée, ou un QVariant invalide.
 */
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

/// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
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

/**
 * @brief EN: Appends one line after making room for it.
 *        FR: Ajoute une ligne après lui avoir fait de la place.
 * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
 * @param level EN: Severity key. / FR: Clé de sévérité.
 * @param message EN: Text of the line. / FR: Texte de la ligne.
 */
void LogEntryModel::append(const QString &jobId, const QString &level, const QString &message)
{
    // EN: Trim first, so the insertion below is a plain single-row append with no
    //     other structural change in flight.
    // FR: On elague d abord, pour que l insertion ci-dessous soit un simple ajout
    //     d une ligne, sans autre changement structurel en cours.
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

/// @brief EN: Drops the oldest rows until one more entry fits under the cap. / FR: Abandonne les lignes les plus anciennes jusqu'à ce qu'une entrée de plus tienne sous le plafond.
void LogEntryModel::trimToCap()
{
    if (m_maxEntries <= 0 || m_entries.size() < m_maxEntries)
        return;

    // EN: Remove enough rows to leave room for one more.
    // FR: On retire assez de lignes pour laisser la place a une de plus.
    const int excess = int(m_entries.size()) - m_maxEntries + 1;
    beginRemoveRows({}, 0, excess - 1);
    m_entries.remove(0, excess);
    endRemoveRows();
}

/// @brief EN: Removes every stored line in a single reset. / FR: Retire toutes les lignes stockées en une seule réinitialisation.
void LogEntryModel::clearAll()
{
    if (m_entries.isEmpty())
        return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

/**
 * @brief EN: Removes every line belonging to one job, run by contiguous run.
 *        FR: Retire toutes les lignes d'un job, bloc contigu par bloc contigu.
 * @param jobId EN: UUID of the job to purge. / FR: UUID du job à purger.
 */
void LogEntryModel::clearForJob(const QString &jobId)
{
    // EN: Walk backwards and drop contiguous runs, so the view is told exactly
    //     which rows disappeared instead of being reset wholesale.
    // FR: On parcourt a l envers et on retire des blocs contigus, pour que la vue
    //     sache exactement quelles lignes ont disparu au lieu d un reset global.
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

/// @brief EN: Changes the cap and trims immediately when the new cap is smaller. / FR: Change le plafond et élague immédiatement si le nouveau est plus petit.
void LogEntryModel::setMaxEntries(int max)
{
    m_maxEntries = qMax(1, max);
    // EN: Applying a smaller cap must take effect right away, not on next append.
    // FR: Un plafond plus petit doit s appliquer tout de suite, pas au prochain ajout.
    if (int(m_entries.size()) > m_maxEntries) {
        const int excess = int(m_entries.size()) - m_maxEntries;
        beginRemoveRows({}, 0, excess - 1);
        m_entries.remove(0, excess);
        endRemoveRows();
    }
}

// ══════════════════════════════════════════════════════════════════════════
//  EN: LogModel — filtered view / FR: LogModel — vue filtree
// ══════════════════════════════════════════════════════════════════════════

/**
 * @brief EN: Creates the proxy, installs its source and mirrors row changes to countChanged().
 *        FR: Crée le proxy, installe sa source et recopie les changements de lignes vers countChanged().
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
LogModel::LogModel(QObject *parent)
    : QSortFilterProxyModel{parent}
    , m_source(new LogEntryModel(this))
{
    setSourceModel(m_source);

    // EN: The proxy's own row count is what QML sees, so mirror every change.
    // FR: C'est le nombre de lignes du proxy que le QML voit : on recopie chaque changement.
    connect(this, &QAbstractItemModel::rowsInserted, this, &LogModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,  this, &LogModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,   this, &LogModel::countChanged);
}

/// @brief EN: Returns the number of rows accepted by the current filter. / FR: Retourne le nombre de lignes acceptées par le filtre courant.
int LogModel::rowCount(const QModelIndex &parent) const
{
    return QSortFilterProxyModel::rowCount(parent);
}

/**
 * @brief EN: Appends one line; visibility under the filter is entirely Qt's decision.
 *        FR: Ajoute une ligne ; la visibilité sous le filtre est entièrement décidée par Qt.
 * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
 * @param level EN: Severity key. / FR: Clé de sévérité.
 * @param message EN: Text of the line. / FR: Texte de la ligne.
 */
void LogModel::appendLine(const QString &jobId, const QString &level, const QString &message)
{
    // EN: Qt decides whether the new row is visible under the current filter;
    //     there is no bookkeeping left to get wrong.
    // FR: Qt decide si la nouvelle ligne est visible sous le filtre courant ;
    //     il ne reste plus de comptabilite a fausser.
    m_source->append(jobId, level, message);
}

/// @brief EN: Removes every line, visible or not. / FR: Retire toutes les lignes, visibles ou non.
void LogModel::clear()
{
    m_source->clearAll();
}

/// @brief EN: Removes the lines of one job from the storage. / FR: Retire du stockage les lignes d'un job.
void LogModel::clearForJob(const QString &jobId)
{
    m_source->clearForJob(jobId);
}

/**
 * @brief EN: Narrows the view to one job; an empty id shows everything.
 *        FR: Restreint la vue à un job ; un id vide affiche tout.
 * @param jobId EN: UUID to filter on. / FR: UUID sur lequel filtrer.
 */
void LogModel::setFilter(const QString &jobId)
{
    if (m_jobFilter == jobId)
        return;

    // EN: Qt 6.9 replaced invalidateFilter() with the begin/end pair, which
    //     lets views receive a coherent change instead of a full reset.
    // FR: Qt 6.9 a remplacé invalidateFilter() par la paire begin/end, qui
    //     permet aux vues de recevoir un changement cohérent au lieu d'un
    //     reset complet.
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    m_jobFilter = jobId;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_jobFilter = jobId;
    invalidateFilter();
#endif
    emit filterChanged();
    emit countChanged();
}

/// @brief EN: Clears the job filter. / FR: Efface le filtre de job.
void LogModel::clearFilter()
{
    setFilter(QString());
}

// ── EN: Copy / FR: Copie ──────────────────────────────────────────────────

/**
 * @brief EN: Formats one visible line as "hh:mm:ss [LEVEL] message".
 *        FR: Formate une ligne visible en "hh:mm:ss [LEVEL] message".
 * @param row EN: Zero-based row in the filtered view. / FR: Ligne indexée à partir de zéro dans la vue filtrée.
 * @return EN: The formatted line, or an empty string when out of range. / FR: La ligne formatée, ou une chaîne vide si hors limites.
 */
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

/**
 * @brief EN: Joins every visible line with newlines, ready to paste.
 *        FR: Joint toutes les lignes visibles par des retours à la ligne, prêt à coller.
 * @return EN: The whole visible log as plain text. / FR: Tout le journal visible en texte brut.
 */
QString LogModel::allText() const
{
    const int count = rowCount();

    QStringList lines;
    lines.reserve(count);
    for (int row = 0; row < count; ++row)
        lines << lineText(row);

    return lines.join(QLatin1Char('\n'));
}

/**
 * @brief EN: Copies the visible log to the clipboard.
 *        FR: Copie le journal visible dans le presse-papier.
 *
 * EN: Never wipes the clipboard when the log is empty.
 * FR: N'efface jamais le presse-papier lorsque le journal est vide.
 *
 * @return EN: Number of lines copied. / FR: Nombre de lignes copiées.
 */
int LogModel::copyAll() const
{
    const int count = rowCount();
    if (count == 0)
        return 0;   // EN: Never wipe the clipboard over an empty log. / FR: Ne jamais vider le presse-papier pour un journal vide.

    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(allText());
    return count;
}

/**
 * @brief EN: Copies one visible line to the clipboard.
 *        FR: Copie une ligne visible dans le presse-papier.
 * @param row EN: Zero-based row in the filtered view. / FR: Ligne indexée à partir de zéro dans la vue filtrée.
 * @return EN: true when the row existed and was copied. / FR: true si la ligne existait et a été copiée.
 */
bool LogModel::copyLine(int row) const
{
    const QString text = lineText(row);
    if (text.isEmpty())
        return false;

    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
    return true;
}

/**
 * @brief EN: Implements the job filter: no filter accepts everything, otherwise the jobId must match.
 *        FR: Implémente le filtre de job : sans filtre tout est accepté, sinon le jobId doit correspondre.
 * @param sourceRow EN: Row in the storage model. / FR: Ligne dans le modèle de stockage.
 * @param sourceParent EN: Parent index in the storage model. / FR: Index parent dans le modèle de stockage.
 * @return EN: true when the row must be visible. / FR: true lorsque la ligne doit être visible.
 */
bool LogModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_jobFilter.isEmpty())
        return true;   // EN: No filter: everything is visible. / FR: Pas de filtre : tout est visible.

    const QModelIndex index = m_source->index(sourceRow, 0, sourceParent);
    return m_source->data(index, LogEntryModel::JobIdRole).toString() == m_jobFilter;
}
