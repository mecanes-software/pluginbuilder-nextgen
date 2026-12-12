// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "BuildTypes.h"

namespace pb {

/*!
 * \brief One atomic unit of work: a single plugin built for a single Unreal
 *        Engine version, targeting every selected platform in one UAT call.
 *
 * EN: Granularity matters. UAT's `BuildPlugin` compiles the plugin's shared
 *     modules once and packages *all* platforms passed via
 *     `-TargetPlatforms=Win64+Android` into a single output tree -- which is
 *     also the layout FAB expects (one package per engine version).
 *     Splitting per platform would recompile everything N times and produce
 *     N incompatible packages, so a task is deliberately
 *     (job x UE version), never (job x UE version x platform).
 *
 *     Two tasks of the same job therefore differ only by `ueVersion`, and can
 *     safely run concurrently: they write to distinct staging directories.
 *
 * FR: La granularite est un choix structurant. `BuildPlugin` d'UAT compile
 *     les modules partages du plugin une seule fois et package *toutes* les
 *     plateformes passees via `-TargetPlatforms=Win64+Android` dans une seule
 *     arborescence -- c'est aussi ce que FAB attend (un package par version
 *     d'engine). Decouper par plateforme recompilerait tout N fois pour
 *     produire N packages inexploitables. Une tache est donc
 *     (job x version UE), jamais (job x version UE x plateforme).
 *
 *     Deux taches d'un meme job ne different que par `ueVersion` et peuvent
 *     donc tourner en parallele sans risque : leurs dossiers de staging sont
 *     distincts.
 */
struct BuildTask
{
    // ── Identity ──────────────────────────────────────────────────────────
    QString taskId;      ///< EN: UUID, unique per task. Used to route runner signals. / FR: UUID unique par tache. Sert a router les signaux du runner.
    QString jobId;       ///< EN: UUID of the owning job. / FR: UUID du job proprietaire.
    QString jobName;     ///< EN: Human-readable plugin name, used in output names. / FR: Nom de plugin lisible, utilise dans les noms de sortie.
    QString jobVersion;  ///< EN: Plugin version string, e.g. "1.0.0". / FR: Version du plugin, par exemple "1.0.0".

    // ── Inputs ────────────────────────────────────────────────────────────
    QString     pluginPath;  ///< EN: Absolute path to the .uplugin file. / FR: Chemin absolu du fichier .uplugin.
    QString     outputRoot;  ///< EN: Directory the finished package is delivered to. / FR: Dossier dans lequel le package fini est livre.
    QString     ueVersion;   ///< EN: Unreal Engine version label, e.g. "5.4". / FR: Libelle de version d'Unreal Engine, par exemple "5.4".
    QString     enginePath;  ///< EN: Root of the UE installation (contains Engine/). / FR: Racine de l'installation UE (contient Engine/).
    QStringList platforms;   ///< EN: All target platforms, joined with '+' for UAT. / FR: Toutes les plateformes cibles, jointes par '+' pour UAT.

    // ── Behaviour ─────────────────────────────────────────────────────────
    BuildProfile     profile { BuildProfile::Production };  ///< EN: Which UAT variant to invoke. / FR: Variante d'UAT a invoquer.
    PackagingOptions options;                               ///< EN: Post-build packaging choices. / FR: Choix de packaging apres build.
    Priority         priority { Priority::Normal };         ///< EN: Dequeue order; never preempts a running task. / FR: Ordre de depilement ; ne preempte jamais une tache en cours.

    /*!
     * \brief EN: Base name shared by the package directory and its archive.
     *        FR: Nom de base partage par le dossier du package et son archive.
     *
     * EN: Mirrors the legacy naming convention: `EOSAuth_UE5.4_v1.0`.
     *
     * FR: Reprend la convention de nommage legacy : `EOSAuth_UE5.4_v1.0`.
     *
     * \return EN: "<Name>_UE<Version>[_v<PluginVersion>]".
     *         FR: "<Nom>_UE<Version>[_v<VersionPlugin>]".
     */
    QString packageName() const;

    /*!
     * \brief EN: Directory UAT is asked to write into, before post-processing.
     *        FR: Dossier dans lequel UAT ecrit, avant le post-traitement.
     *
     * EN: Always distinct between two concurrent tasks, since it embeds the
     *     engine version. This is what makes parallel execution safe without
     *     any locking.
     *
     * FR: Toujours distinct entre deux taches concurrentes, puisqu'il contient
     *     la version d'engine. C'est ce qui rend l'execution parallele sure
     *     sans aucun verrou.
     *
     * \return EN: Absolute staging path inside `outputRoot`.
     *         FR: Chemin de staging absolu dans `outputRoot`.
     */
    QString stagingDir() const;

    /// EN: True when the task carries enough information to be executed at all.
    /// FR: Vrai quand la tache porte assez d'informations pour etre executee.
    bool isValid() const;

    /*!
     * \brief EN: Identifies the resource this task needs exclusive access to.
     *        FR: Identifie la ressource a laquelle cette tache demande un acces exclusif.
     *
     * EN: AutomationTool guards itself with a named mutex derived from the
     *     path of its own AutomationTool.dll -- see ProcessSingleton.cs in the
     *     engine sources. Two UAT runs from the *same* engine installation
     *     therefore collide, and the second one dies immediately with
     *     "A conflicting instance of AutomationTool is already running".
     *
     *     The mutex is per installation, not global, so builds on different
     *     engine versions genuinely run side by side. The scheduler uses this
     *     key to never start two tasks that would fight over the same engine.
     *
     * FR: AutomationTool se protege par un mutex nomme derive du chemin de son
     *     propre AutomationTool.dll -- voir ProcessSingleton.cs dans les
     *     sources de l engine. Deux executions d UAT depuis la *meme*
     *     installation entrent donc en collision, et la seconde meurt
     *     immediatement sur "A conflicting instance of AutomationTool is
     *     already running".
     *
     *     Le mutex est par installation, pas global : des builds sur des
     *     versions d engine differentes tournent donc reellement cote a cote.
     *     Le scheduler se sert de cette cle pour ne jamais demarrer deux
     *     taches qui se disputeraient le meme engine.
     *
     * \return EN: Normalised lower-case engine root, without trailing separator.
     *         FR: Racine d'engine normalisee en minuscules, sans separateur final.
     */
    QString resourceKey() const;
};

} // namespace pb
