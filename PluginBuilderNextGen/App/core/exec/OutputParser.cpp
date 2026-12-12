// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "OutputParser.h"

#include <QRegularExpression>

namespace pb {
namespace {

// EN: "[12/42]" as emitted by UBT while compiling modules.
// FR: "[12/42]" tel qu'emis par UBT pendant la compilation des modules.
const QRegularExpression &progressRe()
{
    static const QRegularExpression re(QStringLiteral(R"(\[\s*(\d+)\s*/\s*(\d+)\s*\])"));
    return re;
}

// EN: MSVC: C:\path\file.cpp(120): error C2065: 'x': undeclared identifier
//     MSVC: C:\path\file.cpp(120,5): warning C4100: unreferenced parameter
// FR: MSVC : C:\path\file.cpp(120) : error C2065: 'x': undeclared identifier
//     MSVC : C:\path\file.cpp(120,5) : warning C4100: unreferenced parameter
const QRegularExpression &msvcDiagRe()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(.+?)\((\d+)(?:,(\d+))?\)\s*:\s*(error|warning)\b[^:]*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

// EN: Clang/GCC: /path/file.cpp:120:5: error: message
// FR: Clang/GCC : /path/file.cpp:120:5: error: message
const QRegularExpression &clangDiagRe()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(.+?):(\d+):(\d+):\s*(error|warning)\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

} // namespace

/*!
 * \brief EN: Parses UBT's `[current/total]` compilation counter.
 *        FR: Analyse le compteur de compilation `[current/total]` d'UBT.
 *
 * EN: Integer arithmetic in 64 bits avoids overflow on huge verdict counts
 *     before the final clamp. Anything malformed is rejected, so a log line
 *     containing brackets for another reason cannot move the bar.
 *
 * FR: L'arithmetique entiere en 64 bits evite tout debordement sur de gros
 *     compteurs avant le bornage final. Tout ce qui est malforme est rejete,
 *     pour qu'une ligne contenant des crochets pour une autre raison ne puisse
 *     pas deplacer la barre.
 *
 * \param line EN: Raw output line. / FR: Ligne de sortie brute.
 * \return EN: Percentage 0-100, or nullopt. / FR: Pourcentage 0-100, ou nullopt.
 */
std::optional<int> OutputParser::parseProgress(const QString &line)
{
    const auto m = progressRe().match(line);
    if (!m.hasMatch())
        return std::nullopt;

    bool okCurrent = false, okTotal = false;
    const int current = m.captured(1).toInt(&okCurrent);
    const int total   = m.captured(2).toInt(&okTotal);

    if (!okCurrent || !okTotal || total <= 0)
        return std::nullopt;

    return qBound(0, static_cast<int>(qint64(current) * 100 / total), 100);
}

/*!
 * \brief EN: Classifies a line by what it says, not by the stream it came on.
 *        FR: Classe une ligne d'apres son contenu, pas d'apres le flux d'ou elle vient.
 *
 * EN: Success is checked first because a summary line can contain both
 *     "Build successful" and other words. Then MSVC/Clang codes, then UAT's
 *     own summary. The AutomationTool line gets a dedicated check because
 *     "exitcode=0" appears in both success and failure summaries.
 *
 * FR: Le succes est teste en premier car une ligne de resume peut contenir a
 *     la fois "Build successful" et d'autres mots. Viennent ensuite les codes
 *     MSVC/Clang, puis le resume propre a UAT. La ligne AutomationTool a un
 *     test dedie car "exitcode=0" apparait dans les resumes de succes comme
 *     d'echec.
 *
 * \param line EN: Raw output line. / FR: Ligne de sortie brute.
 * \return EN: Classified severity. / FR: Severite classee.
 */
LogLevel OutputParser::parseLevel(const QString &line)
{
    if (isSuccessMarker(line))
        return LogLevel::Success;

    const QString lower = line.toLower();

    // EN: Compiler diagnostics: "error C2065:", "error:", "ERROR:"
    // FR: Diagnostics compilateur : "error C2065:", "error:", "ERROR:"
    if (lower.contains(QLatin1String("error:")) ||
        lower.contains(QRegularExpression(QStringLiteral(R"(\berror\s+[a-z]+\d+\b)"))))
        return LogLevel::Error;

    if (lower.contains(QLatin1String("warning:")) ||
        lower.contains(QRegularExpression(QStringLiteral(R"(\bwarning\s+[a-z]+\d+\b)"))))
        return LogLevel::Warning;

    // EN: UAT's own failure summary lines.
    // FR: Les lignes de resume d'echec propres a UAT.
    if (lower.contains(QLatin1String("automationtool exiting with exitcode=")) &&
        !lower.contains(QLatin1String("exitcode=0")))
        return LogLevel::Error;

    if (lower.contains(QLatin1String("build failed")))
        return LogLevel::Error;

    return LogLevel::Info;
}

/*!
 * \brief EN: Extracts file, line, column, severity and message from a diagnostic.
 *        FR: Extrait fichier, ligne, colonne, severite et message d'un diagnostic.
 *
 * EN: Clang is tried before MSVC because the MSVC pattern is greedier about
 *     the path and would otherwise swallow `file.cpp:120:5` lines. The shared
 *     lambda indexes captures consistently: group 4 is the severity, group 5
 *     the message, in both patterns.
 *
 * FR: Clang est teste avant MSVC car le motif MSVC est plus gourmand sur le
 *     chemin et avalerait sinon les lignes `file.cpp:120:5`. La lambda commune
 *     indexe les captures de facon identique : le groupe 4 est la severite, le
 *     groupe 5 le message, dans les deux motifs.
 *
 * \param line EN: Raw compiler output line. / FR: Ligne de sortie compilateur brute.
 * \return EN: Parsed diagnostic, or nullopt for a non-diagnostic line.
 *         FR: Diagnostic analyse, ou nullopt pour une ligne non diagnostique.
 */
std::optional<OutputParser::Diagnostic> OutputParser::parseDiagnostic(const QString &line)
{
    auto fromMatch = [](const QRegularExpressionMatch &m, bool hasColumnGroup)
        -> Diagnostic
    {
        Diagnostic d;
        d.file    = m.captured(1).trimmed();
        d.line    = m.captured(2).toInt();
        d.column  = hasColumnGroup ? m.captured(3).toInt() : 0;
        d.level   = m.captured(4).compare(QLatin1String("warning"), Qt::CaseInsensitive) == 0
                        ? LogLevel::Warning : LogLevel::Error;
        d.message = m.captured(5).trimmed();
        return d;
    };

    if (const auto m = clangDiagRe().match(line); m.hasMatch())
        return fromMatch(m, true);

    if (const auto m = msvcDiagRe().match(line); m.hasMatch())
        return fromMatch(m, true);

    return std::nullopt;
}

/*!
 * \brief EN: Recognises the one contention that is worth retrying.
 *        FR: Reconnait la seule contention qui merite un retry.
 *
 * EN: Deliberately narrow: only a lock on the shared BuildRules directory.
 *     Widening this to any "used by another process" would silently retry a
 *     genuine problem -- an antivirus holding a DLL, or the user's own editor
 *     keeping the plugin open -- and turn a clear failure into a slow one.
 *
 * FR: Volontairement etroit : uniquement un verrou sur le dossier BuildRules
 *     partage. Elargir a tout "used by another process" rejouerait
 *     silencieusement un vrai probleme -- un antivirus tenant une DLL, ou
 *     l'editeur de l'utilisateur gardant le plugin ouvert -- et transformerait
 *     un echec clair en echec lent.
 *
 * \param line EN: Raw output line. / FR: Ligne de sortie brute.
 * \return EN: True when both the folder and the lock phrase are present.
 *         FR: Vrai quand le dossier et la phrase de verrou sont tous deux presents.
 */
bool OutputParser::isRetryableContention(const QString &line)
{
    // EN: Deliberately narrow: only a lock on the shared BuildRules directory.
    //     Widening this to any "used by another process" would silently retry a
    //     genuine problem -- an antivirus holding a DLL, or the user's own editor
    //     keeping the plugin open -- and turn a clear failure into a slow one.
    // FR: Volontairement etroit : uniquement un verrou sur le dossier BuildRules
    //     partage. Elargir a tout "used by another process" rejouerait
    //     silencieusement un vrai probleme -- un antivirus tenant une DLL, ou
    //     l'editeur de l'utilisateur gardant le plugin ouvert -- et
    //     transformerait un echec clair en echec lent.
    return line.contains(QLatin1String("BuildRules"))
        && line.contains(QLatin1String("being used by another process"));
}

/*!
 * \brief EN: Detects a success summary in a line.
 *        FR: Detecte un resume de succes dans une ligne.
 *
 * EN: Only used for severity/colouring; the authoritative success signal is
 *     still the process exit code.
 *
 * FR: Sert uniquement a la severite et a la coloration ; le signal de succes
 *     qui fait foi reste le code de sortie du processus.
 *
 * \param line EN: Raw output line. / FR: Ligne de sortie brute.
 * \return EN: True for a recognised success phrase. / FR: Vrai pour une phrase de succes reconnue.
 */
bool OutputParser::isSuccessMarker(const QString &line)
{
    const QString lower = line.toLower();
    return lower.contains(QLatin1String("build successful"))
        || lower.contains(QLatin1String("plugin built successfully"))
        || lower.contains(QLatin1String("automationtool exiting with exitcode=0"));
}

} // namespace pb
