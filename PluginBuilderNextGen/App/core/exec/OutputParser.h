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
     * \brief EN: A compiler diagnostic recovered from a UAT line.
     *        FR: Un diagnostic de compilateur extrait d'une ligne UAT.
     */
    struct Diagnostic {
        QString  file;              ///< EN: Source file, when the line carried one. / FR: Fichier source, quand la ligne en portait un.
        int      line { 0 };        ///< EN: 1-based line number, 0 when unknown. / FR: Numero de ligne base 1, 0 si inconnu.
        int      column { 0 };      ///< EN: 1-based column, 0 when the compiler omitted it. / FR: Colonne base 1, 0 si le compilateur l'a omise.
        LogLevel level { LogLevel::Error };  ///< EN: Error or Warning, as parsed. / FR: Error ou Warning, tel qu'analyse.
        QString  message;           ///< EN: Human-readable text, without the location prefix. / FR: Texte lisible, sans le prefixe de localisation.
    };

    /*!
     * \brief EN: Extract a 0-100 progress value from a `[current/total]` marker.
     *        FR: Extrait une valeur d'avancement 0-100 d'un marqueur `[current/total]`.
     *
     * EN: A total of zero or an unparsable number yields nullopt rather than a
     *     division by zero or a misleading 0%.
     *
     * FR: Un total nul ou un nombre illisible renvoie nullopt plutot qu'une
     *     division par zero ou un 0 % trompeur.
     *
     * \param line EN: Raw UAT/UBT output line. / FR: Ligne de sortie UAT/UBT brute.
     * \return EN: std::nullopt when the line carries no progress information.
     *         FR: std::nullopt quand la ligne ne porte pas d'information d'avancement.
     */
    static std::optional<int> parseProgress(const QString &line);

    /*!
     * \brief EN: Classify a line's severity from its content.
     *        FR: Classe la severite d'une ligne d'apres son contenu.
     *
     * EN: Recognises the MSVC/UBT `error C2065:` and `warning C4100:` forms as
     *     well as UAT's plain `ERROR:` / `Warning:` prefixes.
     *
     * FR: Reconnait les formes MSVC/UBT `error C2065:` et `warning C4100:`
     *     ainsi que les prefixes simples `ERROR:` / `Warning:` d'UAT.
     *
     * \param line EN: Raw output line. / FR: Ligne de sortie brute.
     * \return EN: Success, Error, Warning or Info. / FR: Success, Error, Warning ou Info.
     */
    static LogLevel parseLevel(const QString &line);

    /*!
     * \brief EN: Recover a structured diagnostic from a compiler line.
     *        FR: Reconstruit un diagnostic structure depuis une ligne de compilateur.
     *
     * EN: Handles the MSVC layout `path\file.cpp(120): error C2065: message`
     *     and the Clang/GCC layout `path/file.cpp:120:5: error: message`.
     *
     * FR: Gere la disposition MSVC `path\file.cpp(120): error C2065: message`
     *     et la disposition Clang/GCC `path/file.cpp:120:5: error: message`.
     *
     * \param line EN: Raw output line. / FR: Ligne de sortie brute.
     * \return EN: std::nullopt when the line is not a diagnostic.
     *         FR: std::nullopt quand la ligne n'est pas un diagnostic.
     */
    static std::optional<Diagnostic> parseDiagnostic(const QString &line);

    /*!
     * \brief EN: True when the line marks a successful build completion.
     *        FR: Vrai quand la ligne marque une fin de build reussie.
     *
     * EN: Used only for colouring the log; completion itself is decided by the
     *     process exit code.
     *
     * FR: Sert uniquement a colorer le log ; la completion reelle est decidee
     *     par le code de sortie du processus.
     *
     * \param line EN: Raw output line. / FR: Ligne de sortie brute.
     * \return EN: True for a recognised success marker. / FR: Vrai pour un marqueur de succes reconnu.
     */
    static bool isSuccessMarker(const QString &line);

    /*!
     * \brief EN: True when \a line reports a lost race over a shared build file.
     *        FR: Vrai quand \a line signale une course perdue sur un fichier de build partage.
     *
     * EN: UnrealBuildTool writes its rules assemblies under a single per-user
     *     directory that names neither the engine version nor the build. Builds
     *     running side by side collide there, and the loser reports the file as
     *     being used by another process. The build is not broken; it was unlucky.
     *
     * FR: UnrealBuildTool ecrit ses assemblies de regles dans un unique dossier
     *     par utilisateur qui ne nomme ni la version d'engine ni le build. Les
     *     builds simultanes s'y heurtent, et le perdant rapporte le fichier
     *     comme utilise par un autre processus. Le build n'est pas casse, il a
     *     manque de chance.
     *
     * \param line EN: Raw output line. / FR: Ligne de sortie brute.
     * \return EN: True when the scheduler should replay the task.
     *         FR: Vrai quand l'ordonnanceur doit rejouer la tache.
     */
    static bool isRetryableContention(const QString &line);
};

} // namespace pb
