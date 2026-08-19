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
 *  JobStorage — Persistance de la queue sur le disque
 * ════════════════════════════════════════════════════════════════════
 *
 *  Lit et écrit un fichier jobs.json dans le dossier de données
 *  de l'application, calculé automatiquement par Qt selon l'OS :
 *
 *    Windows : C:/Users/<user>/AppData/Roaming/PluginBuilderNextGen/jobs.json
 *    Linux   : ~/.local/share/PluginBuilderNextGen/jobs.json
 *    macOS   : ~/Library/Application Support/PluginBuilderNextGen/jobs.json
 *
 *  QUAND EST-ELLE APPELÉE :
 *    - Au démarrage de l'app : load() remplit BuildJobModel depuis le fichier
 *    - Après chaque action    : BuildQueue appelle save() après addJob,
 *                               removeJob, updateJob, etc.
 *
 *  FORMAT jobs.json (exemple) :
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


class JobStorage : public QObject
{
    Q_OBJECT
public:
    explicit JobStorage(QObject *parent = nullptr);

    ~JobStorage() override;

    /*
     * save : programme une sauvegarde groupee (300 ms).
     *
     * Les appels rapproches sont fusionnes en une seule ecriture : editer un
     * job champ par champ ne doit pas reserialiser toute la file a chaque
     * frappe. L ecriture elle-meme est atomique (QSaveFile), donc un plantage
     * en cours ne peut pas laisser un jobs.json tronque.
     *
     * Retourne false uniquement si le modele est nul ; les erreurs d ecriture
     * arrivent plus tard via saveError().
     */
    bool save(const BuildJobModel *model);

    /*
     * flush : force immediatement l ecriture d une sauvegarde en attente.
     * Appele a la destruction, pour ne pas perdre la derniere modification.
     */
    bool flush();

    /*
     * load : lit le fichier JSON et remplit le modèle avec les jobs trouvés.
     *        Les jobs dont le status était "building" sont remis à "queued"
     *        car le build a été interrompu par la fermeture de l'app.
     *        Retourne false si le fichier n'existe pas ou est corrompu.
     */
    bool load(BuildJobModel *model);

    /*
     * storagePath : retourne le chemin complet du fichier jobs.json.
     *              Utile pour l'afficher dans l'UI (menu Tools → Open logs).
     *              Q_INVOKABLE → appelable depuis le QML si besoin.
     */
    Q_INVOKABLE QString storagePath() const;

    /*
     * exportToFile / importFromFile : pour le menu Data → Export / Import.
     * Même format JSON, mais vers un chemin choisi par l'utilisateur.
     * Permet de partager une queue entre machines.
     */
    bool exportToFile  (const BuildJobModel *model, const QString &filePath);
    bool importFromFile(BuildJobModel       *model, const QString &filePath);

signals:
    // Émis si save() ou load() échoue, avec la raison en clair
    void saveError(const QString &reason);
    void loadError(const QString &reason);

private:
    // Ecriture atomique effective, appelee par le timer ou par flush().
    bool writeNow(const BuildJobModel *model);

    // Chemin calculé une fois dans le constructeur, réutilisé ensuite
    QString m_filePath;

    // Sauvegarde groupee : modele en attente et minuterie de regroupement.
    QTimer                m_saveTimer;
    const BuildJobModel  *m_pendingModel { nullptr };

    // Helpers privés : séparation entre la logique métier et le format JSON
    QList<BuildJob*> parseJson    (const QByteArray &data);
    QByteArray       serializeJson(const BuildJobModel *model) const;
};

#endif // JOBSTORAGE_H
