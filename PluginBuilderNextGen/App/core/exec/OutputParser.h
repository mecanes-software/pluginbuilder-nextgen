// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTypes.h"

#include <QString>
#include <optional>

namespace pb {

/*!
 * \brief Interprets a single line of UAT output.
 *
 * EN: Stateless and static, so every heuristic below is directly testable.
 *     Two things are extracted from a raw line:
 *       - a progress percentage, from UBT's `[12/42]` compilation counter;
 *       - a severity, from the `Error:` / `Warning:` markers UAT emits.
 *
 *     A deliberate departure from the legacy behaviour: the legacy app
 *     treated *any* line arriving on stderr as a build failure, so a single
 *     harmless warning flipped the UI to "Build failed" while the build was
 *     still going to succeed. Severity is now decided by the line's content,
 *     and success or failure is decided solely by the process exit code.
 *
 * FR: Sans etat et statique, donc chaque heuristique ci-dessous est
 *     directement testable. Deux informations sont extraites d'une ligne :
 *       - un pourcentage d'avancement, via le compteur `[12/42]` d'UBT ;
 *       - une severite, via les marqueurs `Error:` / `Warning:` d'UAT.
 *
 *     Ecart assume vis-a-vis du legacy : celui-ci considerait *toute* ligne
 *     arrivant sur stderr comme un echec, si bien qu'un simple avertissement
 *     basculait l'UI en "Build failed" alors que le build allait reussir.
 *     La severite depend desormais du contenu de la ligne, et le succes ou
 *     l'echec depend uniquement du code de sortie du processus.
 */
class OutputParser
{
public:
    /*!
     * \brief A compiler diagnostic recovered from a UAT line.
     */
    struct Diagnostic {
        QString  file;      //!< Source file, when the line carried one.
        int      line { 0 };//!< 1-based line number, 0 when unknown.
        int      column { 0 };
        LogLevel level { LogLevel::Error };
        QString  message;   //!< Human-readable text, without the location prefix.
    };

    /*!
     * \brief Extract a 0-100 progress value from a `[current/total]` marker.
     * \return std::nullopt when the line carries no progress information.
     */
    static std::optional<int> parseProgress(const QString &line);

    /*!
     * \brief Classify a line's severity from its content.
     *
     * Recognises the MSVC/UBT `error C2065:` and `warning C4100:` forms as
     * well as UAT's plain `ERROR:` / `Warning:` prefixes.
     */
    static LogLevel parseLevel(const QString &line);

    /*!
     * \brief Recover a structured diagnostic from a compiler line.
     *
     * Handles the MSVC layout `path\file.cpp(120): error C2065: message`
     * and the Clang/GCC layout `path/file.cpp:120:5: error: message`.
     * \return std::nullopt when the line is not a diagnostic.
     */
    static std::optional<Diagnostic> parseDiagnostic(const QString &line);

    /*!
     * \brief True when the line marks a successful build completion.
     */
    static bool isSuccessMarker(const QString &line);

    /*!
     * \brief True when \a line reports a lost race over a shared build file.
     *
     * UnrealBuildTool writes its rules assemblies under a single per-user
     * directory that names neither the engine version nor the build. Builds
     * running side by side collide there, and the loser reports the file as
     * being used by another process. The build is not broken; it was unlucky.
     */
    static bool isRetryableContention(const QString &line);
};

} // namespace pb
