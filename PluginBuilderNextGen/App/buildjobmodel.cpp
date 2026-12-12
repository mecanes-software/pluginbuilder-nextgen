#include "buildjobmodel.h"

#include <utility>

/**
 * @brief EN: Creates an empty list model.
 *        FR: Crée un modèle de liste vide.
 * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
 */
BuildJobModel::BuildJobModel(QObject *parent)
    : QAbstractListModel{parent}
{}

// ── EN: rowCount — number of jobs in the list ─────────────────────────────────
// ── FR: rowCount : nombre de jobs dans la liste ───────────────────────────────
/**
 * @brief EN: Returns the number of jobs currently stored in the model.
 *        FR: Retourne le nombre de jobs actuellement stockés dans le modèle.
 *
 * EN: A list model has no child indexes, so any valid parent index yields 0.
 * FR: Un modèle de liste n'a pas d'index enfants ; tout index parent valide renvoie donc 0.
 *
 * @param parent EN: Parent index, expected to be invalid. / FR: Index parent, censé être invalide.
 * @return EN: The number of stored jobs. / FR: Le nombre de jobs stockés.
 */
int BuildJobModel::rowCount(const QModelIndex &parent) const
{
    // EN: Only the root list is valid for a flat model.
    // FR: Seule la liste racine est valide pour un modèle plat.
    if (parent.isValid()) return 0;
    return m_jobs.size();
}

// ── EN: data — Qt calls this method for each visible cell ─────────────────────
// ── FR: data : Qt appelle cette méthode pour chaque cellule visible ───────────
// EN: index.row() = job number, role = which field is requested.
// FR: index.row() = numéro du job, role = quel champ on veut
/**
 * @brief EN: Returns the value of a given role for the job stored at the given row.
 *        FR: Retourne la valeur d'un rôle donné pour le job stocké à la ligne donnée.
 *
 * EN: Qt calls this for every visible cell and every role bound in QML. Most cases are a
 *     direct getter call; MetaRole is composed on the fly and the two "*Str" roles join the
 *     lists so they can be displayed as plain text.
 * FR: Qt appelle cette méthode pour chaque cellule visible et chaque rôle lié dans le QML. La
 *     plupart des cas sont un appel direct au getter ; MetaRole est composé à la volée et les
 *     deux rôles "*Str" joignent les listes pour un affichage en texte brut.
 *
 * @param index EN: Index whose row identifies the job. / FR: Index dont la ligne identifie le job.
 * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
 * @return EN: The requested value, or an invalid QVariant for bad indexes/roles. / FR: La valeur demandée, ou un QVariant invalide pour un index/rôle incorrect.
 */
QVariant BuildJobModel::data(const QModelIndex &index, int role) const
{
    // EN: Defensive bounds check: Qt or a stale QML view may ask for a removed row.
    // FR: Vérification défensive des limites : Qt ou une vue QML obsolète peut demander une ligne supprimée.
    if (!index.isValid() || index.row() >= m_jobs.size()) return {};

    // EN: Borrowed pointer; the model owns the job, so the pointer stays valid during this call.
    // FR: Pointeur emprunté ; le modèle possède le job, donc le pointeur reste valide pendant cet appel.
    const BuildJob *job = m_jobs.at(index.row());

    // EN: Each role maps directly to the corresponding getter of the BuildJob.
    // FR: Chaque rôle correspond directement au getter correspondant du BuildJob.
    switch (role) {
    case IdRole:           return job->id();
    case NameRole:         return job->name();
    case VersionRole:      return job->version();
    case PluginPathRole:   return job->pluginPath();
    case DistPathRole:     return job->distPath();
    case UeVersionsRole:   return job->ueVersions();
    case PlatformsRole:    return job->platforms();
    case BuildProfileRole: return job->buildProfile();
    case PriorityRole:     return job->priority();
    case OptFABRole:       return job->optFAB();
    case OptZIPRole:       return job->optZIP();
    case OptCleanInterRole:return job->optCleanInter();
    case OptCleanBinRole:  return job->optCleanBin();
    case OptValidationRole:return job->optValidation();
    case StatusRole:       return job->status();
    case ProgressRole:     return job->progress();
    case MessageRole:      return job->message();
    // EN: String variants are pre-joined for QML text bindings that cannot render arrays.
    // FR: Les variantes chaînes sont pré-jointes pour les bindings texte QML qui ne savent pas afficher un tableau.
    case UeVersionsStrRole: return job->ueVersions().join(",");
    case PlatformsStrRole:  return job->platforms().join(",");
    case MetaRole: {
        // EN: Human-readable summary built on the fly for the job card.
        // FR: Construit "UE 5.3, 5.4 · Win64, Linux" à la volée pour la card
        return "UE " + job->ueVersions().join(", ")
               + " · " + job->platforms().join(", ");
    }
    default: return {};
    }
}

// ── EN: setData — modification from QML (rarely used, BuildQueue handles it) ──
// ── FR: setData : modification depuis le QML (peu utilisé, BuildQueue s'en charge) ─
/**
 * @brief EN: Writes a value coming from QML into the job at the given row.
 *        FR: Écrit une valeur venant du QML dans le job situé à la ligne donnée.
 *
 * EN: Only StatusRole, ProgressRole and MessageRole are supported because those are the only
 *     fields BuildRunner updates live. Any other role is rejected and returns false.
 * FR: Seuls StatusRole, ProgressRole et MessageRole sont pris en charge, car ce sont les seuls
 *     champs mis à jour en direct par BuildRunner. Tout autre rôle est rejeté et retourne false.
 *
 * @param index EN: Index whose row identifies the job. / FR: Index dont la ligne identifie le job.
 * @param value EN: New value, converted to the type expected by the setter. / FR: Nouvelle valeur, convertie vers le type attendu par le setter.
 * @param role EN: Role constant from Roles. / FR: Constante de rôle issue de Roles.
 * @return EN: true if the write was accepted, false for bad indexes or unsupported roles. / FR: true si l'écriture a été acceptée, false pour un index incorrect ou un rôle non pris en charge.
 */
bool BuildJobModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    // EN: Reject invalid or stale indexes before touching the job.
    // FR: On rejette les index invalides ou obsolètes avant de toucher au job.
    if (!index.isValid() || index.row() >= m_jobs.size()) return false;

    // EN: Borrowed pointer; the model owns the job.
    // FR: Pointeur emprunté ; le modèle possède le job.
    BuildJob *job = m_jobs.at(index.row());

    // EN: Configuration roles (name, paths, targets...) are edited through BuildQueue, not QML writes.
    // FR: Les rôles de configuration (nom, chemins, cibles...) sont édités via BuildQueue, pas par des écritures QML.
    switch (role) {
    case StatusRole:   job->setStatus  (value.toString()); break;
    case ProgressRole: job->setProgress(value.toInt());    break;
    case MessageRole:  job->setMessage (value.toString()); break;
    default: return false;
    }

    // EN: The write is accepted; the job signal will trigger the matching dataChanged().
    // FR: Le setter du BuildJob émet son signal, déjà connecté à dataChanged().
    return true;
}

// ── EN: roleNames — maps the enum integers to QML names ───────────────────────
// ── FR: roleNames : mappe les entiers de l'enum vers les noms QML ─────────────
// EN: Thanks to this method, model.name works in QML.
// FR: Grâce à cette méthode, model.name fonctionne dans le QML
/**
 * @brief EN: Maps every Roles enumerator to the name exposed to QML delegates.
 *        FR: Associe chaque énumérateur de Roles au nom exposé aux délégués QML.
 *
 * EN: The returned hash is the contract used by QML: changing a name here breaks every QML
 *     binding that uses it. All roles are returned on each call, as required by Qt.
 * FR: Le hash retourné constitue le contrat utilisé par le QML : changer un nom ici casse tous
 *     les bindings QML qui l'utilisent. Tous les rôles sont retournés à chaque appel, comme Qt l'exige.
 *
 * @return EN: A hash of role id to QML role name. / FR: Un hash associant l'id de rôle au nom de rôle QML.
 */
QHash<int, QByteArray> BuildJobModel::roleNames() const
{
    // EN: Keep these names in sync with the model.xxx expressions in the QML forms.
    // FR: Garder ces noms synchronisés avec les expressions model.xxx des formulaires QML.
    return {
        { IdRole,           "jobId"        },
        { NameRole,         "name"         },
        { VersionRole,      "version"      },
        { PluginPathRole,   "pluginPath"   },
        { DistPathRole,     "distPath"     },
        { UeVersionsRole,   "ueVersions"   },
        { PlatformsRole,    "platforms"    },
        { BuildProfileRole, "buildProfile" },
        { PriorityRole,     "priority"     },
        { OptFABRole,       "optFAB"       },
        { OptZIPRole,       "optZIP"       },
        { OptCleanInterRole,"optCleanInter"},
        { OptCleanBinRole,  "optCleanBin"  },
        { OptValidationRole,"optValidation"},
        { StatusRole,       "status"       },
        { ProgressRole,     "progress"     },
        { MessageRole,      "message"      },
        { MetaRole,         "meta"         },
        { UeVersionsStrRole, "ueVersionsStr" },
        { PlatformsStrRole,  "platformsStr"  },
    };
}

// ── EN: addJob — appends a job to the end of the list ─────────────────────────
// ── FR: addJob : ajoute un job en fin de liste ────────────────────────────────
/**
 * @brief EN: Appends a job to the model, takes ownership of it and wires its signals.
 *        FR: Ajoute un job en fin de modèle, en prend possession et connecte ses signaux.
 *
 * EN: setParent(this) makes the model the Qt owner. beginInsertRows()/endInsertRows() bracket
 *     the mutation so attached QML views update incrementally, then countChanged() refreshes
 *     the sidebar counter.
 * FR: setParent(this) fait du modèle le propriétaire Qt. beginInsertRows()/endInsertRows()
 *     encadrent la mutation pour que les vues QML attachées se mettent à jour de façon
 *     incrémentale, puis countChanged() rafraîchit le compteur de la sidebar.
 *
 * @param job EN: Job to append; a null pointer is ignored. / FR: Job à ajouter ; un pointeur nul est ignoré.
 */
void BuildJobModel::addJob(BuildJob *job)
{
    // EN: Never store a null job: every later data()/connectJob() call assumes a valid pointer.
    // FR: On ne stocke jamais un job nul : tous les appels ultérieurs à data()/connectJob() supposent un pointeur valide.
    if (!job) return;
    // EN: Ownership transfer: the model now destroys the job with its other children.
    // FR: Transfert de propriété : le modèle détruit désormais le job avec ses autres enfants.
    job->setParent(this);
    const int row = m_jobs.size();
    beginInsertRows({}, row, row);
    m_jobs.append(job);
    connectJob(job);
    endInsertRows();
    emit countChanged();
}

// ── EN: removeJob — searches by UUID and removes the job ──────────────────────
// ── FR: removeJob : cherche par UUID et supprime ──────────────────────────────
/**
 * @brief EN: Finds a job by UUID and removes it from the model.
 *        FR: Retrouve un job par son UUID et le retire du modèle.
 *
 * EN: deleteLater() is used instead of delete because a signal from that job may still be
 *     queued or being delivered. The removal is bracketed by beginRemoveRows()/endRemoveRows()
 *     so views stay consistent, and countChanged() updates the counter.
 * FR: deleteLater() est utilisé au lieu de delete car un signal de ce job peut encore être en
 *     file ou en cours de livraison. Le retrait est encadré par beginRemoveRows()/endRemoveRows()
 *     pour garder les vues cohérentes, et countChanged() met à jour le compteur.
 *
 * @param id EN: UUID of the job to remove; unknown ids are ignored. / FR: UUID du job à retirer ; les ids inconnus sont ignorés.
 */
void BuildJobModel::removeJob(const QString &id)
{
    // EN: Linear search: the queue is small and this keeps ordering stable.
    // FR: Recherche linéaire : la file est petite et cela préserve l'ordre.
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i]->id() == id) {
            beginRemoveRows({}, i, i);
            m_jobs[i]->deleteLater();  // EN: Deletes the Qt object cleanly (deferred deletion). / FR: Supprime l'objet Qt proprement (suppression différée).
            m_jobs.removeAt(i);
            endRemoveRows();
            emit countChanged();
            return;
        }
    }
}

// ── EN: jobById — finds a job by its UUID ─────────────────────────────────────
// ── FR: jobById : retrouve un job par son UUID ────────────────────────────────
/**
 * @brief EN: Returns the job whose UUID matches, or nullptr when no job matches.
 *        FR: Retourne le job dont l'UUID correspond, ou nullptr si aucun job ne correspond.
 *
 * EN: The returned pointer is borrowed: the model keeps ownership and may delete it on
 *     removeJob(), clear() or replaceAll().
 * FR: Le pointeur retourné est emprunté : le modèle en garde la propriété et peut le détruire
 *     lors de removeJob(), clear() ou replaceAll().
 *
 * @param id EN: UUID to look up. / FR: UUID à rechercher.
 * @return EN: A borrowed BuildJob pointer, or nullptr. / FR: Un pointeur BuildJob emprunté, ou nullptr.
 */
BuildJob* BuildJobModel::jobById(const QString &id) const
{
    for (auto *job : m_jobs)
        if (job->id() == id) return job;
    return nullptr;
}

// ── EN: jobAt — access by index (0-based) ─────────────────────────────────────
// ── FR: jobAt : accès par index (0-based) ────────────────────────────────────
/**
 * @brief EN: Returns the job at a zero-based row, or nullptr when the row is out of range.
 *        FR: Retourne le job à une ligne indexée à partir de zéro, ou nullptr lorsque la ligne est hors limites.
 *
 * @param index EN: Zero-based row. / FR: Ligne indexée à partir de zéro.
 * @return EN: A borrowed BuildJob pointer, or nullptr. / FR: Un pointeur BuildJob emprunté, ou nullptr.
 */
BuildJob* BuildJobModel::jobAt(int index) const
{
    // EN: Bounds check protects callers that iterate with a computed index.
    // FR: Le contrôle des limites protège les appelants qui itèrent avec un index calculé.
    if (index < 0 || index >= m_jobs.size()) return nullptr;
    return m_jobs.at(index);
}

// ── EN: clear — empties the whole list ────────────────────────────────────────
// ── FR: clear : vide toute la liste ───────────────────────────────────────────
/**
 * @brief EN: Removes and destroys every job in the model.
 *        FR: Retire et détruit tous les jobs du modèle.
 *
 * EN: qDeleteAll() is safe here because the model owns the jobs; a full reset notification
 *     tells QML to discard all delegates at once.
 * FR: qDeleteAll() est sûr ici car le modèle possède les jobs ; une notification de
 *     réinitialisation complète demande au QML de détruire tous les délégués d'un coup.
 */
void BuildJobModel::clear()
{
    beginResetModel();
    qDeleteAll(m_jobs);
    m_jobs.clear();
    endResetModel();
    emit countChanged();
}

/**
 * @brief EN: Returns the zero-based row of a job from its UUID, or -1 when it is absent.
 *        FR: Retourne la ligne indexée à partir de zéro d'un job à partir de son UUID, ou -1 lorsqu'il est absent.
 *
 * EN: Used by BuildRunner to turn a job id into a model index for dataChanged().
 * FR: Utilisé par BuildRunner pour convertir un id de job en index de modèle pour dataChanged().
 *
 * @param id EN: UUID to look up. / FR: UUID à rechercher.
 * @return EN: The row, or -1 if no job matches. / FR: La ligne, ou -1 si aucun job ne correspond.
 */
int BuildJobModel::rowOf(const QString &id) const
{
    for (int i = 0; i < m_jobs.size(); ++i)
        if (m_jobs[i]->id() == id) return i;
    return -1;
}

// ── EN: replaceAll — used by JobStorage during the initial load ───────────────
// ── FR: replaceAll : utilisé par JobStorage au chargement initial ─────────────
/**
 * @brief EN: Replaces the entire model content with a new list of jobs.
 *        FR: Remplace tout le contenu du modèle par une nouvelle liste de jobs.
 *
 * EN: Old jobs are destroyed (the model owned them), the new list is adopted, each non-null job
 *     is reparented and connected, and null entries are removed before the reset ends. A single
 *     reset notification is cheaper than many insertions during startup.
 * FR: Les anciens jobs sont détruits (le modèle les possédait), la nouvelle liste est adoptée,
 *     chaque job non nul est reparenté et connecté, et les entrées nulles sont retirées avant la
 *     fin de la réinitialisation. Une seule notification de reset est plus économique que de
 *     nombreuses insertions au démarrage.
 *
 * @param jobs EN: Jobs to adopt; the model becomes their owner. / FR: Jobs à adopter ; le modèle en devient propriétaire.
 */
void BuildJobModel::replaceAll(const QList<BuildJob*> &jobs)
{
    beginResetModel();
    // EN: Destroy the previous content first; these jobs were owned by the model.
    // FR: On détruit d'abord le contenu précédent ; ces jobs étaient possédés par le modèle.
    qDeleteAll(m_jobs);
    m_jobs = jobs;
    // EN: Adopt each incoming job and rebuild the signal wiring from scratch.
    // FR: On adopte chaque job entrant et on reconstruit le câblage des signaux depuis zéro.
    for (BuildJob *job : std::as_const(m_jobs)) {
        if (!job) continue;
        job->setParent(this);
        connectJob(job);
    }
    // EN: Drop null entries after the loop so their presence cannot break indexes.
    // FR: On retire les entrées nulles après la boucle pour que leur présence ne casse pas les index.
    m_jobs.removeAll(nullptr);
    endResetModel();
    emit countChanged();
}

// ── EN: connectJob — when a BuildJob changes, the model notifies QML ──────────
// ── FR: connectJob : quand un BuildJob change → le modèle notifie le QML ──────
// EN: Without this connection, job->setProgress(62) would not update the card.
// FR: Sans cette connexion, job->setProgress(62) ne mettrait pas à jour la card
/**
 * @brief EN: Connects every BuildJob change signal to a targeted dataChanged() emission.
 *        FR: Connecte chaque signal de changement d'un BuildJob à une émission dataChanged() ciblée.
 *
 * EN: The helper lambda converts a job pointer into its current row and notifies Qt with only
 *     the roles that actually changed, so QML re-evaluates the minimal set of bindings. The
 *     connections are automatically destroyed by Qt when either the job or the model dies.
 * FR: La lambda auxiliaire convertit un pointeur de job en sa ligne courante et notifie Qt avec
 *     uniquement les rôles réellement modifiés, afin que le QML ne réévalue qu'un ensemble minimal
 *     de bindings. Les connexions sont automatiquement détruites par Qt lorsque le job ou le
 *     modèle est détruit.
 *
 * @param job EN: Job to listen to; must be non-null and already stored in m_jobs. / FR: Job à écouter ; doit être non nul et déjà stocké dans m_jobs.
 */
void BuildJobModel::connectJob(BuildJob *job)
{
    // EN: The lambda recomputes the row on every notification: insertions/removals may have
    //     shifted it, and indexOf() returns -1 if the job has already left the model.
    // FR: La lambda recalcule la ligne à chaque notification : des insertions/retraits ont pu la
    //     décaler, et indexOf() retourne -1 si le job a déjà quitté le modèle.
    // L'index est recalculé à chaque notification : il peut changer si des
    // jobs sont ajoutés ou supprimés entre-temps.
    auto notify = [this, job](const QList<int> &roles) {
        const int row = m_jobs.indexOf(job);
        if (row < 0)
            return;
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, roles);
    };

    // EN: Passing the role list limits the refresh to the fields that changed.
    // FR: Le passage de la liste de rôles limite le rafraîchissement aux champs modifiés.
    connect(job, &BuildJob::nameChanged, this,
            [notify] { notify({NameRole}); });
    connect(job, &BuildJob::versionChanged, this,
            [notify] { notify({VersionRole}); });
    connect(job, &BuildJob::pluginPathChanged, this,
            [notify] { notify({PluginPathRole}); });
    connect(job, &BuildJob::distPathChanged, this,
            [notify] { notify({DistPathRole}); });
    // EN: Version changes also invalidate the joined string and the computed meta summary.
    // FR: Un changement de versions invalide aussi la chaîne jointe et le résumé meta calculé.
    connect(job, &BuildJob::ueVersionsChanged, this,
            [notify] { notify({UeVersionsRole, UeVersionsStrRole, MetaRole}); });
    // EN: Platform changes follow the same rule because meta depends on both lists.
    // FR: Les changements de plateformes suivent la même règle car meta dépend des deux listes.
    connect(job, &BuildJob::platformsChanged, this,
            [notify] { notify({PlatformsRole, PlatformsStrRole, MetaRole}); });
    connect(job, &BuildJob::buildProfileChanged, this,
            [notify] { notify({BuildProfileRole}); });
    connect(job, &BuildJob::priorityChanged, this,
            [notify] { notify({PriorityRole}); });
    connect(job, &BuildJob::optFABChanged, this,
            [notify] { notify({OptFABRole}); });
    connect(job, &BuildJob::optZIPChanged, this,
            [notify] { notify({OptZIPRole}); });
    connect(job, &BuildJob::optCleanInterChanged, this,
            [notify] { notify({OptCleanInterRole}); });
    connect(job, &BuildJob::optCleanBinChanged, this,
            [notify] { notify({OptCleanBinRole}); });
    connect(job, &BuildJob::optValidationChanged, this,
            [notify] { notify({OptValidationRole}); });
    connect(job, &BuildJob::statusChanged, this,
            [notify] { notify({StatusRole}); });
    connect(job, &BuildJob::progressChanged, this,
            [notify] { notify({ProgressRole}); });
    connect(job, &BuildJob::messageChanged, this,
            [notify] { notify({MessageRole}); });
}
