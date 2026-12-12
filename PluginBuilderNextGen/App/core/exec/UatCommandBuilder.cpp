// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "UatCommandBuilder.h"

#include <QDir>
#include <QFileInfo>

namespace pb {

/// EN: Relative location of the AutomationTool batch file.
/// FR: Emplacement relatif du fichier batch d'AutomationTool.
QString UatCommandBuilder::runUatRelativePath()
{
    return QStringLiteral("Engine/Build/BatchFiles/RunUAT.bat");
}

/*!
 * \brief EN: Resolves RunUAT.bat from any of the paths settings may contain.
 *        FR: Resout RunUAT.bat depuis n'importe lequel des chemins que les reglages peuvent contenir.
 *
 * EN: Three accepted forms: the engine root, the BatchFiles directory (an old
 *     settings dialog stored that), or a path already ending in RunUAT.bat.
 *     Trailing separators are folded before the comparison so "F:/UE5.4/" and
 *     "F:/UE5.4" behave identically.
 *
 * FR: Trois formes acceptees : la racine de l'engine, le dossier BatchFiles
 *     (qu'un ancien dialogue de reglages stockait), ou un chemin terminant deja
 *     par RunUAT.bat. Les separateurs finaux sont replies avant comparaison
 *     pour que "F:/UE5.4/" et "F:/UE5.4" se comportent pareil.
 *
 * \param enginePath EN: Path supplied by the user or settings. / FR: Chemin fourni par l'utilisateur ou les reglages.
 * \return EN: Absolute RunUAT.bat path, or empty for an empty input.
 *         FR: Chemin absolu de RunUAT.bat, ou vide pour une entree vide.
 */
QString UatCommandBuilder::runUatPath(const QString &enginePath)
{
    if (enginePath.isEmpty())
        return {};

    QString root = QDir::fromNativeSeparators(enginePath);
    while (root.endsWith(QLatin1Char('/')))
        root.chop(1);

    // EN: Tolerate a path that already points at RunUAT.bat, which is what the
    //     legacy settings dialog used to store.
    // FR: Tolerer un chemin pointant deja sur RunUAT.bat, ce que l'ancien
    //     dialogue de reglages stockait.
    if (root.endsWith(QLatin1String("RunUAT.bat"), Qt::CaseInsensitive))
        return QDir::cleanPath(root);

    // EN: Tolerate a path pointing straight at the BatchFiles directory.
    // FR: Tolerer un chemin pointant directement sur le dossier BatchFiles.
    if (root.endsWith(QLatin1String("BatchFiles"), Qt::CaseInsensitive))
        return QDir::cleanPath(root + QLatin1String("/RunUAT.bat"));

    return QDir::cleanPath(root + QLatin1Char('/') + runUatRelativePath());
}

/*!
 * \brief EN: Builds the -TargetPlatforms value.
 *        FR: Construit la valeur de -TargetPlatforms.
 *
 * EN: Whitespace is trimmed, blanks and duplicates removed, order preserved.
 *     The legacy "Win64" default is kept so an empty selection still produces
 *     a command UAT can execute.
 *
 * FR: Les espaces sont retires, les vides et doublons supprimes, l'ordre
 *     conserve. Le defaut legacy "Win64" est garde pour qu'une selection vide
 *     produise tout de meme une commande executable par UAT.
 *
 * \param platforms EN: Raw platform names. / FR: Noms de plateformes bruts.
 * \return EN: 'A+B+C' string, "Win64" when nothing remains.
 *         FR: Chaine 'A+B+C', "Win64" quand il ne reste rien.
 */
QString UatCommandBuilder::targetPlatformsValue(const QStringList &platforms)
{
    QStringList cleaned;
    cleaned.reserve(platforms.size());
    for (const QString &p : platforms) {
        const QString t = p.trimmed();
        if (!t.isEmpty() && !cleaned.contains(t))
            cleaned << t;
    }
    if (cleaned.isEmpty())
        return QStringLiteral("Win64");   // EN: Legacy fallback. / FR: Repli legacy.
    return cleaned.join(QLatin1Char('+'));
}

/*!
 * \brief EN: Assembles the complete BuildPlugin invocation.
 *        FR: Assemble l'invocation BuildPlugin complete.
 *
 * EN: Argument order is fixed and asserted by golden tests. The engine path is
 *     authoritative: when it is empty the command is invalid, because guessing
 *     an installation would silently build against the wrong engine.
 *
 * FR: L'ordre des arguments est fixe et verrouille par des tests golden. Le
 *     chemin d'engine fait foi : quand il est vide, la commande est invalide,
 *     car deviner une installation construirait silencieusement contre le
 *     mauvais engine.
 *
 * \param task EN: Task providing paths, platforms and profile.
 *             FR: Tache fournissant chemins, plateformes et profil.
 * \param extraArguments EN: User switches appended last. / FR: Options utilisateur ajoutees en dernier.
 * \return EN: Resolved command, or an invalid one without an engine path.
 *         FR: Commande resolue, ou invalide sans chemin d'engine.
 */
UatCommandBuilder::Command UatCommandBuilder::build(const BuildTask &task,
                                                    const QStringList &extraArguments)
{
    Command cmd;

    const QString uat = runUatPath(task.enginePath);
    if (uat.isEmpty())
        return cmd;   // EN: invalid / FR: invalide

    cmd.program = QDir::toNativeSeparators(uat);
    cmd.workingDirectory = QFileInfo(uat).absolutePath();

    // EN: NOTE: values are passed raw. QProcess performs the Win32 quoting.
    //     Adding quotes here would embed them into the argument value.
    // FR: NOTE : les valeurs sont passees brutes. QProcess realise le quoting
    //     Win32. Ajouter des guillemets ici les incrusterait dans la valeur.
    cmd.arguments
        << QStringLiteral("BuildPlugin")
        << QStringLiteral("-Plugin=")  + QDir::toNativeSeparators(task.pluginPath)
        << QStringLiteral("-Package=") + QDir::toNativeSeparators(task.stagingDir())
        << QStringLiteral("-TargetPlatforms=") + targetPlatformsValue(task.platforms);

    // EN: -Rocket asks UAT to produce an installed-build-compatible package,
    //     which is what a distributable plugin needs. A Debug profile skips it
    //     so local iteration builds stay fast.
    // FR: -Rocket demande a UAT de produire un package compatible avec un
    //     build installe, ce dont un plugin distribuable a besoin. Un profil
    //     Debug l'omet pour que les builds d'iteration locale restent rapides.
    if (task.profile == BuildProfile::Production)
        cmd.arguments << QStringLiteral("-Rocket");

    cmd.arguments << QStringLiteral("-VS2022")
                  << QStringLiteral("-Progress");

    // EN: The scheduler already keeps two of our own tasks off the same engine,
    //     but a UAT started outside this application -- from the editor, or a
    //     script -- would still hold the mutex. Waiting for it beats dying on
    //     "A conflicting instance of AutomationTool is already running".
    // FR: L'ordonnanceur empeche deja deux de nos taches d'utiliser le meme
    //     engine, mais un UAT lance hors de cette application -- depuis
    //     l'editeur ou un script -- tiendrait encore le mutex. Attendre vaut
    //     mieux que mourir sur "A conflicting instance of AutomationTool is
    //     already running".
    cmd.arguments << QStringLiteral("-WaitForUATMutex");

    cmd.arguments << extraArguments;

    return cmd;
}

} // namespace pb
