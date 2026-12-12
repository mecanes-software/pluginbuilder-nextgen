// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTask.h"

namespace pb {

/*!
 * \brief Turns a BuildTask into the exact process invocation for UAT.
 *
 * EN: Pure and static on purpose -- no I/O, no state -- so the generated
 *     command line can be asserted in unit tests without ever launching a
 *     process. `tst_uatcommandbuilder` locks the output down with golden
 *     tests, because two subtle mistakes here silently break every build:
 *
 *     1. **UAT, not UBT.** `BuildPlugin` is an AutomationTool command; it
 *        lives in `Engine/Build/BatchFiles/RunUAT.bat`. Pointing at
 *        `RunUBT.bat` produces an unknown-command failure.
 *     2. **No hand-written quotes.** QProcess already quotes each argument
 *        when it builds the Win32 command line. Wrapping a value in literal
 *        quotes (`-Plugin="C:/..."`) passes the quote characters through as
 *        part of the value, and UAT then cannot find the file.
 *
 * FR: Volontairement pur et statique -- aucune E/S, aucun etat -- afin que la
 *     ligne de commande generee soit verifiable en test unitaire sans jamais
 *     lancer de processus. `tst_uatcommandbuilder` la verrouille par des
 *     tests golden, car deux erreurs discretes cassent ici tous les builds :
 *
 *     1. **UAT, pas UBT.** `BuildPlugin` est une commande d'AutomationTool,
 *        situee dans `Engine/Build/BatchFiles/RunUAT.bat`. Viser `RunUBT.bat`
 *        provoque une erreur de commande inconnue.
 *     2. **Pas de guillemets ecrits a la main.** QProcess protege deja chaque
 *        argument lors de la construction de la ligne de commande Win32.
 *        Entourer une valeur de guillemets litteraux (`-Plugin="C:/..."`)
 *        transmet ces guillemets dans la valeur, et UAT ne trouve plus le
 *        fichier.
 */
class UatCommandBuilder
{
public:
    /*!
     * \brief EN: A fully resolved process invocation.
     *        FR: Une invocation de processus entierement resolue.
     */
    struct Command {
        QString     program;           ///< EN: Absolute path to RunUAT.bat. / FR: Chemin absolu de RunUAT.bat.
        QStringList arguments;         ///< EN: Arguments, unquoted and unescaped. / FR: Arguments, sans guillemets ni echappement.
        QString     workingDirectory;  ///< EN: Directory RunUAT.bat is started from. / FR: Dossier depuis lequel RunUAT.bat est lance.

        /// EN: Valid when a program path was resolved. / FR: Valide quand un chemin de programme a ete resolu.
        bool isValid() const { return !program.isEmpty(); }
    };

    /// EN: Relative path of RunUAT.bat inside an Unreal Engine installation.
    /// FR: Chemin relatif de RunUAT.bat dans une installation d'Unreal Engine.
    static QString runUatRelativePath();

    /// EN: Absolute path to RunUAT.bat for the given engine root, or empty.
    /// FR: Chemin absolu de RunUAT.bat pour la racine d'engine donnee, ou vide.
    static QString runUatPath(const QString &enginePath);

    /*!
     * \brief EN: Build the UAT invocation for \a task.
     *        FR: Construit l'invocation UAT pour \a task.
     *
     * EN: Returns an invalid Command when the task lacks an engine path.
     *     \a extraArguments is appended verbatim, letting a user add
     *     engine-specific switches without a code change.
     *
     * FR: Renvoie une Command invalide quand la tache n'a pas de chemin
     *     d'engine. \a extraArguments est ajoute tel quel, ce qui permet a
     *     l'utilisateur d'ajouter des options propres a son engine sans
     *     modifier le code.
     *
     * \param task EN: Task whose paths and options drive the command.
     *             FR: Tache dont les chemins et options pilotent la commande.
     * \param extraArguments EN: Switches appended after the built-in ones.
     *                       FR: Options ajoutees apres celles construites ici.
     * \return EN: The resolved command, invalid when no engine path is known.
     *         FR: La commande resolue, invalide si aucun chemin d'engine n'est connu.
     */
    static Command build(const BuildTask &task,
                         const QStringList &extraArguments = {});

    /*!
     * \brief EN: Joins platforms the way UAT expects: "Win64+Android+Linux".
     *        FR: Joint les plateformes comme UAT l'attend : "Win64+Android+Linux".
     *
     * EN: Falls back to "Win64" when the list is empty, matching legacy behaviour.
     *     Blank and duplicate entries are dropped so a sloppy selection cannot
     *     produce "Win64++Win64".
     *
     * FR: Retombe sur "Win64" quand la liste est vide, conformement au
     *     comportement legacy. Les entrees vides et les doublons sont supprimes
     *     pour qu'une selection approximative ne produise pas "Win64++Win64".
     *
     * \param platforms EN: Selected platform names. / FR: Noms des plateformes selectionnees.
     * \return EN: '+'-joined list, never empty. / FR: Liste jointe par '+', jamais vide.
     */
    static QString targetPlatformsValue(const QStringList &platforms);
};

} // namespace pb
