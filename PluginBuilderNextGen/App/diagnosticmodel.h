#ifndef DIAGNOSTICMODEL_H
#define DIAGNOSTICMODEL_H

#include "core/exec/OutputParser.h"

#include <QAbstractListModel>
#include <QSortFilterProxyModel>

/*
 * ════════════════════════════════════════════════════════════════════
 *  DiagnosticModel — Les erreurs de compilation, extraites du bruit
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: A UAT run prints thousands of lines and a handful of them matter.
 *      `OutputParser::parseDiagnostic()` already recovers file, line, column
 *      and message from the compiler's output, but nothing was displaying
 *      them -- the useful lines stayed buried in the raw log, exactly where
 *      they are hardest to find.
 *
 *      This model collects them as they arrive, so the log panel can offer an
 *      "Errors" view that answers the only question that matters after a
 *      failed build: which file, which line.
 *
 *      Like the log, it is a proxy over a plain storage model so filtering by
 *      job is Qt's job and not a hand-rolled index list.
 *
 *  FR: Un passage d UAT imprime des milliers de lignes dont une poignee
 *      compte. `OutputParser::parseDiagnostic()` recuperait deja fichier,
 *      ligne, colonne et message depuis la sortie du compilateur, mais rien
 *      ne les affichait -- les lignes utiles restaient noyees dans le journal
 *      brut, precisement la ou elles sont le plus difficiles a retrouver.
 *
 *      Ce modele les collecte au fil de l eau, pour que le panneau de log
 *      puisse proposer une vue "Errors" qui repond a la seule question qui
 *      compte apres un build rate : quel fichier, quelle ligne.
 *
 *      Comme pour le journal, c est un proxy pose sur un modele de stockage
 *      simple : le filtrage par job est confie a Qt plutot qu a une liste
 *      d indices maintenue a la main.
 * ════════════════════════════════════════════════════════════════════
 */

/*!
 * \brief Append-only storage of parsed compiler diagnostics.
 */
class DiagnosticEntryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit DiagnosticEntryModel(QObject *parent = nullptr);

    struct Entry {
        QString jobId;
        QString file;      //!< Full path as the compiler reported it.
        QString fileName;  //!< Just the file name, for a compact display.
        int     line   { 0 };
        int     column { 0 };
        QString level;     //!< "ERROR" or "WARN"
        QString message;
    };

    enum Roles {
        JobIdRole = Qt::UserRole + 1,
        FileRole,
        FileNameRole,
        LineRole,
        ColumnRole,
        LevelRole,
        MessageRole,
        LocationRole   //!< "Auth.cpp:120" — ready to display
    };
    Q_ENUM(Roles)

    int      rowCount(const QModelIndex &parent = {}) const override;
    QVariant data    (const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void append(const QString &jobId, const pb::OutputParser::Diagnostic &diagnostic);
    void clearAll();
    void clearForJob(const QString &jobId);

    void setMaxEntries(int max);

private:
    void trimToCap();

    QList<Entry> m_entries;
    //! Far lower than the log's cap: a build with 500 distinct errors has one
    //! real problem, and keeping more helps nobody.
    int          m_maxEntries { 500 };
};

/*!
 * \brief Filtered view of the diagnostics, exposed to QML as `diagnostics`.
 */
class DiagnosticModel : public QSortFilterProxyModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

    //! Errors only, ignoring warnings. Drives the badge in the log panel.
    Q_PROPERTY(int errorCount READ errorCount NOTIFY countChanged)

public:
    explicit DiagnosticModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    int errorCount() const;

    /*!
     * \brief Parse \a message and record it when it is a diagnostic.
     * \return true when a diagnostic was recognised and stored.
     */
    bool ingest(const QString &jobId, const QString &message);

    Q_INVOKABLE void clear();
    Q_INVOKABLE void clearForJob(const QString &jobId);
    Q_INVOKABLE void setFilter(const QString &jobId);
    Q_INVOKABLE void clearFilter();

    //! Reveal the offending source file in the file manager.
    Q_INVOKABLE void revealFile(int row) const;

signals:
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    DiagnosticEntryModel *m_source { nullptr };
    QString               m_jobFilter;
};

#endif // DIAGNOSTICMODEL_H
