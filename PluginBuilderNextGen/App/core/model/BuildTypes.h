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
 * \brief EN: Lifecycle state of a whole build job.
 *        FR: Etat du cycle de vie d'un job de build complet.
 *
 * EN: A job owns N tasks (one per Unreal Engine version). Its status is
 *     derived from its tasks by JobExecution, never set directly by a task
 *     callback. That distinction is what prevents a multi-target job from
 *     being reported "done" as soon as its first target completes.
 *
 * FR: Un job possede N taches (une par version d'Unreal Engine). Son statut
 *     est derive de ses taches par JobExecution, jamais ecrit directement par
 *     le callback d'une tache. C'est cette distinction qui empeche un job
 *     multi-cibles d'etre annonce "done" des que sa premiere cible finit.
 */
enum class JobStatus {
    Queued,          ///< EN: Waiting in the queue, no task started yet. / FR: En attente dans la file, aucune tache demarree.
    Running,         ///< EN: At least one task is currently executing. / FR: Au moins une tache s'execute actuellement.
    Succeeded,       ///< EN: Every task completed successfully. / FR: Toutes les taches ont reussi.
    Failed,          ///< EN: Every task failed. / FR: Toutes les taches ont echoue.
    Cancelled,       ///< EN: Cancelled by the user before completion. / FR: Annule par l'utilisateur avant la fin.
    PartiallyFailed  ///< EN: Mixed outcome: some targets built, others did not. / FR: Resultat mixte : certaines cibles construites, d'autres non.
};

/*!
 * \brief EN: Lifecycle state of a single build task (one job x one UE version).
 *        FR: Etat du cycle de vie d'une tache de build (un job x une version UE).
 */
enum class TaskStatus {
    Pending,    ///< EN: Queued in the scheduler, not started. / FR: En file dans l'ordonnanceur, pas demarree.
    Running,    ///< EN: UAT process is alive. / FR: Le processus UAT est vivant.
    Succeeded,  ///< EN: Exit code 0 and post-build pipeline succeeded. / FR: Code de sortie 0 et pipeline post-build reussi.
    Failed,     ///< EN: Non-zero exit code, or the process could not start. / FR: Code de sortie non nul, ou processus impossible a demarrer.
    Cancelled   ///< EN: Cancellation was requested before the task finished. / FR: Une annulation a ete demandee avant la fin de la tache.
};

/*!
 * \brief EN: Scheduling priority. Higher values are dequeued first.
 *        FR: Priorite d'ordonnancement. Les valeurs hautes sortent en premier.
 *
 * EN: Ordering is a *stable* sort, so two jobs with the same priority keep
 *     their insertion order (FIFO). Priority never preempts a running task.
 *
 * FR: Le tri est *stable*, donc deux jobs de meme priorite conservent leur
 *     ordre d'insertion (FIFO). La priorite ne preempte jamais une tache en
 *     cours.
 */
enum class Priority {
    Normal = 0,  ///< EN: Default priority. / FR: Priorite par defaut.
    High   = 1,  ///< EN: Ahead of Normal tasks, behind Urgent ones. / FR: Avant les taches Normal, derriere les Urgent.
    Urgent = 2   ///< EN: Highest priority; dequeued before every other task. / FR: Priorite la plus haute ; sortie avant toute autre tache.
};

/*!
 * \brief EN: Build configuration passed through to UAT.
 *        FR: Configuration de build transmise a UAT.
 */
enum class BuildProfile {
    Production, ///< EN: Packaged for distribution (adds -Rocket). / FR: Package pour la distribution (ajoute -Rocket).
    Debug       ///< EN: Local iteration build (omits -Rocket). / FR: Build d'iteration locale (omet -Rocket).
};

/*!
 * \brief EN: Severity of a parsed UAT output line.
 *        FR: Severite d'une ligne de sortie UAT analysee.
 */
enum class LogLevel {
    Info,     ///< EN: Informational line, no action needed. / FR: Ligne informative, aucune action requise.
    Warning,  ///< EN: Something suspicious, but the build can continue. / FR: Quelque chose de suspect, mais le build peut continuer.
    Error,    ///< EN: The line reports a failure. / FR: La ligne signale un echec.
    Success   ///< EN: The line reports a successful completion. / FR: La ligne signale une reussite.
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

/*!
 * \brief EN: Canonical, stable string key for an enum value.
 *        FR: Cle de chaine canonique et stable pour une valeur d'enum.
 *
 * EN: One overload per enum. The returned key is exactly what jobs.json
 *     stores and what the QML models compare against, so these strings are a
 *     persistence contract: do not rename them without a migration.
 *
 * FR: Une surcharge par enum. La cle renvoyee est exactement ce que jobs.json
 *     stocke et ce que les modeles QML comparent : ces chaines sont un contrat
 *     de persistance, ne pas les renommer sans migration.
 *
 * \param v EN: Value to convert. / FR: Valeur a convertir.
 * \return EN: The stable key; an empty-free default when \a v is out of range.
 *         FR: La cle stable ; une valeur par defaut quand \a v est hors plage.
 */
QString    toKey(JobStatus v);
QString    toKey(TaskStatus v);
QString    toKey(Priority v);
QString    toKey(BuildProfile v);
QString    toKey(LogLevel v);

/*!
 * \brief EN: Parse a string key back into its enum value.
 *        FR: Reconvertit une cle de chaine en valeur d'enum.
 *
 * EN: Parsing is total: an unknown or misspelled key yields \a fallback
 *     instead of an undefined state, so corrupted or older jobs.json data
 *     can never put the UI into an impossible state.
 *
 * FR: L'analyse est totale : une cle inconnue ou mal orthographiee renvoie
 *     \a fallback au lieu d'un etat indefini, de sorte que des donnees
 *     jobs.json anciennes ou corrompues ne peuvent jamais placer l'UI dans un
 *     etat impossible.
 *
 * \param v EN: Key read from jobs.json or QML. / FR: Cle lue depuis jobs.json ou QML.
 * \param fallback EN: Value returned when the key is not recognised.
 *                 FR: Valeur renvoyee quand la cle n'est pas reconnue.
 * \return EN: The matching enum value, or \a fallback. / FR: La valeur d'enum correspondante, ou \a fallback.
 */
JobStatus    jobStatusFromKey   (const QString &v, JobStatus    fallback = JobStatus::Queued);
TaskStatus   taskStatusFromKey  (const QString &v, TaskStatus   fallback = TaskStatus::Pending);
Priority     priorityFromKey    (const QString &v, Priority     fallback = Priority::Normal);
BuildProfile buildProfileFromKey(const QString &v, BuildProfile fallback = BuildProfile::Production);
LogLevel     logLevelFromKey    (const QString &v, LogLevel     fallback = LogLevel::Info);

/*!
 * \brief EN: Post-build packaging options.
 *        FR: Options de packaging apres build.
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
    bool fabPreset         { true };   ///< EN: UI convenience preset; selects the three steps below. / FR: Preset d'interface ; selectionne les trois etapes ci-dessous.
    bool zip               { true };   ///< EN: Archive the package, then drop the folder. / FR: Archive le package, puis supprime le dossier.
    bool cleanIntermediate { true };   ///< EN: Delete Intermediate/ from the package. / FR: Supprime Intermediate/ du package.
    bool cleanBinaries     { false };  ///< EN: Delete Binaries/ from the package. / FR: Supprime Binaries/ du package.
    bool validate          { true };   ///< EN: Validate the .uplugin before building. / FR: Valide le .uplugin avant de construire.

    /// EN: Intermediate/ is removed when the box is ticked, and only then.
    /// FR: Intermediate/ est supprime quand la case est cochee, et seulement alors.
    bool effectiveCleanIntermediate() const { return cleanIntermediate; }
    /// EN: Binaries/ is removed when the box is ticked, and only then.
    /// FR: Binaries/ est supprime quand la case est cochee, et seulement alors.
    bool effectiveCleanBinaries()     const { return cleanBinaries; }
    /// EN: The package is archived when the box is ticked, and only then.
    /// FR: Le package est archive quand la case est cochee, et seulement alors.
    bool effectiveZip()               const { return zip; }

    /*!
     * \brief EN: Field-wise equality, used to detect unsaved changes.
     *        FR: Egalite champ par champ, utilisee pour detecter les modifications non enregistrees.
     * \param o EN: Other options to compare with. / FR: Autres options a comparer.
     * \return EN: True when every flag is equal. / FR: Vrai si tous les drapeaux sont egaux.
     */
    bool operator==(const PackagingOptions &o) const
    {
        return fabPreset         == o.fabPreset
            && zip               == o.zip
            && cleanIntermediate == o.cleanIntermediate
            && cleanBinaries     == o.cleanBinaries
            && validate          == o.validate;
    }
    /// EN: Negation of operator==. / FR: Negation de operator==.
    bool operator!=(const PackagingOptions &o) const { return !(*this == o); }
};

} // namespace pb
