#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>


/*
 * ════════════════════════════════════════════════════════════════════
 *  LogModel — Le modèle de log live du BuildLogPanel
 * ════════════════════════════════════════════════════════════════════
 *
 *  Remplace le ListModel statique hardcodé dans BuildLogPanel.qml.
 *  Alimenté ligne par ligne par BuildRunner pendant l'exécution d'UBT.
 *
 *  EXPOSÉ AU QML :
 *    engine.rootContext()->setContextProperty("logModel", logModel);
 *
 *  DANS BuildLogPanel.qml (remplacement du Repeater statique) :
 *    Repeater {
 *        model: logModel          ← ce modèle
 *        delegate: RowLayout {
 *            Label { text: model.timeString }   ← "12:04:01"
 *            Label { text: model.level }        ← "WARN"
 *            Label { text: model.message }      ← le texte
 *        }
 *    }
 *
 *  FILTRE PAR JOB :
 *    En mode "viewingJob", le log affiche seulement les entrées
 *    du job sélectionné. setFilter(jobId) active ce filtre.
 *    setFilter("") ou clearFilter() revient au log global.
 *
 *  LIMITE MÉMOIRE :
 *    Par défaut, garde les 5000 dernières lignes.
 *    Les plus anciennes sont supprimées automatiquement (FIFO).
 * ════════════════════════════════════════════════════════════════════
 */


class LogModel : public QAbstractListModel
{
    Q_OBJECT

    // count : affiché nulle part dans l'UI mais utile pour du debug
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    explicit LogModel(QObject *parent = nullptr);

    /*
     * LogEntry : une ligne de log.
     * Correspond à une ligne de la sortie UBT parsée par BuildRunner.
     */
    struct LogEntry {
        QDateTime timestamp;  // Moment exact de réception de la ligne
        QString   level;      // "INFO" | "WARN" | "ERROR" | "SUCCESS"
        QString   message;    // La ligne UBT nettoyée
        QString   jobId;      // UUID du job qui a généré cette ligne
        // → permet le filtre par job
    };

    /*
     * Roles : les champs accessibles depuis le QML.
     * Chaque rôle correspond à un champ de LogEntry (ou dérivé).
     */
    enum Roles {
        TimestampRole = Qt::UserRole + 1,
        LevelRole,      // "INFO", "WARN", "ERROR", "SUCCESS" → couleur du badge
        MessageRole,    // Le texte affiché dans la dernière colonne
        JobIdRole,      // UUID du job (pour info, pas affiché directement)
        TimeStringRole  // "12:04:01" — timestamp formaté, prêt à afficher
    };
    Q_ENUM(Roles)


    // ── Interface QAbstractListModel ──────────────────────────────
    int      rowCount(const QModelIndex &parent = {}) const override;
    QVariant data    (const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // ── Alimentation (appelée par BuildQueue depuis onRunnerLogLine) ─
    /*
     * appendLine : ajoute une ligne au log.
     * Si m_currentFilter est actif et que jobId ne correspond pas,
     * la ligne est stockée mais n'apparaît pas dans la vue filtrée.
     * Si le nombre d'entrées dépasse m_maxEntries, les plus anciennes
     * sont supprimées (FIFO).
     */
    Q_INVOKABLE void appendLine(const QString &jobId,
                                const QString &level,
                                const QString &message);

    // ── Actions exposées au QML ───────────────────────────────────
    /*
     * clear : vide toutes les entrées (bouton "Clear" dans BuildLogPanel).
     * Appelé depuis Connections { target: buildLog; function onClearLogRequested() }
     */
    Q_INVOKABLE void clear();

    /*
     * clearForJob : supprime uniquement les entrées d'un job spécifique.
     * Utile quand on relance un job qui avait échoué.
     */
    Q_INVOKABLE void clearForJob(const QString &jobId);

    /*
     * setFilter / clearFilter : active/désactive le filtre par job.
     *
     * Quand un job est sélectionné dans la sidebar (viewingJob = true),
     * MainScreen.qml appelle :
     *   logModel.setFilter(currentJobId)
     * → Le log n'affiche que les lignes de ce job.
     *
     * Quand l'utilisateur désélectionne (✕ Fermer) :
     *   logModel.clearFilter()
     * → Le log affiche toutes les lignes de tous les jobs.
     */
    Q_INVOKABLE void setFilter  (const QString &jobId);
    Q_INVOKABLE void clearFilter();

    /*
     * setMaxEntries : configure la limite mémoire.
     * Par défaut 5000 lignes. Suffisant pour des builds normaux.
     * Au-delà, les plus anciennes sont supprimées automatiquement.
     */
    void setMaxEntries(int max) { m_maxEntries = max; }

signals:
    void countChanged();

private:
    QList<LogEntry> m_entries;          // Toutes les entrées (filtrées ou non)
    QList<int>      m_filteredIndices;  // Indices de m_entries passant le filtre
    QString         m_currentFilter;    // "" = pas de filtre, sinon UUID du job
    int             m_maxEntries { 5000 };

    /*
     * rebuildFilter : recalcule m_filteredIndices quand le filtre change.
     * Appelé par setFilter() et clearFilter().
     * Émet beginResetModel/endResetModel pour forcer le re-rendu du QML.
     */
    void rebuildFilter();
};

#endif // LOGMODEL_H
