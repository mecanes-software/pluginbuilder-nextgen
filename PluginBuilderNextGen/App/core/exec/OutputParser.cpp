// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "OutputParser.h"

#include <QRegularExpression>

namespace pb {
namespace {

// "[12/42]" as emitted by UBT while compiling modules.
const QRegularExpression &progressRe()
{
    static const QRegularExpression re(QStringLiteral(R"(\[\s*(\d+)\s*/\s*(\d+)\s*\])"));
    return re;
}

// MSVC:  C:\path\file.cpp(120): error C2065: 'x': undeclared identifier
// MSVC:  C:\path\file.cpp(120,5): warning C4100: unreferenced parameter
const QRegularExpression &msvcDiagRe()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(.+?)\((\d+)(?:,(\d+))?\)\s*:\s*(error|warning)\b[^:]*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

// Clang/GCC:  /path/file.cpp:120:5: error: message
const QRegularExpression &clangDiagRe()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(.+?):(\d+):(\d+):\s*(error|warning)\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

} // namespace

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

LogLevel OutputParser::parseLevel(const QString &line)
{
    if (isSuccessMarker(line))
        return LogLevel::Success;

    const QString lower = line.toLower();

    // Compiler diagnostics: "error C2065:", "error:", "ERROR:"
    if (lower.contains(QLatin1String("error:")) ||
        lower.contains(QRegularExpression(QStringLiteral(R"(\berror\s+[a-z]+\d+\b)"))))
        return LogLevel::Error;

    if (lower.contains(QLatin1String("warning:")) ||
        lower.contains(QRegularExpression(QStringLiteral(R"(\bwarning\s+[a-z]+\d+\b)"))))
        return LogLevel::Warning;

    // UAT's own failure summary lines.
    if (lower.contains(QLatin1String("automationtool exiting with exitcode=")) &&
        !lower.contains(QLatin1String("exitcode=0")))
        return LogLevel::Error;

    if (lower.contains(QLatin1String("build failed")))
        return LogLevel::Error;

    return LogLevel::Info;
}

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

bool OutputParser::isRetryableContention(const QString &line)
{
    // Deliberately narrow: only a lock on the shared BuildRules directory.
    // Widening this to any "used by another process" would silently retry a
    // genuine problem -- an antivirus holding a DLL, or the user's own editor
    // keeping the plugin open -- and turn a clear failure into a slow one.
    return line.contains(QLatin1String("BuildRules"))
        && line.contains(QLatin1String("being used by another process"));
}

bool OutputParser::isSuccessMarker(const QString &line)
{
    const QString lower = line.toLower();
    return lower.contains(QLatin1String("build successful"))
        || lower.contains(QLatin1String("plugin built successfully"))
        || lower.contains(QLatin1String("automationtool exiting with exitcode=0"));
}

} // namespace pb
