// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "BuildTypes.h"

namespace pb {

// ── JobStatus ─────────────────────────────────────────────────────────────
/*!
 * \brief EN: Key for a job status.
 *        FR: Cle pour un statut de job.
 *
 * EN: The keys are the historical UI strings ("building", "done",
 *     "partial"), not the enum names, because jobs.json written by earlier
 *     versions must stay readable.
 *
 * FR: Les cles sont les chaines historiques de l'UI ("building", "done",
 *     "partial"), pas les noms d'enum, car les jobs.json ecrits par les
 *     versions precedentes doivent rester lisibles.
 *
 * \param v EN: Status to encode. / FR: Statut a encoder.
 * \return EN: Stable key; "queued" when \a v is out of range.
 *         FR: Cle stable ; "queued" quand \a v est hors plage.
 */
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

/*!
 * \brief EN: Decode a job status key.
 *        FR: Decode une cle de statut de job.
 * \param v EN: Key read from jobs.json. / FR: Cle lue depuis jobs.json.
 * \param fallback EN: Returned for an unknown key. / FR: Renvoyee pour une cle inconnue.
 * \return EN: Decoded status, or \a fallback. / FR: Statut decode, ou \a fallback.
 */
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
/*!
 * \brief EN: Key for a task status.
 *        FR: Cle pour un statut de tache.
 * \param v EN: Status to encode. / FR: Statut a encoder.
 * \return EN: Stable key; "pending" when \a v is out of range.
 *         FR: Cle stable ; "pending" quand \a v est hors plage.
 */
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

/*!
 * \brief EN: Decode a task status key.
 *        FR: Decode une cle de statut de tache.
 * \param v EN: Key read from jobs.json. / FR: Cle lue depuis jobs.json.
 * \param fallback EN: Returned for an unknown key. / FR: Renvoyee pour une cle inconnue.
 * \return EN: Decoded status, or \a fallback. / FR: Statut decode, ou \a fallback.
 */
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
/*!
 * \brief EN: Key for a scheduling priority ("Normal", "High", "Urgent").
 *        FR: Cle pour une priorite d'ordonnancement ("Normal", "High", "Urgent").
 * \param v EN: Priority to encode. / FR: Priorite a encoder.
 * \return EN: Capitalised key; "Normal" when \a v is out of range.
 *         FR: Cle capitalisee ; "Normal" quand \a v est hors plage.
 */
QString toKey(Priority v)
{
    switch (v) {
    case Priority::Normal: return QStringLiteral("Normal");
    case Priority::High:   return QStringLiteral("High");
    case Priority::Urgent: return QStringLiteral("Urgent");
    }
    return QStringLiteral("Normal");
}

/*!
 * \brief EN: Decode a priority key, case-insensitively.
 *        FR: Decode une cle de priorite, sans tenir compte de la casse.
 * \param v EN: Key to decode. / FR: Cle a decoder.
 * \param fallback EN: Returned for an unknown key. / FR: Renvoyee pour une cle inconnue.
 * \return EN: Decoded priority, or \a fallback. / FR: Priorite decodee, ou \a fallback.
 */
Priority priorityFromKey(const QString &v, Priority fallback)
{
    if (v.compare(QLatin1String("normal"), Qt::CaseInsensitive) == 0) return Priority::Normal;
    if (v.compare(QLatin1String("high"),   Qt::CaseInsensitive) == 0) return Priority::High;
    if (v.compare(QLatin1String("urgent"), Qt::CaseInsensitive) == 0) return Priority::Urgent;
    return fallback;
}

// ── BuildProfile ──────────────────────────────────────────────────────────
/*!
 * \brief EN: Key for a build profile ("Debug" or "Production").
 *        FR: Cle pour un profil de build ("Debug" ou "Production").
 * \param v EN: Profile to encode. / FR: Profil a encoder.
 * \return EN: "Debug" or "Production". / FR: "Debug" ou "Production".
 */
QString toKey(BuildProfile v)
{
    return v == BuildProfile::Debug ? QStringLiteral("Debug")
                                    : QStringLiteral("Production");
}

/*!
 * \brief EN: Decode a build profile key, case-insensitively.
 *        FR: Decode une cle de profil de build, sans tenir compte de la casse.
 * \param v EN: Key to decode. / FR: Cle a decoder.
 * \param fallback EN: Returned for an unknown key. / FR: Renvoyee pour une cle inconnue.
 * \return EN: Decoded profile, or \a fallback. / FR: Profil decode, ou \a fallback.
 */
BuildProfile buildProfileFromKey(const QString &v, BuildProfile fallback)
{
    if (v.compare(QLatin1String("debug"),      Qt::CaseInsensitive) == 0) return BuildProfile::Debug;
    if (v.compare(QLatin1String("production"), Qt::CaseInsensitive) == 0) return BuildProfile::Production;
    return fallback;
}

// ── LogLevel ──────────────────────────────────────────────────────────────
/*!
 * \brief EN: Key for a log severity ("INFO", "WARN", "ERROR", "SUCCESS").
 *        FR: Cle pour une severite de log ("INFO", "WARN", "ERROR", "SUCCESS").
 * \param v EN: Severity to encode. / FR: Severite a encoder.
 * \return EN: Uppercase key; "INFO" when \a v is out of range.
 *         FR: Cle en majuscules ; "INFO" quand \a v est hors plage.
 */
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

/*!
 * \brief EN: Decode a log severity key, case-insensitively.
 *        FR: Decode une cle de severite de log, sans tenir compte de la casse.
 *
 * EN: Both "warn" and "warning" are accepted, since UAT and UBT do not agree
 *     on the spelling of that token.
 *
 * FR: "warn" et "warning" sont acceptes, car UAT et UBT ne s'accordent pas
 *     sur l'orthographe de ce jeton.
 *
 * \param v EN: Key to decode. / FR: Cle a decoder.
 * \param fallback EN: Returned for an unknown key. / FR: Renvoyee pour une cle inconnue.
 * \return EN: Decoded severity, or \a fallback. / FR: Severite decodee, ou \a fallback.
 */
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
