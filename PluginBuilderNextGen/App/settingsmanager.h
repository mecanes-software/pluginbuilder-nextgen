#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QMap>

/*
 * ════════════════════════════════════════════════════════════════════
 *  SettingsManager — Préférences persistantes de l'application
 * ════════════════════════════════════════════════════════════════════
 *
 *  Gère deux types de données :
 *    1. Les chemins UBT par version d'Unreal Engine
 *       → Utilisés par BuildRunner pour savoir où trouver RunUBT.bat
 *    2. Les préférences générales (dossier de sortie, parallélisme...)
 *
 *  PERSISTANCE :
 *    Utilise QSettings, qui écrit dans le registre Windows ou un fichier
 *    .ini selon l'OS. Pas de JSON ici, QSettings gère tout.
 *
 *  EXPOSÉ AU QML :
 *    engine.rootContext()->setContextProperty("settingsManager", settings);
 *
 *  UTILISÉ DANS LE QML PAR :
 *    - Le dialog Settings (App.qml) → lit/écrit les chemins UBT
 *    - Les badges "UBT ready" dans la topbar → isVersionConfigured()
 *
 *  UTILISÉ EN C++ PAR :
 *    - BuildRunner → ubtPathForVersion("5.3") pour construire la commande
 *    - BuildQueue  → defaultDistPath() si l'utilisateur n'en a pas spécifié
 * ════════════════════════════════════════════════════════════════════
 */


class SettingsManager : public QObject
{
    Q_OBJECT

    /*
     * Un Q_PROPERTY par version UE.
     * Le dialog Settings dans App.qml bind directement :
     *   text: settingsManager.ubtPath53
     *   onTextChanged: settingsManager.ubtPath53 = text
     *
     * Chaque setter appelle save() automatiquement.
     */
    Q_PROPERTY(QString ubtPath51 READ ubtPath51 WRITE setUbtPath51 NOTIFY ubtPath51Changed)
    Q_PROPERTY(QString ubtPath52 READ ubtPath52 WRITE setUbtPath52 NOTIFY ubtPath52Changed)
    Q_PROPERTY(QString ubtPath53 READ ubtPath53 WRITE setUbtPath53 NOTIFY ubtPath53Changed)
    Q_PROPERTY(QString ubtPath54 READ ubtPath54 WRITE setUbtPath54 NOTIFY ubtPath54Changed)
    Q_PROPERTY(QString ubtPath55 READ ubtPath55 WRITE setUbtPath55 NOTIFY ubtPath55Changed)

    /*
     * Dossier de sortie par défaut.
     * Pré-remplit le champ "Distribution folder" quand l'utilisateur
     * crée un nouveau job sans en spécifier un.
     */
    Q_PROPERTY(QString defaultDistPath READ defaultDistPath WRITE setDefaultDistPath NOTIFY defaultDistPathChanged)

    /*
     * maxParallelJobs : combien de BuildTask peuvent tourner simultanément.
     * Si = 1 : séquentiel. Si = 4 : 4 builds en parallèle.
     * Limité par les ressources CPU de la machine.
     */
    Q_PROPERTY(int maxParallelJobs READ maxParallelJobs WRITE setMaxParallelJobs NOTIFY maxParallelJobsChanged)

    Q_PROPERTY(bool checkUpdatesOnStartup READ checkUpdatesOnStartup WRITE setCheckUpdatesOnStartup NOTIFY checkUpdatesOnStartupChanged)


public:
    explicit SettingsManager(QObject *parent = nullptr);

    /*
     * ubtPathForVersion : point d'entrée pour BuildRunner.
     * Convertit "5.3" → le chemin stocké en interne.
     * Si la version n'est pas configurée, retourne "".
     * BuildRunner doit vérifier avec isVersionConfigured() avant d'appeler.
     *
     * Ex: ubtPathForVersion("5.3") → "C:/Epic/UE_5.3/Engine/Build/BatchFiles/RunUBT.bat"
     */
    Q_INVOKABLE QString ubtPathForVersion  (const QString &ueVersion) const;

    /*
     * isVersionConfigured : retourne true si un chemin est défini pour cette version.
     * Utilisé par le badge "UBT ready" dans la topbar et pour valider
     * qu'on peut lancer un build sur une version donnée.
     */
    Q_INVOKABLE bool    isVersionConfigured(const QString &ueVersion) const;

    /*
     * save / load / reset : gestion du cycle de vie des préférences.
     * save  : écrit dans QSettings (appelé automatiquement par les setters)
     * load  : lit depuis QSettings (appelé dans le constructeur)
     * reset : remet tout à vide (bouton Reset dans le dialog Settings)
     */
    Q_INVOKABLE void save ();
    Q_INVOKABLE void load ();
    Q_INVOKABLE void reset();

    /*
     * browseUbtPath / browseDefaultDistPath :
     * Ouvrent une QFileDialog native pour choisir un chemin.
     * Appelées par les boutons "Browse" dans le dialog Settings.
     * Émettent ubtPathPicked() avec le chemin sélectionné,
     * que le QML peut écouter pour mettre à jour l'affichage.
     */
    Q_INVOKABLE void browseUbtPath       (const QString &ueVersion);
    Q_INVOKABLE void browseDefaultDistPath();

    // ── Getters / Setters ─────────────────────────────────────────
    // Implémentés dans le .cpp, chaque setter appelle save() et émet son signal
    QString ubtPath51() const;    void setUbtPath51(const QString &v);
    QString ubtPath52() const;    void setUbtPath52(const QString &v);
    QString ubtPath53() const;    void setUbtPath53(const QString &v);
    QString ubtPath54() const;    void setUbtPath54(const QString &v);
    QString ubtPath55() const;    void setUbtPath55(const QString &v);
    QString defaultDistPath()       const;   void setDefaultDistPath(const QString &v);
    int     maxParallelJobs()       const;   void setMaxParallelJobs(int v);
    bool    checkUpdatesOnStartup() const;   void setCheckUpdatesOnStartup(bool v);

signals:
    void ubtPath51Changed();
    void ubtPath52Changed();
    void ubtPath53Changed();
    void ubtPath54Changed();
    void ubtPath55Changed();
    void defaultDistPathChanged();
    void maxParallelJobsChanged();
    void checkUpdatesOnStartupChanged();

    /*
     * ubtPathPicked : émis par browseUbtPath() quand l'utilisateur
     * a sélectionné un dossier dans la boîte de dialogue native.
     * Le QML écoute ce signal pour mettre à jour l'affichage du champ
     * sans avoir à faire de binding bidirectionnel complexe.
     */
    void ubtPathPicked(const QString &ueVersion, const QString &path);

private:
    // Map interne : "5.1" → chemin, "5.2" → chemin, etc.
    // Plus pratique qu'un membre par version pour les méthodes génériques.
    QMap<QString, QString> m_ubtPaths;

    QString m_defaultDistPath;
    int     m_maxParallelJobs       { 2 };
    bool    m_checkUpdatesOnStartup { true };
};

#endif // SETTINGSMANAGER_H
