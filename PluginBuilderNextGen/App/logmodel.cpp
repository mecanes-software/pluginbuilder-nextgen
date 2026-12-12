#include "logmodel.h"

#include <algorithm>

namespace {
// EN: Cap on a single message so one runaway UBT line (binary junk, huge JSON dump)
//     cannot monopolise memory; the tail is silently dropped.
// FR: Plafond d'un message pour qu'une ligne UBT démesurée (binaire, dump JSON géant)
//     ne puisse pas monopoliser la mémoire ; la fin est silencieusement coupée.
constexpr int kMaxMessageLength = 4000;
}

// ── EN: Constructor ───────────────────────────────────────────────────────────
// ── FR: Constructeur ──────────────────────────────────────────────────────────
/**
 * @brief EN: Creates the model with no rows and the default 5000-entry cap.
 *        FR: Crée le modèle sans ligne et avec le plafond par défaut de 5000 entrées.
 *
 * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
 */
LogModel::LogModel(QObject *parent)
    : QAbstractListModel{parent}
{}

// ── EN: rowCount — how many rows are visible (depends on the active filter) ───
// ── FR: rowCount : combien de lignes sont visibles (selon le filtre actif) ────
/**
 * @brief EN: Visible row count, i.e. the size of the filtered projection.
 *        FR: Nombre de lignes visibles, c'est-à-dire la taille de la projection filtrée.
 *
 * @param parent EN: Must be invalid; a valid parent means a child of a row, impossible here.
 *               FR: Doit être invalide ; un parent valide désignerait un enfant de ligne,
 *               impossible ici.
 * @return EN: Size of m_entries, or of m_filteredIndices when a filter is set.
 *         FR: Taille de m_entries, ou de m_filteredIndices quand un filtre est posé.
 */
int LogModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    // EN: if a filter is active → only the filtered indices, otherwise all entries.
    // FR: Si filtre actif → seulement les indices filtrés, sinon toutes les entrées
    return m_currentFilter.isEmpty() ? m_entries.size() : m_filteredIndices.size();
}

// ── EN: data — returns the value of one cell for a given role ─────────────────
// ── FR: data : retourne la valeur d'une cellule pour un rôle donné ────────────
/**
 * @brief EN: Returns the value of `role` for the row at `index`.
 *        FR: Retourne la valeur de `role` pour la ligne `index`.
 *
 * EN: When a filter is active, `index.row()` addresses m_filteredIndices, not
 *     m_entries; the translation returns -1 for a stale index and the function then
 *     answers with an invalid QVariant. TimeString is derived on the fly so the
 *     stored entry stays timezone-complete.
 * FR: Quand un filtre est actif, `index.row()` adresse m_filteredIndices et non
 *     m_entries ; la traduction renvoie -1 pour un indice périmé et la fonction
 *     répond alors par un QVariant invalide. TimeString est dérivé à la volée pour
 *     que l'entrée stockée reste complète côté fuseau horaire.
 *
 * @param index EN: View row. / FR: Ligne de la vue.
 * @param role  EN: One value of Roles. / FR: Une valeur de Roles.
 * @return EN: The requested field, or an invalid QVariant for unknown roles.
 *         FR: Le champ demandé, ou un QVariant invalide pour un rôle inconnu.
 */
QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) return {};

    // EN: gets the real entry depending on whether the filter is active or not.
    // FR: Récupère l'entrée réelle selon que le filtre est actif ou non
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

// ── EN: roleNames — maps the integers to names usable in QML ──────────────────
// ── FR: roleNames : mappe les entiers vers les noms utilisables dans le QML ───
/**
 * @brief EN: Supplies the QML property names exposed by every delegate.
 *        FR: Fournit les noms de propriétés QML exposés à chaque délégué.
 *
 * @return EN: Map of Roles to lowercase names matching BuildLogPanel.qml bindings.
 *         FR: Table des Roles vers des noms en minuscules correspondant aux bindings
 *         de BuildLogPanel.qml.
 */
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

// ── EN: appendLine — appends one log line (called by BuildQueue) ──────────────
// ── FR: appendLine : ajoute une ligne de log (appelée par BuildQueue) ─────────
/**
 * @brief EN: Appends one log line with an implicit "now" timestamp.
 *        FR: Ajoute une ligne de log avec un horodatage implicite "maintenant".
 *
 * EN: Ordering subtlety: the FIFO eviction runs before the insert, so the insertion
 *     row is always the current last row and the model never exceeds the cap. When
 *     the new line is hidden by the filter, neither beginInsertRows nor countChanged
 *     is emitted, which keeps the visible list perfectly stable.
 * FR: Subtilité d'ordre : l'éviction FIFO passe avant l'insertion, la ligne insérée est
 *     donc toujours la dernière courante et le modèle ne dépasse jamais le plafond.
 *     Quand la nouvelle ligne est masquée par le filtre, ni beginInsertRows ni
 *     countChanged n'est émis, ce qui garde la liste visible parfaitement stable.
 *
 * @param jobId   EN: Emitting job UUID (may be empty for global lines).
 *                FR: UUID du job émetteur (peut être vide pour les lignes globales).
 * @param level   EN: INFO / WARN / ERROR / SUCCESS. / FR: INFO / WARN / ERROR / SUCCESS.
 * @param message EN: Text line, truncated to kMaxMessageLength characters.
 *                FR: Ligne de texte, tronquée à kMaxMessageLength caractères.
 */
void LogModel::appendLine(const QString &jobId, const QString &level, const QString &message)
{
    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level     = level;
    entry.message   = message.left(kMaxMessageLength);
    entry.jobId     = jobId;

    // EN: Bounded FIFO: eviction happens first so the subsequent insert uses rowCount()
    //     as the insertion point without ever exceeding m_maxEntries (the oldest entry
    //     may be visible or not).
    // FR: FIFO borné : l'éviction passe d'abord pour que l'insertion suivante utilise
    //     rowCount() comme point d'insertion sans jamais dépasser m_maxEntries (l'entrée
    //     la plus ancienne peut être visible ou non).
    if (m_entries.size() >= m_maxEntries)
        removeOldestEntry();

    // EN: A line is "visible" when no filter is set or when it belongs to the filtered job.
    // FR: Une ligne est "visible" si aucun filtre n'est posé ou si elle appartient au job filtré.
    const bool visible = m_currentFilter.isEmpty() || jobId == m_currentFilter;

    if (visible)
        beginInsertRows({}, rowCount(), rowCount());

    m_entries.append(entry);
    // EN: Keep the filtered cache in sync; the stored index is the position in m_entries.
    // FR: Garde le cache filtré synchronisé ; l'indice stocké est la position dans m_entries.
    if (!m_currentFilter.isEmpty() && visible)
        m_filteredIndices.append(m_entries.size() - 1);

    if (visible) {
        endInsertRows();
        emit countChanged();
    }
}

// ── EN: clear — empties the whole log ("Clear" button in the panel) ──────────
// ── FR: clear : vide tout le log (bouton "Clear" dans le panel) ──────────────
/**
 * @brief EN: Clears the entire history, filtered or not.
 *        FR: Vide tout l'historique, filtré ou non.
 *
 * EN: A full model reset is used because every row disappears; the filter itself is
 *     intentionally kept so the panel stays on the selected job with an empty log.
 * FR: Une réinitialisation complète du modèle est utilisée car toutes les lignes
 *     disparaissent ; le filtre est volontairement conservé pour que le panneau reste
 *     sur le job sélectionné avec un log vide.
 */
void LogModel::clear()
{
    beginResetModel();
    m_entries.clear();
    m_filteredIndices.clear();
    endResetModel();
    emit countChanged();
}

// ── EN: clearForJob — removes only the lines of a specific job ───────────────
// ── FR: clearForJob : supprime seulement les lignes d'un job spécifique ──────
/**
 * @brief EN: Erases every row whose jobId matches, then rebuilds the filter cache.
 *        FR: Efface toutes les lignes dont le jobId correspond, puis reconstruit le
 *        cache de filtre.
 *
 * EN: remove_if + erase keeps the relative order of the surviving lines. The reset
 *     is mandatory here because dozens of rows may vanish at arbitrary positions and
 *     a reset is cheaper and safer than a remove range.
 * FR: remove_if + erase conserve l'ordre relatif des lignes survivantes. La
 *     réinitialisation est obligatoire ici car des dizaines de lignes peuvent
 *     disparaître à des positions arbitraires ; un reset est moins coûteux et plus sûr
 *     qu'une plage de suppression.
 *
 * @param jobId EN: Job whose lines are removed. / FR: Job dont les lignes sont supprimées.
 */
void LogModel::clearForJob(const QString &jobId)
{
    beginResetModel();
    m_entries.erase(
        std::remove_if(m_entries.begin(), m_entries.end(),
                       [&](const LogEntry &e){ return e.jobId == jobId; }),
        m_entries.end()
        );
    rebuildFilterData();
    endResetModel();
    emit countChanged();
}

// ── EN: setFilter — enables the filter so only one job is displayed ──────────
// ── FR: setFilter : active le filtre pour n'afficher qu'un job ───────────────
/**
 * @brief EN: Applies (or replaces) the job filter.
 *        FR: Applique (ou remplace) le filtre par job.
 *
 * EN: The early return avoids emitting a reset when the caller re-applies the same
 *     id, which happens on every selection refresh in QML.
 * FR: Le retour anticipé évite d'émettre un reset quand l'appelant repose le même
 *     identifiant, ce qui arrive à chaque rafraîchissement de sélection en QML.
 *
 * @param jobId EN: Job to show; empty behaves like clearFilter().
 *              FR: Job à afficher ; vide se comporte comme clearFilter().
 */
void LogModel::setFilter(const QString &jobId)
{
    if (m_currentFilter == jobId)
        return;

    beginResetModel();
    m_currentFilter = jobId;
    rebuildFilterData();
    endResetModel();
    emit countChanged();
}

// ── EN: clearFilter — disables the filter → the whole log is visible ─────────
// ── FR: clearFilter : désactive le filtre → tout le log est visible ──────────
/**
 * @brief EN: Returns to the global (unfiltered) log.
 *        FR: Revient au log global (non filtré).
 *
 * EN: Guarded by an emptiness test: calling it twice must not trigger a second
 *     model reset, which would make the QML list flicker.
 * FR: Protégé par un test de vacuité : l'appeler deux fois ne doit pas déclencher un
 *     second reset du modèle, ce qui ferait clignoter la liste QML.
 */
void LogModel::clearFilter()
{
    if (m_currentFilter.isEmpty())
        return;

    beginResetModel();
    m_currentFilter.clear();
    m_filteredIndices.clear();
    endResetModel();
    emit countChanged();
}

// ── EN: rebuildFilterData — recomputes the visible indices without notification ───
// ── FR: rebuildFilterData : recalcule les indices visibles sans notification ───
/**
 * @brief EN: Rebuilds the visible-index cache from scratch.
 *        FR: Reconstruit de zéro le cache des indices visibles.
 *
 * EN: Silent by design: the caller owns the begin/endResetModel pair. With no filter
 *     the cache is simply emptied, since rowCount() then reads m_entries directly.
 * FR: Silencieux par conception : l'appelant gère la paire begin/endResetModel. Sans
 *     filtre le cache est simplement vidé, car rowCount() lit alors m_entries
 *     directement.
 */
void LogModel::rebuildFilterData()
{
    m_filteredIndices.clear();
    if (m_currentFilter.isEmpty())
        return;

    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].jobId == m_currentFilter)
            m_filteredIndices.append(i);
    }
}

// ── EN: removeOldestEntry — removes entry 0 while keeping the model consistent ───
// ── FR: removeOldestEntry : retire l'entrée 0 en gardant le modèle cohérent ───
/**
 * @brief EN: Evicts index 0 from the history while keeping the filtered cache valid.
 *        FR: Évince l'indice 0 de l'historique tout en gardant le cache filtré valide.
 *
 * EN: The row is announced to views only if it was visible under the active filter;
 *     hidden evictions stay invisible, which is what users expect when watching a
 *     single job. After removal every cached index is shifted down by one, and the
 *     first cached index is dropped when it pointed at row 0.
 * FR: La ligne n'est annoncée aux vues que si elle était visible sous le filtre actif ;
 *     les évictions masquées restent invisibles, ce que l'utilisateur attend en
 *     observant un seul job. Après suppression chaque indice en cache est décalé de
 *     un, et le premier indice en cache est retiré s'il pointait la ligne 0.
 */
void LogModel::removeOldestEntry()
{
    if (m_entries.isEmpty())
        return;

    const bool visible = m_currentFilter.isEmpty()
                      || m_entries.first().jobId == m_currentFilter;

    if (visible)
        beginRemoveRows({}, 0, 0);

    m_entries.removeFirst();
    if (!m_filteredIndices.isEmpty() && m_filteredIndices.first() == 0)
        m_filteredIndices.removeFirst();
    for (int &index : m_filteredIndices)
        --index;

    if (visible) {
        endRemoveRows();
        emit countChanged();
    }
}

// ── EN: setMaxEntries — clamps the memory limit to at least 1 line ───────────
// ── FR: setMaxEntries : borne la limite mémoire à au moins 1 ligne ───────────
/**
 * @brief EN: Updates the FIFO cap and trims immediately if the history is longer.
 *        FR: Met à jour le plafond FIFO et élague immédiatement si l'historique est
 *        plus long.
 *
 * @param max EN: Requested cap; clamped with qMax(1, max) to stay strictly positive.
 *            FR: Plafond demandé ; borné par qMax(1, max) pour rester strictement positif.
 */
void LogModel::setMaxEntries(int max)
{
    m_maxEntries = qMax(1, max);
    while (m_entries.size() > m_maxEntries)
        removeOldestEntry();
}
