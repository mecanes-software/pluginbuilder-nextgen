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
     * \brief A fully resolved process invocation.
     */
    struct Command {
        QString     program;           //!< Absolute path to RunUAT.bat.
        QStringList arguments;         //!< Arguments, unquoted and unescaped.
        QString     workingDirectory;  //!< Directory RunUAT.bat is started from.

        bool isValid() const { return !program.isEmpty(); }
    };

    //! Relative path of RunUAT.bat inside an Unreal Engine installation.
    static QString runUatRelativePath();

    //! Absolute path to RunUAT.bat for the given engine root, or empty.
    static QString runUatPath(const QString &enginePath);

    /*!
     * \brief Build the UAT invocation for \a task.
     *
     * Returns an invalid Command when the task lacks an engine path.
     * \a extraArguments is appended verbatim, letting a user add
     * engine-specific switches without a code change.
     */
    static Command build(const BuildTask &task,
                         const QStringList &extraArguments = {});

    /*!
     * \brief Joins platforms the way UAT expects: "Win64+Android+Linux".
     *
     * Falls back to "Win64" when the list is empty, matching legacy behaviour.
     */
    static QString targetPlatformsValue(const QStringList &platforms);
};

} // namespace pb
