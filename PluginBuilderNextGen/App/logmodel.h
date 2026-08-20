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

/*!
 * \brief Append-only storage for build log lines.
 *
 * Never filters. Its only clever behaviour is dropping the oldest entries
 * once the cap is reached, which it does with a plain removeRows.
 */
class LogEntryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit LogEntryModel(QObject *parent = nullptr);

    struct LogEntry {
        QDateTime timestamp;
        QString   level;    //!< "INFO" | "WARN" | "ERROR" | "SUCCESS"
        QString   message;
        QString   jobId;
    };

    enum Roles {
        TimestampRole = Qt::UserRole + 1,
        LevelRole,
        MessageRole,
        JobIdRole,
        TimeStringRole  //!< "12:04:01", ready to display
    };
    Q_ENUM(Roles)

    int      rowCount(const QModelIndex &parent = {}) const override;
    QVariant data    (const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void append(const QString &jobId, const QString &level, const QString &message);
    void clearAll();
    void clearForJob(const QString &jobId);

    void setMaxEntries(int max);
    int  maxEntries() const { return m_maxEntries; }

private:
    //! Drop the oldest rows until the cap is respected.
    void trimToCap();

    QList<LogEntry> m_entries;
    int             m_maxEntries { 5000 };
};

/*!
 * \brief Filtered view of the build log, exposed to QML as `logModel`.
 */
class LogModel : public QSortFilterProxyModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

    //! Job currently filtered on, empty when showing everything.
    Q_PROPERTY(QString filterJobId READ filterJobId NOTIFY filterChanged)

public:
    explicit LogModel(QObject *parent = nullptr);

    //! rowCount() with no argument, so QML can read `count`.
    int rowCount(const QModelIndex &parent = {}) const override;

    QString filterJobId() const { return m_jobFilter; }

    // ── Feeding (called by BuildQueue, and from QML) ──────────────
    Q_INVOKABLE void appendLine(const QString &jobId,
                                const QString &level,
                                const QString &message);

    // ── Actions exposed to QML ────────────────────────────────────
    Q_INVOKABLE void clear();
    Q_INVOKABLE void clearForJob(const QString &jobId);

    /*!
     * \brief Show only \a jobId's lines. An empty id shows everything.
     */
    Q_INVOKABLE void setFilter(const QString &jobId);

    //! Show every job's lines again.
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

    //! Every visible line as plain text.
    Q_INVOKABLE QString allText() const;

    //! One visible line as plain text. Empty when  row is out of range.
    Q_INVOKABLE QString lineText(int row) const;

    //! Put allText() on the clipboard. Returns the number of lines copied.
    Q_INVOKABLE int copyAll() const;

    //! Put one line on the clipboard. Returns false when  row is invalid.
    Q_INVOKABLE bool copyLine(int row) const;

    void setMaxEntries(int max) { m_source->setMaxEntries(max); }

signals:
    void countChanged();
    void filterChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    LogEntryModel *m_source { nullptr };
    QString        m_jobFilter;
};

#endif // LOGMODEL_H
