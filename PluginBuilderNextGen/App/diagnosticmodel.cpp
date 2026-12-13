#include "diagnosticmodel.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

using namespace pb;

// ══════════════════════════════════════════════════════════════════════════
//  EN: DiagnosticEntryModel — storage / FR: DiagnosticEntryModel — stockage
// ══════════════════════════════════════════════════════════════════════════

/// @brief EN: Creates an empty diagnostic storage. / FR: Crée un stockage de diagnostics vide.
DiagnosticEntryModel::DiagnosticEntryModel(QObject *parent)
    : QAbstractListModel{parent}
{
}

/// @brief EN: Returns the number of stored diagnostics. / FR: Retourne le nombre de diagnostics stockés.
int DiagnosticEntryModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_entries.size());
}

/**
 * @brief EN: Returns one role of one stored diagnostic.
 *        FR: Retourne un rôle d'un diagnostic stocké.
 * @param index EN: Row of the diagnostic. / FR: Ligne du diagnostic.
 * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
 * @return EN: The requested value, or an invalid QVariant. / FR: La valeur demandée, ou un QVariant invalide.
 */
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
        // EN: The compact form the panel shows: "Auth.cpp:120".
        // FR: La forme compacte affichee par le panneau : "Auth.cpp:120".
        return e.line > 0 ? (e.fileName + QLatin1Char(':') + QString::number(e.line))
                          : e.fileName;
    default: return {};
    }
}

/// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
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

/**
 * @brief EN: Appends a parsed diagnostic after making room for it.
 *        FR: Ajoute un diagnostic analysé après lui avoir fait de la place.
 * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
 * @param d EN: Parsed diagnostic from OutputParser. / FR: Diagnostic analysé par OutputParser.
 */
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

/// @brief EN: Drops the oldest rows until one more entry fits under the cap. / FR: Abandonne les lignes les plus anciennes jusqu'à ce qu'une entrée de plus tienne sous le plafond.
void DiagnosticEntryModel::trimToCap()
{
    if (m_maxEntries <= 0 || m_entries.size() < m_maxEntries)
        return;
    const int excess = int(m_entries.size()) - m_maxEntries + 1;
    beginRemoveRows({}, 0, excess - 1);
    m_entries.remove(0, excess);
    endRemoveRows();
}

/// @brief EN: Removes every stored diagnostic in a single reset. / FR: Retire tous les diagnostics stockés en une seule réinitialisation.
void DiagnosticEntryModel::clearAll()
{
    if (m_entries.isEmpty())
        return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

/**
 * @brief EN: Removes every diagnostic of one job, contiguous run by contiguous run.
 *        FR: Retire tous les diagnostics d'un job, bloc contigu par bloc contigu.
 * @param jobId EN: UUID of the job to purge. / FR: UUID du job à purger.
 */
void DiagnosticEntryModel::clearForJob(const QString &jobId)
{
    // EN: Same contiguous-run removal as the log model: the view learns exactly
    //     which rows went away instead of being reset wholesale.
    // FR: Meme retrait par blocs contigus que le modele de journal : la vue sait
    //     exactement quelles lignes ont disparu au lieu d un reset global.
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
//  EN: DiagnosticModel — filtered view / FR: DiagnosticModel — vue filtree
// ══════════════════════════════════════════════════════════════════════════

/**
 * @brief EN: Creates the proxy, installs its source and mirrors row changes to countChanged().
 *        FR: Crée le proxy, installe sa source et recopie les changements de lignes vers countChanged().
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
DiagnosticModel::DiagnosticModel(QObject *parent)
    : QSortFilterProxyModel{parent}
    , m_source(new DiagnosticEntryModel(this))
{
    setSourceModel(m_source);

    connect(this, &QAbstractItemModel::rowsInserted, this, &DiagnosticModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,  this, &DiagnosticModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,   this, &DiagnosticModel::countChanged);
}

/// @brief EN: Returns the number of diagnostics accepted by the current filter. / FR: Retourne le nombre de diagnostics acceptés par le filtre courant.
int DiagnosticModel::rowCount(const QModelIndex &parent) const
{
    return QSortFilterProxyModel::rowCount(parent);
}

/**
 * @brief EN: Counts the visible rows whose level is exactly "ERROR".
 *        FR: Compte les lignes visibles dont le niveau est exactement "ERROR".
 * @return EN: Number of visible errors. / FR: Nombre d'erreurs visibles.
 */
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

/**
 * @brief EN: Tries to parse a raw line into a diagnostic and stores it on success.
 *        FR: Tente d'analyser une ligne brute en diagnostic et le stocke en cas de succès.
 *
 * EN: This is the bridge from the raw UAT output to the "Errors" panel: only lines that look
 *     like compiler diagnostics make it through, which is what removes the noise.
 * FR: C'est le pont entre la sortie brute d'UAT et le panneau "Errors" : seules les lignes
 *     qui ressemblent à des diagnostics compilateur passent, ce qui élimine le bruit.
 *
 * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
 * @param message EN: Raw log line. / FR: Ligne de journal brute.
 * @return EN: true when a diagnostic was recognised and stored. / FR: true lorsqu'un diagnostic a été reconnu et stocké.
 */
bool DiagnosticModel::ingest(const QString &jobId, const QString &message)
{
    const auto diagnostic = OutputParser::parseDiagnostic(message);
    if (!diagnostic)
        return false;
    m_source->append(jobId, *diagnostic);
    return true;
}

/// @brief EN: Removes every diagnostic. / FR: Retire tous les diagnostics.
void DiagnosticModel::clear()
{
    m_source->clearAll();
}

/// @brief EN: Removes the diagnostics of one job from the storage. / FR: Retire du stockage les diagnostics d'un job.
void DiagnosticModel::clearForJob(const QString &jobId)
{
    m_source->clearForJob(jobId);
}

/**
 * @brief EN: Narrows the view to one job; an empty id shows everything.
 *        FR: Restreint la vue à un job ; un id vide affiche tout.
 * @param jobId EN: UUID to filter on. / FR: UUID sur lequel filtrer.
 */
void DiagnosticModel::setFilter(const QString &jobId)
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
    emit countChanged();
}

/// @brief EN: Clears the job filter. / FR: Efface le filtre de job.
void DiagnosticModel::clearFilter()
{
    setFilter(QString());
}

/**
 * @brief EN: Opens the folder containing the source file of one visible diagnostic.
 *        FR: Ouvre le dossier contenant le fichier source d'un diagnostic visible.
 *
 * EN: A path that does not exist locally (another machine) is silently ignored.
 * FR: Un chemin inexistant localement (autre machine) est ignoré silencieusement.
 *
 * @param row EN: Zero-based row in the filtered view. / FR: Ligne indexée à partir de zéro dans la vue filtrée.
 */
void DiagnosticModel::revealFile(int row) const
{
    if (row < 0 || row >= rowCount())
        return;

    const QString path =
        data(index(row, 0), DiagnosticEntryModel::FileRole).toString();

    const QFileInfo info(path);
    if (!info.exists())
        return;   // EN: The compiler may report a path from another machine. / FR: Le compilateur peut rapporter un chemin d'une autre machine.

    QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

/**
 * @brief EN: Implements the job filter over the storage model.
 *        FR: Implémente le filtre de job sur le modèle de stockage.
 * @param sourceRow EN: Row in the storage model. / FR: Ligne dans le modèle de stockage.
 * @param sourceParent EN: Parent index in the storage model. / FR: Index parent dans le modèle de stockage.
 * @return EN: true when the row must be visible. / FR: true lorsque la ligne doit être visible.
 */
bool DiagnosticModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_jobFilter.isEmpty())
        return true;

    const QModelIndex idx = m_source->index(sourceRow, 0, sourceParent);
    return m_source->data(idx, DiagnosticEntryModel::JobIdRole).toString() == m_jobFilter;
}
