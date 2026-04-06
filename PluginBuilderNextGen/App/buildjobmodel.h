#ifndef BUILDJOBMODEL_H
#define BUILDJOBMODEL_H

#include <QObject>
#include <QAbstractListModel>
#include <QList>
#include "App/BuildJob.h"


/*
 * ════════════════════════════════════════════════════════════════════
 *  BuildJobModel — La liste de jobs exposée au QML
 * ════════════════════════════════════════════════════════════════════
 *
 *  Remplace entièrement le "property ListModel pluginsInfo" du QML.
 *
 *  QAbstractListModel est la classe Qt qui permet de créer un modèle
 *  de liste. Le QML peut s'y brancher exactement comme sur un ListModel :
 *
 *    // Dans MainScreenForm.ui.qml
 *    ListView {
 *        model: buildQueue.model    ← branchement sur ce modèle
 *        delegate: BuildJobCardForm {
 *            jobName:   model.name       ← accès aux rôles (voir enum Roles)
 *            jobStatus: model.status
 *        }
 *    }
 *
 *  FONCTIONNEMENT INTERNE :
 *    Qt appelle automatiquement data() pour chaque ligne × chaque rôle
 *    affiché dans la vue. Quand une donnée change, on appelle
 *    emit dataChanged(...) et Qt re-demande les nouvelles valeurs.
 *
 *  QUI L'UTILISE :
 *    - QML            → lire les données (via les rôles)
 *    - BuildQueue     → ajouter, supprimer, modifier des jobs
 *    - JobStorage     → remplir le modèle au démarrage depuis jobs.json
 * ════════════════════════════════════════════════════════════════════
 */

class BuildJobModel : public QAbstractListModel
{
    Q_OBJECT

    /*
     * count est exposé au QML pour que la sidebar puisse afficher
     * "3 jobs in queue" ou cacher la liste quand elle est vide.
     * Équivalent de pluginsInfo.count dans l'ancien code QML.
     */
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)


public:
    explicit BuildJobModel(QObject *parent = nullptr);

    /*
     * Roles : les "colonnes" du modèle.
     * Chaque rôle correspond à un champ d'un BuildJob.
     * Le QML y accède via model.name, model.status, etc.
     * (Qt fait la conversion automatiquement via roleNames())
     */
    enum Roles {
        IdRole = Qt::UserRole + 1,  // Qt::UserRole est la valeur de départ
        NameRole,           // model.name
        VersionRole,        // model.version
        PluginPathRole,     // model.pluginPath
        DistPathRole,       // model.distPath
        UeVersionsRole,     // model.ueVersions  → JS Array dans le QML
        PlatformsRole,      // model.platforms   → JS Array dans le QML
        BuildProfileRole,   // model.buildProfile
        PriorityRole,       // model.priority
        OptFABRole,         // model.optFAB
        OptZIPRole,
        OptCleanInterRole,
        OptCleanBinRole,
        OptValidationRole,
        StatusRole,         // model.status   → pilote la couleur de la card
        ProgressRole,       // model.progress → pilote la progress bar
        MessageRole,        // model.message  → texte sous la barre
        MetaRole,           // model.meta → "UE 5.3, 5.4 · Win64" construit à la volée
        UeVersionsStrRole,   // "5.3,5.4"
        PlatformsStrRole     // "Win64,Linux"
    };
    Q_ENUM(Roles)


    /*
     * Les 3 méthodes obligatoires de QAbstractListModel :
     *
     * rowCount() : retourne le nombre de jobs dans la liste.
     *              Le QML l'utilise pour savoir combien de delegates créer.
     *
     * data()     : retourne la valeur d'une cellule (index × rôle).
     *              Ex : data(index=2, role=NameRole) → "EOSAuth"
     *              Appelée automatiquement par Qt pour chaque cellule visible.
     *
     * setData()  : modifie une cellule depuis le QML.
     *              Pas beaucoup utilisé ici car on passe par BuildQueue.
     *
     * roleNames(): mappe les entiers de l'enum vers des noms QML.
     *              Ex : NameRole → "name", StatusRole → "status"
     *              C'est ce qui permet d'écrire model.name dans le QML.
     */
    int      rowCount(const QModelIndex &parent = {}) const override;
    QVariant data    (const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool     setData (const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;

    /*
     * API publique : ces méthodes sont appelées par BuildQueue.
     * Q_INVOKABLE les rend également accessibles depuis le QML si besoin.
     */
    Q_INVOKABLE void      addJob   (BuildJob *job);
    // removeJob : cherche le job par son UUID et le supprime de la liste
    Q_INVOKABLE void      removeJob(const QString &id);
    // jobById   : retrouve un job par son UUID (utile pour BuildRunner)
    Q_INVOKABLE BuildJob* jobById  (const QString &id) const;
    // jobAt     : accès par index (plus rapide que jobById pour les itérations)
    Q_INVOKABLE BuildJob* jobAt    (int index) const;
    Q_INVOKABLE void      clear    ();

    Q_INVOKABLE int rowOf(const QString &id) const;

    // Accès direct à la liste brute (pour JobStorage et BuildRunner)
    const QList<BuildJob*>& jobs() const { return m_jobs; }
    // replaceAll : utilisé par JobStorage au chargement initial
    void replaceAll(const QList<BuildJob*> &jobs);

signals:
    // Émis quand un job est ajouté ou supprimé
    // → permet à l'UI de mettre à jour les compteurs "3 jobs in queue"
    void countChanged();

private:
    // La liste interne des jobs (le vrai stockage en mémoire)
    QList<BuildJob*> m_jobs;

    /*
     * connectJob : branche les signaux d'un BuildJob sur le modèle.
     * Quand BuildRunner appelle job->setProgress(62), le signal
     * progressChanged() est émis par le job. Cette connexion
     * déclenche alors emit dataChanged() sur le modèle, ce qui
     * force le QML à relire data() pour cette ligne → la progress
     * bar se met à jour automatiquement.
     */
    void connectJob(BuildJob *job, int row);
};

#endif // BUILDJOBMODEL_H
