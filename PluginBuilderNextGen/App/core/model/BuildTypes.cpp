// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "BuildTypes.h"

namespace pb {

// ── JobStatus ─────────────────────────────────────────────────────────────
QString toKey(JobStatus v)
{
    switch (v) {
    case JobStatus::Queued:         return QStringLiteral("queued");
    case JobStatus::Running:        return QStringLiteral("building");
    case JobStatus::Succeeded:      return QStringLiteral("done");
    case JobStatus::Failed:         return QStringLiteral("failed");
    case JobStatus::Cancelled:      return QStringLiteral("cancelled");
    case JobStatus::PartiallyFailed:return QStringLiteral("partial");
    }
    return QStringLiteral("queued");
}

JobStatus jobStatusFromKey(const QString &v, JobStatus fallback)
{
    if (v == QLatin1String("queued"))    return JobStatus::Queued;
    if (v == QLatin1String("building"))  return JobStatus::Running;
    if (v == QLatin1String("done"))      return JobStatus::Succeeded;
    if (v == QLatin1String("failed"))    return JobStatus::Failed;
    if (v == QLatin1String("cancelled")) return JobStatus::Cancelled;
    if (v == QLatin1String("partial"))   return JobStatus::PartiallyFailed;
    return fallback;
}

// ── TaskStatus ────────────────────────────────────────────────────────────
QString toKey(TaskStatus v)
{
    switch (v) {
    case TaskStatus::Pending:   return QStringLiteral("pending");
    case TaskStatus::Running:   return QStringLiteral("running");
    case TaskStatus::Succeeded: return QStringLiteral("succeeded");
    case TaskStatus::Failed:    return QStringLiteral("failed");
    case TaskStatus::Cancelled: return QStringLiteral("cancelled");
    }
    return QStringLiteral("pending");
}

TaskStatus taskStatusFromKey(const QString &v, TaskStatus fallback)
{
    if (v == QLatin1String("pending"))   return TaskStatus::Pending;
    if (v == QLatin1String("running"))   return TaskStatus::Running;
    if (v == QLatin1String("succeeded")) return TaskStatus::Succeeded;
    if (v == QLatin1String("failed"))    return TaskStatus::Failed;
    if (v == QLatin1String("cancelled")) return TaskStatus::Cancelled;
    return fallback;
}

// ── Priority ──────────────────────────────────────────────────────────────
QString toKey(Priority v)
{
    switch (v) {
    case Priority::Normal: return QStringLiteral("Normal");
    case Priority::High:   return QStringLiteral("High");
    case Priority::Urgent: return QStringLiteral("Urgent");
    }
    return QStringLiteral("Normal");
}

Priority priorityFromKey(const QString &v, Priority fallback)
{
    if (v.compare(QLatin1String("normal"), Qt::CaseInsensitive) == 0) return Priority::Normal;
    if (v.compare(QLatin1String("high"),   Qt::CaseInsensitive) == 0) return Priority::High;
    if (v.compare(QLatin1String("urgent"), Qt::CaseInsensitive) == 0) return Priority::Urgent;
    return fallback;
}

// ── BuildProfile ──────────────────────────────────────────────────────────
QString toKey(BuildProfile v)
{
    return v == BuildProfile::Debug ? QStringLiteral("Debug")
                                    : QStringLiteral("Production");
}

BuildProfile buildProfileFromKey(const QString &v, BuildProfile fallback)
{
    if (v.compare(QLatin1String("debug"),      Qt::CaseInsensitive) == 0) return BuildProfile::Debug;
    if (v.compare(QLatin1String("production"), Qt::CaseInsensitive) == 0) return BuildProfile::Production;
    return fallback;
}

// ── LogLevel ──────────────────────────────────────────────────────────────
QString toKey(LogLevel v)
{
    switch (v) {
    case LogLevel::Info:    return QStringLiteral("INFO");
    case LogLevel::Warning: return QStringLiteral("WARN");
    case LogLevel::Error:   return QStringLiteral("ERROR");
    case LogLevel::Success: return QStringLiteral("SUCCESS");
    }
    return QStringLiteral("INFO");
}

LogLevel logLevelFromKey(const QString &v, LogLevel fallback)
{
    if (v.compare(QLatin1String("info"),    Qt::CaseInsensitive) == 0) return LogLevel::Info;
    if (v.compare(QLatin1String("warn"),    Qt::CaseInsensitive) == 0) return LogLevel::Warning;
    if (v.compare(QLatin1String("warning"), Qt::CaseInsensitive) == 0) return LogLevel::Warning;
    if (v.compare(QLatin1String("error"),   Qt::CaseInsensitive) == 0) return LogLevel::Error;
    if (v.compare(QLatin1String("success"), Qt::CaseInsensitive) == 0) return LogLevel::Success;
    return fallback;
}

} // namespace pb
