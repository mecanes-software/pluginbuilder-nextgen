#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>


/*
 * ════════════════════════════════════════════════════════════════════
 *  LogModel — The live log model of BuildLogPanel
 * ════════════════════════════════════════════════════════════════════
 *
 * EN:
 *  Replaces the static ListModel hardcoded in BuildLogPanel.qml.
 *  Fed line by line by BuildRunner while UBT runs.
 *
 *  EXPOSED TO QML:
 *    engine.rootContext()->setContextProperty("logModel", logModel);
 *
 *  IN BuildLogPanel.qml (replacement of the static Repeater):
 *    Repeater {
 *        model: logModel          ← this model
 *        delegate: RowLayout {
 *            Label { text: model.timeString }   ← "12:04:01"
 *            Label { text: model.level }        ← "WARN"
 *            Label { text: model.message }      ← the text
 *        }
 *    }
 *
 *  FILTER BY JOB:
 *    In "viewingJob" mode, the log only shows the entries of the selected
 *    job. setFilter(jobId) enables that filter.
 *    setFilter("") or clearFilter() returns to the global log.
 *
 *  MEMORY LIMIT:
 *    By default, keeps the last 5000 lines.
 *    Older ones are dropped automatically (FIFO).
 *
 * FR:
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


/**
 * @class LogModel
 * @brief EN: Live, memory-bounded log model exposed to QML as `logModel`.
 *        FR: Modèle de log vivant, à mémoire bornée, exposé au QML sous `logModel`.
 *
 * EN: Replaces the static ListModel that used to be hardcoded in BuildLogPanel.qml.
 *     BuildQueue pushes one row per UBT output line through appendLine(); the QML
 *     Repeater reads `timeString`, `level` and `message`.
 * FR: Remplace le ListModel statique qui était codé en dur dans BuildLogPanel.qml.
 *     BuildQueue pousse une ligne par sortie d'UBT via appendLine() ; le Repeater QML
 *     lit `timeString`, `level` et `message`.
 *
 * EN: Two invariants drive the implementation: (1) the full history is always kept in
 *     m_entries, filtering is only a view over it, so switching jobs never loses
 *     lines; (2) memory is capped, the oldest entry is dropped in FIFO order once
 *     m_maxEntries is reached.
 * FR: Deux invariants guident l'implémentation : (1) l'historique complet est toujours
 *     conservé dans m_entries, le filtre n'est qu'une vue dessus, changer de job ne
 *     perd donc jamais de lignes ; (2) la mémoire est plafonnée, l'entrée la plus
 *     ancienne est supprimée en FIFO dès que m_maxEntries est atteint.
 *
 * EN: Not thread-safe: appendLine() must be called from the thread owning the model
 *     (the GUI thread), which is the case because BuildQueue relays process output
 *     with queued connections.
 * FR: Non réentrant : appendLine() doit être appelé depuis le thread propriétaire du
 *     modèle (le thread GUI), ce qui est le cas car BuildQueue relaie la sortie du
 *     processus par connexions queued.
 */
class LogModel : public QAbstractListModel
{
    Q_OBJECT

    // EN: count: displayed nowhere in the UI but useful for debugging.
    // FR: count : affiché nulle part dans l'UI mais utile pour du debug
    /**
     * @brief EN: Number of rows currently visible (filter applied), useful for tests
     *        and QML debug bindings.
     *        FR: Nombre de lignes actuellement visibles (filtre appliqué), utile pour
     *        les tests et les bindings de debug QML.
     */
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    /**
     * @brief EN: Creates an empty model with the default 5000-line cap.
     *        FR: Crée un modèle vide avec le plafond par défaut de 5000 lignes.
     *
     * @param parent EN: Optional QObject owner. / FR: Propriétaire QObject optionnel.
     */
    explicit LogModel(QObject *parent = nullptr);

    /*
     * EN: LogEntry — one log line.
     *     Corresponds to one line of the UBT output parsed by BuildRunner.
     * FR: LogEntry : une ligne de log.
     * Correspond à une ligne de la sortie UBT parsée par BuildRunner.
     */
    /**
     * @struct LogEntry
     * @brief EN: One parsed log row, stored by value inside the model.
     *        FR: Une ligne de log analysée, stockée par valeur dans le modèle.
     *
     * EN: Plain value type: no QObject, no ownership, cheap to copy and to erase.
     *     The level is pre-classified by the runner; the model never re-parses text.
     * FR: Type valeur simple : pas de QObject, pas de propriété, copie et effacement
     *     peu coûteux. Le niveau est pré-classé par le runner ; le modèle ne réanalyse
     *     jamais le texte.
     */
    struct LogEntry {
        /// EN: Exact reception time, formatted on demand as "hh:mm:ss".
        /// FR: Instant exact de réception, formaté à la demande en "hh:mm:ss".
        QDateTime timestamp;  // EN: exact time the line was received. / FR: Moment exact de réception de la ligne
        /// EN: Severity tag driving the badge colour: INFO, WARN, ERROR or SUCCESS.
        /// FR: Étiquette de gravité pilotant la couleur du badge : INFO, WARN, ERROR
        /// ou SUCCESS.
        QString   level;      // "INFO" | "WARN" | "ERROR" | "SUCCESS"
        /// EN: Cleaned UBT line, already truncated to 4000 characters by appendLine().
        /// FR: Ligne UBT nettoyée, déjà tronquée à 4000 caractères par appendLine().
        QString   message;    // EN: the cleaned UBT line. / FR: La ligne UBT nettoyée
        /// EN: UUID of the producing job, used by setFilter()/clearForJob().
        /// FR: UUID du job producteur, utilisé par setFilter()/clearForJob().
        QString   jobId;      // EN: UUID of the job that produced this line. / FR: UUID du job qui a généré cette ligne
        // EN: → allows filtering by job.
        // FR: → permet le filtre par job.
    };

    /*
     * EN: Roles — the fields accessible from QML.
     *     Each role maps to a LogEntry field (or a derived one).
     * FR: Roles : les champs accessibles depuis le QML.
     * Chaque rôle correspond à un champ de LogEntry (ou dérivé).
     */
    /**
     * @enum Roles
     * @brief EN: QML-visible roles; the numeric values are offset from Qt::UserRole.
     *        FR: Rôles visibles depuis le QML ; les valeurs numériques partent de
     *        Qt::UserRole.
     *
     * EN: The names returned by roleNames() must stay in sync with the QML delegate
     *     bindings (`model.timeString`, `model.level`, ...).
     * FR: Les noms renvoyés par roleNames() doivent rester synchronisés avec les
     *     bindings du délégué QML (`model.timeString`, `model.level`, ...).
     */
    enum Roles {
        /// EN: Raw QDateTime, for sorting or tooltips. / FR: QDateTime brut, pour le tri ou les infobulles.
        TimestampRole = Qt::UserRole + 1,
        LevelRole,      ///< EN: severity tag ("INFO", "WARN", "ERROR", "SUCCESS") driving the badge colour. / FR: étiquette de gravité ("INFO", "WARN", "ERROR", "SUCCESS") pilotant la couleur du badge.
        MessageRole,    ///< EN: text displayed in the last column. / FR: texte affiché dans la dernière colonne.
        JobIdRole,      ///< EN: UUID of the job, for information only (not displayed directly). / FR: UUID du job, pour information seulement (pas affiché directement).
        TimeStringRole  ///< EN: "12:04:01" — formatted timestamp, ready to display. / FR: "12:04:01" — horodatage formaté, prêt à afficher.
    };
    Q_ENUM(Roles)


    // ── EN: QAbstractListModel interface ──────────────────────────
    // ── FR: Interface QAbstractListModel ──────────────────────────
    /**
     * @brief EN: Number of visible rows, which depends on the active filter.
     *        FR: Nombre de lignes visibles, qui dépend du filtre actif.
     *
     * EN: A valid parent means "child of a row", which a list model never has, hence 0.
     * FR: Un parent valide signifie "enfant d'une ligne", ce qu'un modèle liste n'a
     *     jamais, d'où 0.
     *
     * @param parent EN: Parent index, always invalid for a flat list.
     *               FR: Index parent, toujours invalide pour une liste plate.
     * @return EN: m_entries size without filter, m_filteredIndices size with one.
     *         FR: Taille de m_entries sans filtre, taille de m_filteredIndices avec filtre.
     */
    int      rowCount(const QModelIndex &parent = {}) const override;
    /**
     * @brief EN: Returns the value of one role for one row.
     *        FR: Retourne la valeur d'un rôle pour une ligne donnée.
     *
     * EN: Row indices are view indices; they are translated to real indices through
     *     m_filteredIndices when a filter is active. Out-of-range access returns an
     *     invalid QVariant rather than crashing the QML engine.
     * FR: Les indices de ligne sont des indices de vue ; ils sont traduits en indices
     *     réels via m_filteredIndices quand un filtre est actif. Un accès hors bornes
     *     retourne un QVariant invalide au lieu de faire planter le moteur QML.
     *
     * @param index EN: View row. / FR: Ligne de la vue.
     * @param role  EN: One of Roles. / FR: Un des Roles.
     * @return EN: The requested value, or an invalid QVariant for unknown roles.
     *         FR: La valeur demandée, ou un QVariant invalide pour un rôle inconnu.
     */
    QVariant data    (const QModelIndex &index, int role) const override;
    /**
     * @brief EN: Maps role integers to the property names used in QML delegates.
     *        FR: Associe les entiers de rôle aux noms de propriétés utilisés dans les
     *        délégués QML.
     *
     * @return EN: One entry per value of Roles. / FR: Une entrée par valeur de Roles.
     */
    QHash<int, QByteArray> roleNames() const override;

    // ── EN: Feeding (called by BuildQueue from onRunnerLogLine) ──────
    // ── FR: Alimentation (appelée par BuildQueue depuis onRunnerLogLine) ───
    /**
     * @brief EN: Appends one log line produced by a given job.
     *        FR: Ajoute une ligne de log produite par un job donné.
     *
     * EN: The timestamp is taken now, the message is truncated to 4000 characters to
     *     bound a single row, and the entry is inserted with the begin/endInsertRows
     *     pair expected by views. A line that does not match the active filter is
     *     still stored (history is complete) but emits no model notification, so the
     *     visible list does not jump. When the cap is reached the oldest entry is
     *     removed first, keeping memory flat during long builds.
     * FR: L'horodatage est pris au moment de l'appel, le message est tronqué à 4000
     *     caractères pour borner une ligne, et l'entrée est insérée avec la paire
     *     begin/endInsertRows attendue par les vues. Une ligne qui ne correspond pas au
     *     filtre actif est tout de même stockée (l'historique reste complet) mais
     *     n'émet aucune notification de modèle, la liste visible ne saute donc pas.
     *     Quand le plafond est atteint, l'entrée la plus ancienne est retirée d'abord,
     *     ce qui maintient la mémoire stable pendant les longs builds.
     *
     * @param jobId   EN: UUID of the emitting job; empty for global messages.
     *                FR: UUID du job émetteur ; vide pour les messages globaux.
     * @param level   EN: INFO, WARN, ERROR or SUCCESS tag. / FR: Étiquette INFO, WARN, ERROR ou SUCCESS.
     * @param message EN: Raw text line, already stripped of the UBT prefix.
     *                FR: Ligne de texte brute, déjà débarrassée du préfixe UBT.
     */
    /*
     * EN: appendLine — appends one line to the log.
     *     If m_currentFilter is active and jobId does not match, the line is
     *     stored but does not appear in the filtered view.
     *     If the entry count exceeds m_maxEntries, the oldest ones are removed
     *     (FIFO).
     * FR: appendLine : ajoute une ligne au log.
     * Si m_currentFilter est actif et que jobId ne correspond pas,
     * la ligne est stockée mais n'apparaît pas dans la vue filtrée.
     * Si le nombre d'entrées dépasse m_maxEntries, les plus anciennes
     * sont supprimées (FIFO).
     */
    Q_INVOKABLE void appendLine(const QString &jobId,
                                const QString &level,
                                const QString &message);

    // ── EN: Actions exposed to QML ────────────────────────────────
    // ── FR: Actions exposées au QML ───────────────────────────────
    /**
     * @brief EN: Removes every entry and resets the filtered index cache.
     *        FR: Supprime toutes les entrées et réinitialise le cache d'indices filtrés.
     *
     * EN: Exposed to QML for the "Clear" button of BuildLogPanel; uses
     *     beginResetModel()/endResetModel() so views rebuild from scratch.
     * FR: Exposé au QML pour le bouton "Clear" de BuildLogPanel ; utilise
     *     beginResetModel()/endResetModel() pour que les vues se reconstruisent.
     */
    /*
     * EN: clear — empties every entry ("Clear" button in BuildLogPanel).
     *     Called from Connections { target: buildLog; function onClearLogRequested() }
     * FR: clear : vide toutes les entrées (bouton "Clear" dans BuildLogPanel).
     * Appelé depuis Connections { target: buildLog; function onClearLogRequested() }
     */
    Q_INVOKABLE void clear();

    /**
     * @brief EN: Removes every entry belonging to one job, leaving other jobs intact.
     *        FR: Supprime toutes les entrées d'un job, en laissant les autres intactes.
     *
     * EN: Typical use: relaunching a failed job with a clean slate. The erase/remove_if
     *     pass is O(n) and the filtered index cache is rebuilt afterwards, since all
     *     indices after the removed rows have shifted.
     * FR: Usage typique : relancer un job en échec avec une ardoise propre. Le passage
     *     erase/remove_if est en O(n) et le cache d'indices filtrés est reconstruit
     *     ensuite, car tous les indices suivant les lignes supprimées ont bougé.
     *
     * @param jobId EN: UUID of the job whose lines must disappear.
     *              FR: UUID du job dont les lignes doivent disparaître.
     */
    /*
     * EN: clearForJob — removes only the entries of one specific job.
     *     Useful when relaunching a job that had failed.
     * FR: clearForJob : supprime uniquement les entrées d'un job spécifique.
     * Utile quand on relance un job qui avait échoué.
     */
    Q_INVOKABLE void clearForJob(const QString &jobId);

    /**
     * @brief EN: Switches the view to the lines of a single job.
     *        FR: Bascule la vue sur les lignes d'un seul job.
     *
     * EN: Called by MainScreen.qml when a job is selected. Only the visible projection
     *     changes: m_entries keeps everything, so clearFilter() restores the full log
     *     instantly. Setting the same filter twice is a no-op to avoid a needless reset.
     * FR: Appelée par MainScreen.qml quand un job est sélectionné. Seule la projection
     *     visible change : m_entries conserve tout, clearFilter() restaure donc
     *     immédiatement le log complet. Poser deux fois le même filtre ne fait rien,
     *     pour éviter une réinitialisation inutile.
     *
     * @param jobId EN: Job UUID to display; empty means "no filter".
     *              FR: UUID du job à afficher ; vide signifie "aucun filtre".
     */
    /*
     * EN: setFilter / clearFilter — enables/disables the filter by job.
     *
     *     When a job is selected in the sidebar (viewingJob = true),
     *     MainScreen.qml calls:
     *       logModel.setFilter(currentJobId)
     *     → The log only shows the lines of that job.
     *
     *     When the user deselects (✕ Close):
     *       logModel.clearFilter()
     *     → The log shows all lines from all jobs.
     * FR: setFilter / clearFilter : active/désactive le filtre par job.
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
    /**
     * @brief EN: Drops the job filter and shows the global log again.
     *        FR: Abandonne le filtre par job et réaffiche le log global.
     *
     * EN: No-op when no filter is active; otherwise clears m_currentFilter and the
     *     index cache under a model reset.
     * FR: Sans effet si aucun filtre n'est actif ; sinon vide m_currentFilter et le
     *     cache d'indices sous une réinitialisation de modèle.
     */
    Q_INVOKABLE void clearFilter();

    /**
     * @brief EN: Changes the memory cap and immediately trims the oldest entries.
     *        FR: Change le plafond mémoire et élague immédiatement les entrées les
     *        plus anciennes.
     *
     * EN: The value is clamped to at least 1 so the model can never become unable to
     *     store a line (which would make removeOldestEntry() loop forever). Lowering
     *     the cap below the current size drops rows one by one through
     *     removeOldestEntry(), keeping the filtered index cache consistent.
     * FR: La valeur est bornée à au moins 1 pour que le modèle ne puisse jamais devenir
     *     incapable de stocker une ligne (ce qui ferait boucler removeOldestEntry() à
     *     l'infini). Abaisser le plafond sous la taille courante supprime les lignes une
     *     à une via removeOldestEntry(), en gardant le cache d'indices filtrés cohérent.
     *
     * @param max EN: Requested maximum; values below 1 are raised to 1.
     *            FR: Maximum demandé ; les valeurs inférieures à 1 sont remontées à 1.
     */
    /*
     * EN: setMaxEntries — configures the memory limit.
     *     Default is 5000 lines. Enough for normal builds.
     *     Beyond that, the oldest ones are dropped automatically.
     * FR: setMaxEntries : configure la limite mémoire.
     * Par défaut 5000 lignes. Suffisant pour des builds normaux.
     * Au-delà, les plus anciennes sont supprimées automatiquement.
     */
    void setMaxEntries(int max);

signals:
    /**
     * @brief EN: Emitted after any change of the visible row count.
     *        FR: Émis après tout changement du nombre de lignes visibles.
     *
     * EN: Backs the `count` property; also emitted on clear, filter switch and FIFO
     *     eviction.
     * FR: Supporte la propriété `count` ; également émis lors d'un clear, d'un
     *     changement de filtre et d'une éviction FIFO.
     */
    void countChanged();

private:
    /// EN: Backing store of every entry received while under the cap; filtering never removes from here.
    /// FR: Stockage de toutes les entrées reçues tant que le plafond le permet ; le filtrage ne retire jamais rien ici.
    QList<LogEntry> m_entries;          // EN: all entries (filtered or not). / FR: Toutes les entrées (filtrées ou non)
    /// EN: Sorted indices into m_entries that match m_currentFilter; empty when no filter is active.
    /// FR: Indices triés dans m_entries correspondant à m_currentFilter ; vide si aucun filtre n'est actif.
    QList<int>      m_filteredIndices;  // EN: indices of m_entries that pass the filter. / FR: Indices de m_entries passant le filtre
    /// EN: Active job UUID, or an empty string when the whole log is displayed.
    /// FR: UUID du job filtré, ou chaîne vide quand tout le log est affiché.
    QString         m_currentFilter;    // EN: "" = no filter, otherwise the job UUID. / FR: "" = pas de filtre, sinon UUID du job
    /// EN: Maximum number of stored entries; beyond it the oldest row is evicted (FIFO).
    /// FR: Nombre maximal d'entrées stockées ; au-delà la ligne la plus ancienne est évincée (FIFO).
    int             m_maxEntries { 5000 };

    /**
     * @brief EN: Recomputes m_filteredIndices from m_entries without notifying views.
     *        FR: Recalcule m_filteredIndices à partir de m_entries sans notifier les vues.
     *
     * EN: The caller is responsible for wrapping the call in beginResetModel() /
     *     endResetModel() when the row count may change; this helper only rebuilds the
     *     cache, it never emits a signal.
     * FR: L'appelant doit encadrer l'appel par beginResetModel() / endResetModel()
     *     lorsque le nombre de lignes peut changer ; cet utilitaire ne fait que
     *     reconstruire le cache, il n'émet jamais de signal.
     */
    /*
     * EN: rebuildFilterData — recomputes m_filteredIndices without emitting a
     *     model notification. Callers handle beginResetModel().
     * FR: rebuildFilterData : recalcule m_filteredIndices sans émettre de
     * notification de modèle. Les appelants gèrent beginResetModel().
     */
    void rebuildFilterData();

    /**
     * @brief EN: Drops the oldest entry while keeping m_filteredIndices valid.
     *        FR: Supprime l'entrée la plus ancienne tout en gardant m_filteredIndices valide.
     *
     * EN: Only signals the removal when that row was visible under the current filter;
     *     every remaining filtered index is then decremented by one to follow the shift.
     * FR: Ne signale la suppression que si la ligne était visible sous le filtre courant ;
     *     chaque indice filtré restant est ensuite décrémenté d'une unité pour suivre le
     *     décalage.
     */
    // EN: Removes the oldest entry while keeping the filtered indices.
    // FR: Supprime l'entrée la plus ancienne en maintenant les indices filtrés.
    void removeOldestEntry();
};

#endif // LOGMODEL_H
