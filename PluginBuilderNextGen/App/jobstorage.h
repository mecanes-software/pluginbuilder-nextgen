#ifndef JOBSTORAGE_H
#define JOBSTORAGE_H

#include <QObject>
#include <QString>
#include <QList>
#include <QTimer>

class BuildJob;
class BuildJobModel;

/*
 * ════════════════════════════════════════════════════════════════════
 *  EN: JobStorage — Persistence of the queue on disk
 *  FR: JobStorage — Persistance de la queue sur le disque
 * ════════════════════════════════════════════════════════════════════
 *
 *  EN: Reads and writes a jobs.json file in the application's data folder, computed
 *      automatically by Qt according to the OS:
 *  FR: Lit et écrit un fichier jobs.json dans le dossier de données
 *      de l'application, calculé automatiquement par Qt selon l'OS :
 *
 *    Windows : C:/Users/<user>/AppData/Roaming/PluginBuilderNextGen/jobs.json
 *    Linux   : ~/.local/share/PluginBuilderNextGen/jobs.json
 *    macOS   : ~/Library/Application Support/PluginBuilderNextGen/jobs.json
 *
 *  EN: WHEN IS IT CALLED:
 *    - At application startup: load() fills BuildJobModel from the file
 *    - After every action     : BuildQueue calls save() after addJob,
 *                               removeJob, updateJob, etc.
 *  FR: QUAND EST-ELLE APPELÉE :
 *    - Au démarrage de l'app : load() remplit BuildJobModel depuis le fichier
 *    - Après chaque action    : BuildQueue appelle save() après addJob,
 *                               removeJob, updateJob, etc.
 *
 *  EN: jobs.json FORMAT (example):
 *  FR: FORMAT jobs.json (exemple) :
 *    {
 *      "jobs": [
 *        {
 *          "id": "a1b2c3d4-...",
 *          "name": "EOSAuth",
 *          "version": "1.0",
 *          "pluginPath": "C:/Projects/EOSAuth/EOSAuth.uplugin",
 *          "ueVersions": ["5.3", "5.4"],
 *          "platforms": ["Win64"],
 *          "status": "queued",
 *          ...
 *        }
 *      ]
 *    }
 * ════════════════════════════════════════════════════════════════════
 */


/**
 * @class JobStorage
 * @brief EN: Owns jobs.json: debounced atomic writes, startup load and import/export.
 *        FR: Possède jobs.json : écritures atomiques regroupées, chargement au démarrage et import/export.
 *
 * EN: The class is the only component that knows the on-disk layout. BuildJob owns the
 *     per-job JSON shape, JobStorage owns the document around it and the file handling.
 * FR: La classe est le seul composant qui connaît la disposition sur disque. BuildJob gère la
 *     forme JSON d'un job, JobStorage gère le document qui l'entoure et les fichiers.
 */
class JobStorage : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief EN: Computes the jobs.json path and prepares the debounce timer.
     *        FR: Calcule le chemin de jobs.json et prépare la minuterie de regroupement.
     * @param parent EN: Optional Qt parent. / FR: Parent Qt optionnel.
     */
    explicit JobStorage(QObject *parent = nullptr);

    /**
     * @brief EN: Flushes any pending save so the last edit is not lost.
     *        FR: Force l'écriture d'une sauvegarde en attente pour ne pas perdre la dernière modification.
     */
    ~JobStorage() override;

    /**
     * @brief EN: Schedules a grouped save (300 ms).
     *        FR: Programme une sauvegarde groupee (300 ms).
     *
     * EN: Close calls are merged into a single write: editing a job field by field must not
     *     re-serialize the whole queue on every keystroke. The write itself is atomic
     *     (QSaveFile), so a crash mid-way cannot leave a truncated jobs.json.
     * FR: Les appels rapproches sont fusionnes en une seule ecriture : editer un
     *     job champ par champ ne doit pas reserialiser toute la file a chaque
     *     frappe. L ecriture elle-meme est atomique (QSaveFile), donc un plantage
     *     en cours ne peut pas laisser un jobs.json tronque.
     *
     * EN: Returns false only when the model is null; write errors arrive later through
     *     saveError().
     * FR: Retourne false uniquement si le modele est nul ; les erreurs d ecriture
     *     arrivent plus tard via saveError().
     *
     * @param model EN: Model to persist; must outlive the timer or be flushed first. / FR: Modèle à persister ; doit survivre à la minuterie ou être forcé avant.
     * @return EN: true when a save was scheduled. / FR: true lorsqu'une sauvegarde a été programmée.
     */
    bool save(const BuildJobModel *model);

    /**
     * @brief EN: Forces an immediate write of a pending save.
     *        FR: Force immediatement l ecriture d une sauvegarde en attente.
     *
     * EN: Called on destruction, so the last modification is not lost.
     * FR: Appele a la destruction, pour ne pas perdre la derniere modification.
     *
     * @return EN: true when there is nothing to write or the write succeeded. / FR: true s'il n'y a rien à écrire ou si l'écriture a réussi.
     */
    bool flush();

    /**
     * @brief EN: Reads the JSON file and fills the model with the jobs it finds.
     *        FR: Lit le fichier JSON et remplit le modèle avec les jobs trouvés.
     *
     * EN: Jobs whose status was "building" are reset to "queued", because the build was
     *     interrupted by the application closing. Returns true when the file is absent
     *     (first run) and false when it cannot be opened.
     * FR: Les jobs dont le status était "building" sont remis à "queued",
     *     car le build a été interrompu par la fermeture de l'app.
     *     Retourne true si le fichier est absent (premier lancement) et false s'il ne
     *     peut pas être ouvert.
     *
     * @param model EN: Model to fill; must be non-null. / FR: Modèle à remplir ; doit être non nul.
     * @return EN: true when loading succeeded or there was nothing to load. / FR: true lorsque le chargement a réussi ou qu'il n'y avait rien à charger.
     */
    bool load(BuildJobModel *model);

    /**
     * @brief EN: Returns the full path of the jobs.json file.
     *        FR: Retourne le chemin complet du fichier jobs.json.
     *
     * EN: Useful to display it in the UI (menu Tools -> Open logs).
     *     Q_INVOKABLE makes it callable from QML when needed.
     * FR: Utile pour l'afficher dans l'UI (menu Tools → Open logs).
     *     Q_INVOKABLE le rend appelable depuis le QML si besoin.
     *
     * @return EN: Absolute path of jobs.json. / FR: Chemin absolu de jobs.json.
     */
    Q_INVOKABLE QString storagePath() const;

    /**
     * @brief EN: Export/import for the Data -> Export / Import menu.
     *        FR: Export/import pour le menu Data → Export / Import.
     *
     * EN: Same JSON format, but to a path chosen by the user. Lets a queue be shared between
     *     machines.
     * FR: Même format JSON, mais vers un chemin choisi par l'utilisateur.
     *     Permet de partager une queue entre machines.
     *
     * @param model EN: Model to read from or replace. / FR: Modèle à lire ou à remplacer.
     * @param filePath EN: Destination or source file. / FR: Fichier de destination ou source.
     * @return EN: true on success. / FR: true en cas de succès.
     */
    bool exportToFile  (const BuildJobModel *model, const QString &filePath);
    bool importFromFile(BuildJobModel       *model, const QString &filePath);

signals:
    // EN: Emitted when save() or load() fails, with the reason in plain text.
    // FR: Émis si save() ou load() échoue, avec la raison en clair
    /// @brief EN: The queue could not be saved. / FR: La file n'a pas pu être sauvegardée.
    void saveError(const QString &reason);
    /// @brief EN: The queue could not be loaded. / FR: La file n'a pas pu être chargée.
    void loadError(const QString &reason);

private:
    // EN: Effective atomic write, called by the timer or by flush().
    // FR: Ecriture atomique effective, appelee par le timer ou par flush().
    /// @brief EN: Serializes and atomically replaces jobs.json. / FR: Sérialise et remplace jobs.json de façon atomique.
    bool writeNow(const BuildJobModel *model);

    // EN: Path computed once in the constructor, reused afterwards.
    // FR: Chemin calculé une fois dans le constructeur, réutilisé ensuite
    QString m_filePath; ///< EN: Absolute path of jobs.json. / FR: Chemin absolu de jobs.json.

    // EN: Grouped save: pending model and debounce timer.
    // FR: Sauvegarde groupee : modele en attente et minuterie de regroupement.
    QTimer                m_saveTimer;                    ///< EN: Single-shot debounce timer. / FR: Minuterie de regroupement à un seul coup.
    const BuildJobModel  *m_pendingModel { nullptr };     ///< EN: Model waiting to be written, may be null. / FR: Modèle en attente d'écriture, peut être nul.

    // EN: Private helpers: business logic kept apart from the JSON format.
    // FR: Helpers privés : séparation entre la logique métier et le format JSON
    /// @brief EN: Rebuilds the job list from raw JSON bytes. / FR: Reconstruit la liste de jobs depuis les octets JSON.
    QList<BuildJob*> parseJson    (const QByteArray &data);
    /// @brief EN: Serializes the whole model into indented JSON. / FR: Sérialise tout le modèle en JSON indenté.
    QByteArray       serializeJson(const BuildJobModel *model) const;
};

#endif // JOBSTORAGE_H
