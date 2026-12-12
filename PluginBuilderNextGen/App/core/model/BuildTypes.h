// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QStringList>

/*!
 * \file BuildTypes.h
 * \brief Shared enumerations and value types for the build core.
 *
 * EN: The core layer speaks in enums; the QML boundary speaks in strings.
 *     The `to*String()` / `*FromString()` helpers are the only conversion
 *     point, so a typo in QML can never silently become a valid state.
 *
 * FR: La couche core raisonne en enums ; la frontiere QML parle en chaines.
 *     Les helpers `to*String()` / `*FromString()` sont l'unique point de
 *     conversion, ce qui evite qu'une faute de frappe cote QML devienne
 *     silencieusement un etat valide.
 */

namespace pb {

/*!
 * \brief Lifecycle state of a whole build job.
 *
 * A job owns N tasks (one per Unreal Engine version). Its status is derived
 * from its tasks by JobExecution, never set directly by a task callback.
 * That distinction is what prevents a multi-target job from being reported
 * "done" as soon as its first target completes.
 */
enum class JobStatus {
    Queued,          //!< Waiting in the queue, no task started yet.
    Running,         //!< At least one task is currently executing.
    Succeeded,       //!< Every task completed successfully.
    Failed,          //!< Every task failed.
    Cancelled,       //!< Cancelled by the user before completion.
    PartiallyFailed  //!< Mixed outcome: some targets built, others did not.
};

/*!
 * \brief Lifecycle state of a single build task (one job x one UE version).
 */
enum class TaskStatus {
    Pending,    //!< Queued in the scheduler, not started.
    Running,    //!< UAT process is alive.
    Succeeded,  //!< Exit code 0 and post-build pipeline succeeded.
    Failed,     //!< Non-zero exit code, or the process could not start.
    Cancelled   //!< Cancellation was requested before the task finished.
};

/*!
 * \brief Scheduling priority. Higher values are dequeued first.
 *
 * Ordering is a *stable* sort, so two jobs with the same priority keep their
 * insertion order (FIFO). Priority never preempts a running task.
 */
enum class Priority {
    Normal = 0,
    High   = 1,
    Urgent = 2
};

/*!
 * \brief Build configuration passed through to UAT.
 */
enum class BuildProfile {
    Production, //!< Packaged for distribution (adds -Rocket).
    Debug       //!< Local iteration build (omits -Rocket).
};

/*!
 * \brief Severity of a parsed UAT output line.
 */
enum class LogLevel {
    Info,
    Warning,
    Error,
    Success
};

// ── Enum <-> QString ──────────────────────────────────────────────────────
//
// EN: Named `toKey` / `*FromKey` rather than `toString` / `fromString` on
//     purpose. QTest resolves its own value formatter through argument
//     dependent lookup, so a free `pb::toString(SomeEnum)` returning QString
//     would be picked up by QCOMPARE and fail to compile against the `char *`
//     it expects. "Key" is also the more accurate word: these are the stable
//     strings written to jobs.json and read by the QML models.
//
// FR: Nommes `toKey` / `*FromKey` plutot que `toString` / `fromString` a
//     dessein. QTest resout son formateur de valeurs par recherche dependante
//     des arguments : un `pb::toString(UnEnum)` renvoyant un QString serait
//     donc capte par QCOMPARE et ne compilerait pas face au `char *` attendu.
//     "Key" est aussi le terme juste : ce sont les chaines stables ecrites
//     dans jobs.json et lues par les modeles QML.

QString    toKey(JobStatus v);
QString    toKey(TaskStatus v);
QString    toKey(Priority v);
QString    toKey(BuildProfile v);
QString    toKey(LogLevel v);

JobStatus    jobStatusFromKey   (const QString &v, JobStatus    fallback = JobStatus::Queued);
TaskStatus   taskStatusFromKey  (const QString &v, TaskStatus   fallback = TaskStatus::Pending);
Priority     priorityFromKey    (const QString &v, Priority     fallback = Priority::Normal);
BuildProfile buildProfileFromKey(const QString &v, BuildProfile fallback = BuildProfile::Production);
LogLevel     logLevelFromKey    (const QString &v, LogLevel     fallback = LogLevel::Info);

/*!
 * \brief Post-build packaging options.
 *
 * EN: `fabPreset` mirrors the single "Prepare build for Fab distribution"
 *     checkbox of the legacy application, whose code path was:
 *     delete Intermediate/, delete Binaries/, zip, delete the source folder.
 *     Here that behaviour is decomposed into individual toggles.
 *
 *     The preset used to force the three it implies, which made the
 *     individual checkboxes lie: unticking "Delete Binaries folder" changed
 *     nothing while "Prepare for FAB" stayed on, and the user got a
 *     source-only archive they had explicitly asked to keep binaries in.
 *
 *     Ticking the preset now ticks those boxes in the interface instead, so
 *     what is shown is what happens and any of them can be untTicked
 *     afterwards. Every flag here is read as-is by the pipeline.
 *
 * FR: `fabPreset` reprend l'unique case "Prepare build for Fab distribution"
 *     du logiciel legacy, dont le code faisait : suppression de Intermediate/,
 *     suppression de Binaries/, zip, puis suppression du dossier source.
 *     Ce comportement est ici decompose en options individuelles.
 *
 *     Le preset forcait auparavant les trois qu'il implique, ce qui faisait
 *     mentir les cases individuelles : decocher "Delete Binaries folder" ne
 *     changeait rien tant que "Prepare for FAB" restait coche, et
 *     l'utilisateur obtenait une archive sans binaires alors qu'il avait
 *     explicitement demande a les garder.
 *
 *     Cocher le preset coche desormais ces cases dans l'interface, de sorte
 *     que ce qui est affiche est ce qui se produit, et que chacune reste
 *     decochable. Chaque drapeau est ici lu tel quel par le pipeline.
 */
struct PackagingOptions
{
    bool fabPreset         { true };   //!< Force the three FAB steps below.
    bool zip               { true };   //!< Archive the package, then drop the folder.
    bool cleanIntermediate { true };   //!< Delete Intermediate/ from the package.
    bool cleanBinaries     { false };  //!< Delete Binaries/ from the package.
    bool validate          { true };   //!< Validate the .uplugin before building.

    //! Intermediate/ is removed when the box is ticked, and only then.
    bool effectiveCleanIntermediate() const { return cleanIntermediate; }
    //! Binaries/ is removed when the box is ticked, and only then.
    bool effectiveCleanBinaries()     const { return cleanBinaries; }
    //! The package is archived when the box is ticked, and only then.
    bool effectiveZip()               const { return zip; }

    bool operator==(const PackagingOptions &o) const
    {
        return fabPreset         == o.fabPreset
            && zip               == o.zip
            && cleanIntermediate == o.cleanIntermediate
            && cleanBinaries     == o.cleanBinaries
            && validate          == o.validate;
    }
    bool operator!=(const PackagingOptions &o) const { return !(*this == o); }
};

} // namespace pb
