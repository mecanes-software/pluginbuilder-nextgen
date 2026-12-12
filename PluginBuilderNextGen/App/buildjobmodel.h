#ifndef BUILDJOBMODEL_H
#define BUILDJOBMODEL_H

/**
 * @file buildjobmodel.h
 * @brief EN: Declares BuildJobModel, the list model that exposes build jobs to QML.
 *        FR: Déclare BuildJobModel, le modèle de liste qui expose les jobs de build au QML.
 */

#include <QObject>
#include <QAbstractListModel>
#include <QList>
#include "buildjob.h"


/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: BuildJobModel — The job list exposed to QML
 *  FR: BuildJobModel — La liste de jobs exposée au QML
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Fully replaces the "property ListModel pluginsInfo" from QML.
 *  FR: Remplace entièrement le "property ListModel pluginsInfo" du QML.
 *
 *  EN: QAbstractListModel is the Qt class used to create a list model.
 *      QML can bind to it exactly like a ListModel:
 *  FR: QAbstractListModel est la classe Qt qui permet de créer un modèle
 *      de liste. Le QML peut s'y brancher exactement comme sur un ListModel :
 *
 *    // In MainScreenForm.ui.qml / Dans MainScreenForm.ui.qml
 *    ListView {
 *        model: buildQueue.model    ← binding to this model / branchement sur ce modèle
 *        delegate: BuildJobCardForm {
 *            jobName:   model.name       ← role access (see enum Roles) / accès aux rôles (voir enum Roles)
 *            jobStatus: model.status
 *        }
 *    }
 *
 *  EN: INTERNAL BEHAVIOR:
 *      Qt automatically calls data() for each row × each role
 *      displayed in the view. When a value changes, emit dataChanged(...)
 *      is called and Qt requests the new values.
 *  FR: FONCTIONNEMENT INTERNE :
 *      Qt appelle automatiquement data() pour chaque ligne × chaque rôle
 *      affiché dans la vue. Quand une donnée change, on appelle
 *      emit dataChanged(...) et Qt re-demande les nouvelles valeurs.
 *
 *  EN: WHO USES IT:
 *    - QML            → reads data (through roles)
 *    - BuildQueue     → adds, removes and edits jobs
 *    - JobStorage     → fills the model at startup from jobs.json
 *  FR: QUI L'UTILISE :
 *    - QML            → lire les données (via les rôles)
 *    - BuildQueue     → ajouter, supprimer, modifier des jobs
 *    - JobStorage     → remplir le modèle au démarrage depuis jobs.json
 * ════════════════════════════════════════════════════════════════════
 */

/**
 * @class BuildJobModel
 * @brief EN: QAbstractListModel that owns and exposes the list of BuildJob objects to QML.
 *        FR: Modèle QAbstractListModel qui possède et expose la liste des BuildJob au QML.
 *
 * EN: The model is the single source of truth for the queue UI. It maps every BuildJob field
 *     to a model role, reparents the jobs it receives (so it owns them), and forwards each
 *     BuildJob change signal as a targeted dataChanged() notification.
 * FR: Le modèle est l'unique source de vérité pour l'UI de la file. Il mappe chaque champ de
 *     BuildJob sur un rôle de modèle, reparente les jobs qu'il reçoit (il en est donc
 *     propriétaire) et transforme chaque signal de changement d'un BuildJob en une notification
 *     dataChanged() ciblée.
 *
 * EN: Ownership rule: addJob() and replaceAll() call setParent(this); removeJob() uses
 *     deleteLater(), while clear() and the old content of replaceAll() are destroyed with qDeleteAll().
 * FR: Règle de propriété : addJob() et replaceAll() appellent setParent(this) ; removeJob()
 *     utilise deleteLater(), tandis que clear() et l'ancien contenu de replaceAll() sont détruits
 *     avec qDeleteAll().
 */
class BuildJobModel : public QAbstractListModel
{
    Q_OBJECT

    /*
     * EN: count is exposed to QML so the sidebar can display
     *     "3 jobs in queue" or hide the list when it is empty.
     *     Equivalent of pluginsInfo.count in the old QML code.
     * FR: count est exposé au QML pour que la sidebar puisse afficher
     *     "3 jobs in queue" ou cacher la liste quand elle est vide.
     *     Équivalent de pluginsInfo.count dans l'ancien code QML.
     */
    /**
     * @brief EN: Number of jobs currently in the model, exposed read-only to QML.
     *        FR: Nombre de jobs actuellement dans le modèle, exposé en lecture seule au QML.
     *
     * EN: rowCount() is used directly as the getter; countChanged() is emitted after every
     *     insertion, removal and reset.
     * FR: rowCount() sert directement de getter ; countChanged() est émis après chaque
     *     insertion, retrait et réinitialisation.
     */
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)


public:
    /**
     * @brief EN: Creates an empty model containing no jobs.
     *        FR: Crée un modèle vide ne contenant aucun job.
     *
     * @param parent EN: Optional Qt parent; ownership follows the standard Qt rule. / FR: Parent Qt optionnel ; la propriété suit la règle Qt standard.
     */
    explicit BuildJobModel(QObject *parent = nullptr);

    /*
     * EN: Roles: the "columns" of the model.
     *     Each role maps to a BuildJob field.
     *     QML accesses them via model.name, model.status, etc.
     *     (Qt performs the conversion automatically through roleNames())
     * FR: Roles : les "colonnes" du modèle.
     *     Chaque rôle correspond à un champ d'un BuildJob.
     *     Le QML y accède via model.name, model.status, etc.
     *     (Qt fait la conversion automatiquement via roleNames())
     */
    /**
     * @brief EN: Model roles used by QML delegates to read each BuildJob field.
     *        FR: Rôles de modèle utilisés par les délégués QML pour lire chaque champ d'un BuildJob.
     *
     * EN: Values start at Qt::UserRole + 1 so they cannot collide with Qt's built-in roles.
     *     roleNames() maps each enumerator to the lowercase name used in QML (model.name, ...).
     * FR: Les valeurs commencent à Qt::UserRole + 1 pour ne pas entrer en collision avec les
     *     rôles intégrés de Qt. roleNames() associe chaque énumérateur au nom en minuscules
     *     utilisé dans le QML (model.name, etc.).
     */
    enum Roles {
        IdRole = Qt::UserRole + 1,  ///< EN: Job UUID, exposed as jobId. / FR: UUID du job, exposé sous jobId ; Qt::UserRole est la valeur de départ.
        NameRole,           ///< EN: Job name, exposed as name (model.name). / FR: Nom du job, exposé sous name (model.name).
        VersionRole,        ///< EN: Plugin version, exposed as version (model.version). / FR: Version du plugin, exposée sous version (model.version).
        PluginPathRole,     ///< EN: .uplugin path, exposed as pluginPath (model.pluginPath). / FR: Chemin du .uplugin, exposé sous pluginPath (model.pluginPath).
        DistPathRole,       ///< EN: Output path, exposed as distPath (model.distPath). / FR: Chemin de sortie, exposé sous distPath (model.distPath).
        UeVersionsRole,     ///< EN: UE version list as a QStringList (JS array in QML), model.ueVersions. / FR: Liste des versions UE en QStringList (JS Array dans le QML), model.ueVersions.
        PlatformsRole,      ///< EN: Platform list as a QStringList (JS array in QML), model.platforms. / FR: Liste des plateformes en QStringList (JS Array dans le QML), model.platforms.
        BuildProfileRole,   ///< EN: Build profile, exposed as buildProfile (model.buildProfile). / FR: Profil de build, exposé sous buildProfile (model.buildProfile).
        PriorityRole,       ///< EN: Queue priority, exposed as priority (model.priority). / FR: Priorité dans la file, exposée sous priority (model.priority).
        OptFABRole,         ///< EN: FAB preset flag, exposed as optFAB (model.optFAB). / FR: Indicateur du preset FAB, exposé sous optFAB (model.optFAB).
        OptZIPRole,         ///< EN: ZIP packaging flag, exposed as optZIP. / FR: Indicateur de packaging ZIP, exposé sous optZIP.
        OptCleanInterRole,  ///< EN: Intermediate cleanup flag, exposed as optCleanInter. / FR: Indicateur de nettoyage d'Intermediate, exposé sous optCleanInter.
        OptCleanBinRole,    ///< EN: Binaries cleanup flag, exposed as optCleanBin. / FR: Indicateur de nettoyage de Binaries, exposé sous optCleanBin.
        OptValidationRole,  ///< EN: Validation flag, exposed as optValidation. / FR: Indicateur de validation, exposé sous optValidation.
        StatusRole,         ///< EN: Lifecycle status, exposed as status; drives the card color. / FR: État du cycle de vie, exposé sous status (model.status) ; pilote la couleur de la card.
        ProgressRole,       ///< EN: Completion percentage, exposed as progress; drives the progress bar. / FR: Pourcentage d'avancement, exposé sous progress (model.progress) ; pilote la progress bar.
        MessageRole,        ///< EN: Status message, exposed as message; text under the bar. / FR: Message de statut, exposé sous message ; texte sous la barre.
        MetaRole,           ///< EN: Computed summary "UE 5.3, 5.4 · Win64" built on the fly, exposed as meta. / FR: Résumé calculé "UE 5.3, 5.4 · Win64" construit à la volée, exposé sous meta.
        UeVersionsStrRole,   ///< EN: Comma-joined UE versions ("5.3,5.4"), exposed as ueVersionsStr. / FR: Versions UE jointes par des virgules ("5.3,5.4"), exposées sous ueVersionsStr.
        PlatformsStrRole     ///< EN: Comma-joined platforms ("Win64,Linux"), exposed as platformsStr. / FR: Plateformes jointes par des virgules ("Win64,Linux"), exposées sous platformsStr.
    };
    Q_ENUM(Roles)


    /*
     * EN: The 3 mandatory QAbstractListModel methods:
     *
     * rowCount(): returns the number of jobs in the list.
     *             QML uses it to know how many delegates to create.
     *
     * data()    : returns the value of a cell (index × role).
     *             Example: data(index=2, role=NameRole) → "EOSAuth"
     *             Called automatically by Qt for each visible cell.
     *
     * setData() : modifies a cell from QML.
     *             Barely used here because BuildQueue handles edits.
     *
     * roleNames(): maps the enum integers to QML names.
     *              Example: NameRole → "name", StatusRole → "status"
     *              This is what allows model.name in QML.
     * FR: Les 3 méthodes obligatoires de QAbstractListModel :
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
    /**
     * @brief EN: Returns the number of jobs currently stored in the model.
     *        FR: Retourne le nombre de jobs actuellement stockés dans le modèle.
     *
     * EN: A valid parent index would designate a child of a list item; this is a flat list,
     *     so 0 is returned in that case.
     * FR: Un index parent valide désignerait un enfant d'un élément de liste ; cette liste est
     *     plate, donc 0 est retourné dans ce cas.
     *
     * @param parent EN: Parent index, expected to be invalid for the root list. / FR: Index parent, censé être invalide pour la liste racine.
     * @return EN: The number of jobs. / FR: Le nombre de jobs.
     */
    int      rowCount(const QModelIndex &parent = {}) const override;
    /**
     * @brief EN: Returns the value of one role for the job stored at the given row.
     *        FR: Retourne la valeur d'un rôle pour le job stocké à la ligne donnée.
     *
     * EN: Qt calls this for every visible cell. Out-of-range indexes and unknown roles return
     *     an invalid QVariant. UeVersionsRole/PlatformsRole return QStringList values, which QML
     *     exposes as JS arrays; MetaRole is computed on the fly from both lists.
     * FR: Qt appelle cette méthode pour chaque cellule visible. Les index hors limites et les
     *     rôles inconnus retournent un QVariant invalide. UeVersionsRole/PlatformsRole retournent
     *     des QStringList, que le QML expose comme tableaux JS ; MetaRole est calculé à la volée
     *     à partir des deux listes.
     *
     * @param index EN: Row of the job. / FR: Ligne du job.
     * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
     * @return EN: The requested value, or an invalid QVariant. / FR: La valeur demandée, ou un QVariant invalide.
     */
    QVariant data    (const QModelIndex &index, int role = Qt::DisplayRole) const override;
    /**
     * @brief EN: Writes a value from QML into a job, limited to the runtime roles.
     *        FR: Écrit une valeur venant du QML dans un job, limité aux rôles d'exécution.
     *
     * EN: Only StatusRole, ProgressRole and MessageRole are writable; other roles return false.
     *     The BuildJob setter emits its change signal, which is already wired to dataChanged(),
     *     so no explicit notification is needed here.
     * FR: Seuls StatusRole, ProgressRole et MessageRole sont inscriptibles ; les autres rôles
     *     retournent false. Le setter du BuildJob émet son signal de changement, déjà relié à
     *     dataChanged(), donc aucune notification explicite n'est nécessaire ici.
     *
     * @param index EN: Row of the job. / FR: Ligne du job.
     * @param value EN: New value. / FR: Nouvelle valeur.
     * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
     * @return EN: true if the value was applied, false otherwise. / FR: true si la valeur a été appliquée, sinon false.
     */
    bool     setData (const QModelIndex &index, const QVariant &value, int role) override;
    /**
     * @brief EN: Maps the Roles enum values to the names used by QML delegates.
     *        FR: Associe les valeurs de l'enum Roles aux noms utilisés par les délégués QML.
     *
     * EN: This mapping is what allows model.name, model.status, model.meta, etc. in QML.
     * FR: C'est ce mappage qui permet d'écrire model.name, model.status, model.meta, etc. en QML.
     *
     * @return EN: A hash of role id to QML role name. / FR: Un hash associant l'id de rôle au nom de rôle QML.
     */
    QHash<int, QByteArray> roleNames() const override;

    /*
     * EN: Public API: these methods are called by BuildQueue.
     *     Q_INVOKABLE also makes them accessible from QML if needed.
     * FR: API publique : ces méthodes sont appelées par BuildQueue.
     *     Q_INVOKABLE les rend également accessibles depuis le QML si besoin.
     */
    /**
     * @brief EN: Appends a job to the model, takes ownership of it and starts forwarding its signals.
     *        FR: Ajoute un job en fin de modèle, en prend possession et commence à relayer ses signaux.
     *
     * EN: setParent(this) transfers ownership to the model, beginInsertRows()/endInsertRows()
     *     keep QML views consistent, and countChanged() updates the sidebar counter.
     * FR: setParent(this) transfère la propriété au modèle, beginInsertRows()/endInsertRows()
     *     maintiennent les vues QML cohérentes, et countChanged() met à jour le compteur de la sidebar.
     *
     * @param job EN: Job to append; a null pointer is ignored. / FR: Job à ajouter ; un pointeur nul est ignoré.
     */
    Q_INVOKABLE void      addJob   (BuildJob *job);
    // EN: removeJob: finds the job by UUID and removes it from the list.
    // FR: removeJob : cherche le job par son UUID et le supprime de la liste
    /**
     * @brief EN: Finds a job by UUID and removes it from the model.
     *        FR: Retrouve un job par son UUID et le retire du modèle.
     *
     * EN: The job is destroyed with deleteLater() so pending signal deliveries remain safe.
     *     If no job matches, the model is left unchanged.
     * FR: Le job est détruit avec deleteLater() afin que les livraisons de signaux en attente
     *     restent sûres. Si aucun job ne correspond, le modèle reste inchangé.
     *
     * @param id EN: UUID of the job to remove. / FR: UUID du job à retirer.
     */
    Q_INVOKABLE void      removeJob(const QString &id);
    // EN: jobById: finds a job by its UUID (useful for BuildRunner).
    // FR: jobById   : retrouve un job par son UUID (utile pour BuildRunner)
    /**
     * @brief EN: Returns the job with the given UUID, or nullptr if it is absent.
     *        FR: Retourne le job ayant l'UUID donné, ou nullptr s'il est absent.
     *
     * @param id EN: UUID to look up. / FR: UUID à rechercher.
     * @return EN: A borrowed pointer owned by the model, or nullptr. / FR: Un pointeur emprunté possédé par le modèle, ou nullptr.
     */
    Q_INVOKABLE BuildJob* jobById  (const QString &id) const;
    // EN: jobAt: access by index (faster than jobById for iterations).
    // FR: jobAt     : accès par index (plus rapide que jobById pour les itérations)
    /**
     * @brief EN: Returns the job at a zero-based row, or nullptr if the row is out of range.
     *        FR: Retourne le job à une ligne indexée à partir de zéro, ou nullptr si la ligne est hors limites.
     *
     * @param index EN: Zero-based row. / FR: Ligne indexée à partir de zéro.
     * @return EN: A borrowed pointer owned by the model, or nullptr. / FR: Un pointeur emprunté possédé par le modèle, ou nullptr.
     */
    Q_INVOKABLE BuildJob* jobAt    (int index) const;
    /**
     * @brief EN: Removes and destroys every job in the model.
     *        FR: Retire et détruit tous les jobs du modèle.
     *
     * EN: A full model reset is used; countChanged() is emitted once afterwards.
     * FR: Une réinitialisation complète du modèle est utilisée ; countChanged() est émis une fois ensuite.
     */
    Q_INVOKABLE void      clear    ();

    /**
     * @brief EN: Returns the row of the job with the given UUID, or -1 when it is absent.
     *        FR: Retourne la ligne du job ayant l'UUID donné, ou -1 lorsqu'il est absent.
     *
     * @param id EN: UUID to look up. / FR: UUID à rechercher.
     * @return EN: Zero-based row, or -1. / FR: Ligne indexée à partir de zéro, ou -1.
     */
    Q_INVOKABLE int rowOf(const QString &id) const;

    // EN: Direct access to the raw list (for JobStorage and BuildRunner).
    // FR: Accès direct à la liste brute (pour JobStorage et BuildRunner)
    /**
     * @brief EN: Returns the raw internal job list for storage and runner code.
     *        FR: Retourne la liste interne brute des jobs pour le stockage et le runner.
     *
     * EN: The reference is borrowed and stays valid only while the model is alive and unmodified.
     * FR: La référence est empruntée et ne reste valide que tant que le modèle est vivant et non modifié.
     *
     * @return EN: A const reference to the internal list. / FR: Une référence constante vers la liste interne.
     */
    const QList<BuildJob*>& jobs() const { return m_jobs; }
    // EN: replaceAll: used by JobStorage during the initial load.
    // FR: replaceAll : utilisé par JobStorage au chargement initial
    /**
     * @brief EN: Replaces the whole content of the model with a new list of jobs.
     *        FR: Remplace tout le contenu du modèle par une nouvelle liste de jobs.
     *
     * EN: Existing jobs are deleted, ownership of the new ones is transferred to the model
     *     (setParent(this)), their signals are connected, and null entries are discarded.
     * FR: Les jobs existants sont détruits, la propriété des nouveaux est transférée au modèle
     *     (setParent(this)), leurs signaux sont connectés et les entrées nulles sont écartées.
     *
     * @param jobs EN: Jobs to adopt; the model becomes their owner. / FR: Jobs à adopter ; le modèle en devient propriétaire.
     */
    void replaceAll(const QList<BuildJob*> &jobs);

signals:
    // EN: Emitted when a job is added or removed.
    // EN: → lets the UI update the "3 jobs in queue" counters.
    // FR: Émis quand un job est ajouté ou supprimé
    // FR: → permet à l'UI de mettre à jour les compteurs "3 jobs in queue"
    /**
     * @brief EN: Emitted after a job is inserted or removed, or after a full model reset.
     *        FR: Émis après l'insertion ou le retrait d'un job, ou après une réinitialisation complète du modèle.
     *
     * EN: Backs the count Q_PROPERTY and lets the sidebar update its "N jobs in queue" label.
     * FR: Alimente la propriété count et permet à la sidebar de mettre à jour son libellé "N jobs in queue".
     */
    void countChanged();

private:
    // EN: The internal job list (the real in-memory storage).
    // FR: La liste interne des jobs (le vrai stockage en mémoire)
    QList<BuildJob*> m_jobs; ///< EN: Internal storage of job pointers; the model owns every non-null entry. / FR: Stockage interne des pointeurs de jobs ; le modèle possède chaque entrée non nulle.

    /*
     * EN: connectJob: wires a BuildJob's signals to the model.
     *     When BuildRunner calls job->setProgress(62), progressChanged()
     *     is emitted by the job. This connection then emits dataChanged()
     *     on the model, forcing QML to re-read data() for that row
     *     → the progress bar updates automatically.
     * FR: connectJob : branche les signaux d'un BuildJob sur le modèle.
     *     Quand BuildRunner appelle job->setProgress(62), le signal
     *     progressChanged() est émis par le job. Cette connexion
     *     déclenche alors emit dataChanged() sur le modèle, ce qui
     *     force le QML à relire data() pour cette ligne → la progress
     *     bar se met à jour automatiquement.
     */
    /**
     * @brief EN: Connects every BuildJob change signal to a targeted dataChanged() emission.
     *        FR: Connecte chaque signal de changement d'un BuildJob à une émission dataChanged() ciblée.
     *
     * EN: Called once per job when the model adopts it. The row is recomputed on every
     *     notification because insertions or removals may have shifted it.
     * FR: Appelée une fois par job lorsque le modèle l'adopte. La ligne est recalculée à chaque
     *     notification, car des insertions ou retraits ont pu la décaler.
     *
     * @param job EN: Job whose signals must be forwarded; must be non-null and already in m_jobs. / FR: Job dont les signaux doivent être relayés ; doit être non nul et déjà présent dans m_jobs.
     */
    void connectJob(BuildJob *job);
};

#endif // BUILDJOBMODEL_H
