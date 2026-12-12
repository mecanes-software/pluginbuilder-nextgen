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

/**
 * @brief EN: Append-only storage of parsed compiler diagnostics.
 *        FR: Stockage en ajout seul des diagnostics compilateur analysés.
 */
/**
 * @class DiagnosticEntryModel
 * @brief EN: Flat capped list of diagnostics, with no filtering of its own.
 *        FR: Liste plate plafonnée de diagnostics, sans filtrage propre.
 */
class DiagnosticEntryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    /**
     * @brief EN: Creates an empty diagnostic storage.
     *        FR: Crée un stockage de diagnostics vide.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit DiagnosticEntryModel(QObject *parent = nullptr);

    /**
     * @brief EN: One compiler diagnostic attached to the job that produced it.
     *        FR: Un diagnostic compilateur rattaché au job qui l'a produit.
     */
    struct Entry {
        QString jobId;     ///< EN: UUID of the owning job. / FR: UUID du job propriétaire.
        QString file;      //!< EN: Full path as the compiler reported it. / FR: chemin complet tel que rapporté par le compilateur.
        QString fileName;  //!< EN: Just the file name, for a compact display. / FR: nom de fichier seul, pour un affichage compact.
        int     line   { 0 }; ///< EN: Reported line, 0 when unknown. / FR: Ligne rapportée, 0 si inconnue.
        int     column { 0 }; ///< EN: Reported column, 0 when unknown. / FR: Colonne rapportée, 0 si inconnue.
        QString level;     //!< EN: "ERROR" or "WARN" / FR: "ERROR" ou "WARN"
        QString message;   ///< EN: Compiler message. / FR: Message du compilateur.
    };

    /**
     * @brief EN: Roles exposed to the "Errors" panel delegate.
     *        FR: Rôles exposés au délégué du panneau "Errors".
     */
    enum Roles {
        JobIdRole = Qt::UserRole + 1, ///< EN: UUID of the owning job. / FR: UUID du job propriétaire.
        FileRole,                     ///< EN: Full source path. / FR: Chemin complet de la source.
        FileNameRole,                 ///< EN: Source file name only. / FR: Nom de fichier source seul.
        LineRole,                     ///< EN: Line number. / FR: Numéro de ligne.
        ColumnRole,                   ///< EN: Column number. / FR: Numéro de colonne.
        LevelRole,                    ///< EN: "ERROR" or "WARN". / FR: "ERROR" ou "WARN".
        MessageRole,                  ///< EN: Compiler message. / FR: Message du compilateur.
        LocationRole   //!< EN: "Auth.cpp:120" -- ready to display / FR: "Auth.cpp:120" — prêt à afficher
    };
    Q_ENUM(Roles)

    /// @brief EN: Number of stored diagnostics; 0 for any valid parent index. / FR: Nombre de diagnostics stockés ; 0 pour tout index parent valide.
    int      rowCount(const QModelIndex &parent = {}) const override;
    /// @brief EN: Returns one role of one diagnostic. / FR: Retourne un rôle d'un diagnostic.
    QVariant data    (const QModelIndex &index, int role) const override;
    /// @brief EN: Maps the role enum to the names used by QML. / FR: Associe l'enum des rôles aux noms utilisés par le QML.
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief EN: Appends a parsed diagnostic, trimming the oldest entries first.
     *        FR: Ajoute un diagnostic analysé, après avoir retiré les entrées les plus anciennes.
     * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
     * @param diagnostic EN: Parsed diagnostic to store. / FR: Diagnostic analysé à stocker.
     */
    void append(const QString &jobId, const pb::OutputParser::Diagnostic &diagnostic);
    /// @brief EN: Removes every stored diagnostic. / FR: Retire tous les diagnostics stockés.
    void clearAll();
    /// @brief EN: Removes every diagnostic of one job. / FR: Retire tous les diagnostics d'un job.
    void clearForJob(const QString &jobId);

    /// @brief EN: Changes the cap; a smaller cap trims immediately. / FR: Change le plafond ; un plafond plus petit élague immédiatement.
    void setMaxEntries(int max);

private:
    /// @brief EN: Drops the oldest rows until one more fits under the cap. / FR: Abandonne les lignes les plus anciennes jusqu'à ce qu'une de plus tienne sous le plafond.
    void trimToCap();

    QList<Entry> m_entries;              ///< EN: Stored diagnostics, oldest first. / FR: Diagnostics stockés, les plus anciens d'abord.
    //! EN: Far lower than the log's cap: a build with 500 distinct errors has one
    //!     real problem, and keeping more helps nobody.
    //! FR: Bien plus bas que le plafond du journal : un build avec 500 erreurs distinctes
    //!     a un seul vrai problème, et en garder plus n'aide personne.
    int          m_maxEntries { 500 };   ///< EN: Maximum number of retained diagnostics. / FR: Nombre maximum de diagnostics conservés.
};

/**
 * @brief EN: Filtered view of the diagnostics, exposed to QML as `diagnostics`.
 *        FR: Vue filtrée des diagnostics, exposée au QML sous `diagnostics`.
 */
/**
 * @class DiagnosticModel
 * @brief EN: Job-filterable proxy over DiagnosticEntryModel, with a live error badge.
 *        FR: Proxy filtrable par job sur DiagnosticEntryModel, avec un badge d'erreurs en direct.
 */
class DiagnosticModel : public QSortFilterProxyModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged) ///< EN: Number of visible diagnostics. / FR: Nombre de diagnostics visibles.

    //! EN: Errors only, ignoring warnings. Drives the badge in the log panel. / FR: Erreurs seules, sans les avertissements. Pilote le badge du panneau de journal.
    Q_PROPERTY(int errorCount READ errorCount NOTIFY countChanged)

public:
    /**
     * @brief EN: Creates the proxy and installs its private source model.
     *        FR: Crée le proxy et installe son modèle source privé.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit DiagnosticModel(QObject *parent = nullptr);

    /// @brief EN: Number of rows accepted by the current filter. / FR: Nombre de lignes acceptées par le filtre courant.
    int rowCount(const QModelIndex &parent = {}) const override;
    /// @brief EN: Counts the visible rows whose level is "ERROR". / FR: Compte les lignes visibles dont le niveau est "ERROR".
    int errorCount() const;

    /**
     * @brief EN: Parses a message and records it when it is a diagnostic.
     *        FR: Analyse un message et l'enregistre lorsqu'il s'agit d'un diagnostic.
     *
     * @param jobId EN: UUID of the owning job. / FR: UUID du job propriétaire.
     * @param message EN: Raw log line to try to parse. / FR: Ligne de journal brute à analyser.
     * @return EN: true when a diagnostic was recognised and stored. / FR: true lorsqu'un diagnostic a été reconnu et stocké.
     */
    bool ingest(const QString &jobId, const QString &message);

    /// @brief EN: Removes every diagnostic, visible or not. / FR: Retire tous les diagnostics, visibles ou non.
    Q_INVOKABLE void clear();
    /// @brief EN: Removes the diagnostics of one job. / FR: Retire les diagnostics d'un job.
    Q_INVOKABLE void clearForJob(const QString &jobId);
    /// @brief EN: Narrows the view to one job; empty shows everything. / FR: Restreint la vue à un job ; vide affiche tout.
    Q_INVOKABLE void setFilter(const QString &jobId);
    /// @brief EN: Clears the job filter. / FR: Efface le filtre de job.
    Q_INVOKABLE void clearFilter();

    //! EN: Reveal the offending source file in the file manager. / FR: Révèle le fichier source fautif dans le gestionnaire de fichiers.
    Q_INVOKABLE void revealFile(int row) const;

signals:
    /// @brief EN: Emitted when the visible count or the error count may have changed. / FR: Émis lorsque le nombre visible ou le nombre d'erreurs a pu changer.
    void countChanged();

protected:
    /// @brief EN: Accepts a row when it belongs to the filtered job, or when there is no filter. / FR: Accepte une ligne si elle appartient au job filtré, ou s'il n'y a pas de filtre.
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    DiagnosticEntryModel *m_source { nullptr }; ///< EN: Storage model owned by this proxy. / FR: Modèle de stockage possédé par ce proxy.
    QString               m_jobFilter;          ///< EN: Active job filter, empty for none. / FR: Filtre de job actif, vide si aucun.
};

#endif // DIAGNOSTICMODEL_H
