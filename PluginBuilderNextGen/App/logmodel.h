#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QSortFilterProxyModel>

/*
 * ════════════════════════════════════════════════════════════════════
 *  LogModel — Les lignes de build, filtrables par job
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Split in two on purpose.
 *
 *      LogEntryModel is the storage: an append-only list with a cap, and
 *      nothing else. LogModel is a QSortFilterProxyModel on top of it that
 *      narrows the view to one job.
 *
 *      The previous single-class version filtered by hand, keeping a list of
 *      accepted indices, and that hand-rolled bookkeeping broke the
 *      QAbstractItemModel contract in two ways:
 *        - when the cap was reached it called beginResetModel() from *inside*
 *          a beginRemoveRows() block, which is not allowed;
 *        - it emitted beginInsertRows() for every new line, including lines
 *          the active filter excluded, so the view believed it had rows the
 *          model would not return.
 *      Both drift silently until a view asks for a row that is not there.
 *      Letting Qt do the filtering removes the whole class of problem.
 *
 *      The QML-facing API is unchanged: `logModel` is still both the model
 *      bound to the ListView and the object that receives setFilter(),
 *      clear() and appendLine().
 *
 *  FR: Scinde en deux a dessein.
 *
 *      LogEntryModel est le stockage : une liste en ajout seul avec un
 *      plafond, rien de plus. LogModel est un QSortFilterProxyModel pose
 *      dessus, qui restreint la vue a un job.
 *
 *      La version precedente, en une seule classe, filtrait a la main en
 *      maintenant une liste d indices acceptes, et cette comptabilite
 *      artisanale violait le contrat de QAbstractItemModel de deux facons :
 *        - au plafond atteint, elle appelait beginResetModel() *a l interieur*
 *          d un bloc beginRemoveRows(), ce qui est interdit ;
 *        - elle emettait beginInsertRows() pour chaque nouvelle ligne, y
 *          compris celles que le filtre actif excluait, si bien que la vue
 *          croyait a des lignes que le modele ne rendait pas.
 *      Les deux derivent en silence jusqu a ce qu une vue demande une ligne
 *      absente. Laisser Qt filtrer supprime toute cette classe de defauts.
 *
 *      L API vue du QML est inchangee : `logModel` reste a la fois le modele
 *      lie a la ListView et l objet qui recoit setFilter(), clear() et
 *      appendLine().
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @brief EN: Append-only storage for build log lines.
 *        FR: Stockage en ajout seul pour les lignes de journal de build.
 *
 * EN: Never filters. Its only clever behaviour is dropping the oldest entries
 *     once the cap is reached, which it does with a plain removeRows.
 * FR: Ne filtre jamais. Sa seule subtilité est d'abandonner les entrées les plus
 *     anciennes une fois le plafond atteint, via un simple removeRows.
 */
/**
 * @class LogEntryModel
 * @brief EN: Flat list of log lines with a hard cap on retained entries.
 *        FR: Liste plate de lignes de journal avec un plafond strict sur les entrées conservées.
 */
class LogEntryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    /**
     * @brief EN: Creates an empty log storage.
     *        FR: Crée un stockage de journal vide.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit LogEntryModel(QObject *parent = nullptr);

    /**
     * @brief EN: One captured log line and the job it belongs to.
     *        FR: Une ligne de journal capturée et le job auquel elle appartient.
     */
    struct LogEntry {
        QDateTime timestamp; ///< EN: Moment the line was appended. / FR: Moment où la ligne a été ajoutée.
        QString   level;    //!< EN: "INFO" | "WARN" | "ERROR" | "SUCCESS" / FR: "INFO" | "WARN" | "ERROR" | "SUCCESS"
        QString   message;  ///< EN: Text of the line. / FR: Texte de la ligne.
        QString   jobId;    ///< EN: UUID of the owning job. / FR: UUID du job propriétaire.
    };

    /**
     * @brief EN: Roles exposed to the log ListView delegates.
     *        FR: Rôles exposés aux délégués de la ListView de journal.
     */
    enum Roles {
        TimestampRole = Qt::UserRole + 1, ///< EN: Raw QDateTime of the line. / FR: QDateTime brute de la ligne.
        LevelRole,                        ///< EN: Severity key ("INFO", "WARN", ...). / FR: Clé de sévérité ("INFO", "WARN", ...).
        MessageRole,                      ///< EN: Text of the line. / FR: Texte de la ligne.
        JobIdRole,                        ///< EN: UUID of the owning job. / FR: UUID du job propriétaire.
        TimeStringRole  //!< EN: "12:04:01", ready to display / FR: "12:04:01", prêt à afficher
    };
    Q_ENUM(Roles)

    /// @brief EN: Number of stored lines; 0 for any valid parent index. / FR: Nombre de lignes stockées ; 0 pour tout index parent valide.
    int      rowCount(const QModelIndex &parent = {}) const override;
    /// @brief EN: Returns one role of one line, or an invalid value. / FR: Retourne un rôle d'une ligne, ou une valeur invalide.
    QVariant data    (const QModelIndex &index, int role) const override;
    /// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief EN: Appends one line, trimming the oldest entries first.
     *        FR: Ajoute une ligne, après avoir retiré les entrées les plus anciennes.
     * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
     * @param level EN: Severity key. / FR: Clé de sévérité.
     * @param message EN: Text of the line. / FR: Texte de la ligne.
     */
    void append(const QString &jobId, const QString &level, const QString &message);
    /// @brief EN: Removes every stored line. / FR: Retire toutes les lignes stockées.
    void clearAll();
    /// @brief EN: Removes every line belonging to one job. / FR: Retire toutes les lignes d'un job.
    void clearForJob(const QString &jobId);

    /// @brief EN: Changes the cap and trims immediately when it shrank. / FR: Change le plafond et élague immédiatement s'il a diminué.
    void setMaxEntries(int max);
    /// @brief EN: Returns the current cap. / FR: Retourne le plafond actuel.
    int  maxEntries() const { return m_maxEntries; }

private:
    //! EN: Drop the oldest rows until the cap is respected. / FR: Abandonne les lignes les plus anciennes jusqu'au respect du plafond.
    void trimToCap();

    QList<LogEntry> m_entries;            ///< EN: Stored lines, oldest first. / FR: Lignes stockées, les plus anciennes d'abord.
    int             m_maxEntries { 5000 }; ///< EN: Maximum number of retained lines. / FR: Nombre maximum de lignes conservées.
};

/**
 * @brief EN: Filtered view of the build log, exposed to QML as `logModel`.
 *        FR: Vue filtrée du journal de build, exposée au QML sous `logModel`.
 *
 * EN: A QSortFilterProxyModel over LogEntryModel: Qt owns the filtering, the view keeps
 *     exactly what the current job filter accepts, and no index list is maintained by hand.
 * FR: Un QSortFilterProxyModel posé sur LogEntryModel : Qt gère le filtrage, la vue ne garde
 *     que ce que le filtre de job courant accepte, et aucune liste d'indices n'est maintenue
 *     à la main.
 */
class LogModel : public QSortFilterProxyModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged) ///< EN: Number of visible lines. / FR: Nombre de lignes visibles.

    //! EN: Job currently filtered on, empty when showing everything. / FR: Job sur lequel le filtre est actif, vide quand tout est affiché.
    Q_PROPERTY(QString filterJobId READ filterJobId NOTIFY filterChanged)

public:
    /**
     * @brief EN: Creates the proxy and installs the private source model.
     *        FR: Crée le proxy et installe le modèle source privé.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit LogModel(QObject *parent = nullptr);

    //! EN: rowCount() with no argument, so QML can read `count`. / FR: rowCount() sans argument, pour que le QML puisse lire `count`.
    int rowCount(const QModelIndex &parent = {}) const override;

    /// @brief EN: Returns the job the view is filtered on, empty when unfiltered. / FR: Retourne le job sur lequel la vue est filtrée, vide si aucun filtre.
    QString filterJobId() const { return m_jobFilter; }

    // ── EN: Feeding (called by BuildQueue, and from QML) / FR: Alimentation (appelée par BuildQueue et depuis le QML) ──
    /**
     * @brief EN: Appends one line to the storage; Qt decides whether it is visible.
     *        FR: Ajoute une ligne au stockage ; Qt décide si elle est visible.
     * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
     * @param level EN: Severity key. / FR: Clé de sévérité.
     * @param message EN: Text of the line. / FR: Texte de la ligne.
     */
    Q_INVOKABLE void appendLine(const QString &jobId,
                                const QString &level,
                                const QString &message);

    // ── EN: Actions exposed to QML / FR: Actions exposées au QML ──
    /// @brief EN: Removes every visible and hidden line. / FR: Retire toutes les lignes, visibles comme masquées.
    Q_INVOKABLE void clear();
    /// @brief EN: Removes the lines of one job. / FR: Retire les lignes d'un job.
    Q_INVOKABLE void clearForJob(const QString &jobId);

    /**
     * @brief EN: Shows only the lines of @a jobId. An empty id shows everything.
     *        FR: N'affiche que les lignes de @a jobId. Un id vide affiche tout.
     * @param jobId EN: UUID to filter on, empty to clear the filter. / FR: UUID sur lequel filtrer, vide pour effacer le filtre.
     */
    Q_INVOKABLE void setFilter(const QString &jobId);

    //! EN: Shows every job's lines again. / FR: Affiche de nouveau les lignes de tous les jobs.
    Q_INVOKABLE void clearFilter();

    // ── Copying ───────────────────────────────────────────────────
    //
    // EN: Qt Quick has no clipboard API, so the copying lives here rather
    //     than in QML. Reporting a build failure means pasting the output
    //     somewhere -- an issue, a Discord thread -- and re-typing it from a
    //     screenshot is not a workflow.
    //
    //     The text follows what is on screen: the visible rows under the
    //     current filter, in order, each prefixed with its timestamp and
    //     severity so it stays readable once pasted.
    //
    // FR: Qt Quick n expose pas le presse-papier, la copie vit donc ici
    //     plutot que dans le QML. Signaler un echec de build suppose de
    //     coller la sortie quelque part -- une issue, un fil Discord -- et la
    //     retaper depuis une capture n est pas un flux de travail.
    //
    //     Le texte suit ce qui est a l ecran : les lignes visibles sous le
    //     filtre courant, dans l ordre, chacune prefixee de son horodatage et
    //     de sa severite pour rester lisible une fois collee.

    //! EN: Every visible line as plain text. / FR: Chaque ligne visible en texte brut.
    Q_INVOKABLE QString allText() const;

    //! EN: One visible line as plain text. Empty when the row is out of range. / FR: Une ligne visible en texte brut. Vide si la ligne est hors limites.
    Q_INVOKABLE QString lineText(int row) const;

    //! EN: Puts allText() on the clipboard. Returns the number of lines copied. / FR: Place allText() dans le presse-papier. Retourne le nombre de lignes copiées.
    Q_INVOKABLE int copyAll() const;

    //! EN: Puts one line on the clipboard. Returns false when the row is invalid. / FR: Place une ligne dans le presse-papier. Retourne false si la ligne est invalide.
    Q_INVOKABLE bool copyLine(int row) const;

    /// @brief EN: Forwards the cap to the storage model. / FR: Transmet le plafond au modèle de stockage.
    void setMaxEntries(int max) { m_source->setMaxEntries(max); }

signals:
    /// @brief EN: Emitted when the visible line count may have changed. / FR: Émis lorsque le nombre de lignes visibles a pu changer.
    void countChanged();
    /// @brief EN: Emitted when the job filter changes. / FR: Émis lorsque le filtre de job change.
    void filterChanged();

protected:
    /// @brief EN: Accepts a row when it belongs to the filtered job, or when there is no filter. / FR: Accepte une ligne si elle appartient au job filtré, ou s'il n'y a pas de filtre.
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    LogEntryModel *m_source { nullptr }; ///< EN: Storage model owned by this proxy. / FR: Modèle de stockage possédé par ce proxy.
    QString        m_jobFilter;          ///< EN: Active job filter, empty for none. / FR: Filtre de job actif, vide si aucun.
};

#endif // LOGMODEL_H
