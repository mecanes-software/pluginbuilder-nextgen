// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "UnrealInstall.h"

#include <QList>
#include <QObject>

namespace pb {

/*!
 * \brief The set of Unreal Engine installations the user can build against.
 *
 * EN: Replaces the five hard-coded ubtPath5x properties. Installations are
 *     added, edited and removed at runtime and persisted as JSON, so a new
 *     engine release only needs a path, never a rebuild.
 *
 *     Identity is the version string: adding "5.4" twice updates the existing
 *     entry rather than creating a duplicate, which is what makes merging
 *     auto-detected installations with hand-added ones safe.
 *
 * FR: Remplace les cinq proprietes ubtPath5x codees en dur. Les installations
 *     sont ajoutees, modifiees et supprimees a l execution puis persistees en
 *     JSON : une nouvelle version d engine ne demande qu un chemin, jamais
 *     une recompilation.
 *
 *     L identite est la chaine de version : ajouter "5.4" deux fois met a
 *     jour l entree existante au lieu de creer un doublon, ce qui rend sure
 *     la fusion des installations detectees avec celles saisies a la main.
 */
class UnrealInstallRegistry : public QObject
{
    Q_OBJECT

public:
    explicit UnrealInstallRegistry(QObject *parent = nullptr);

    // ── Query ─────────────────────────────────────────────────────────────

    QList<UnrealInstall> installs() const { return m_installs; }

    //! Installations that are usable and not marked obsolete.
    QList<UnrealInstall> selectableInstalls() const;

    //! Engine root for \a version, or empty when unknown.
    QString enginePathFor(const QString &version) const;

    bool contains(const QString &version) const;
    int  count() const { return int(m_installs.size()); }

    // ── Mutation ──────────────────────────────────────────────────────────

    /*!
     * \brief Add \a install, or update the existing entry with the same version.
     * \return true when something actually changed.
     */
    bool addOrUpdate(const UnrealInstall &install);

    bool remove(const QString &version);
    bool setObsolete(const QString &version, bool obsolete);
    void clear();

    /*!
     * \brief Merge detected installations into the registry.
     *
     * Hand-edited entries win: a detected installation never overwrites a
     * path the user set themselves, it only fills in versions that are
     * missing. Returns the number of entries added.
     */
    int mergeDetected(const QList<UnrealInstall> &detected);

    // ── Persistence ───────────────────────────────────────────────────────

    QJsonObject toJson() const;
    void        loadFromJson(const QJsonObject &obj);

signals:
    void changed();

private:
    //! Index of \a version, or -1.
    int indexOf(const QString &version) const;

    //! Keep the list ordered by version, newest engine last.
    void sortInstalls();

    QList<UnrealInstall> m_installs;
};

/*!
 * \brief Finds Unreal Engine installations already present on the machine.
 *
 * EN: Pure discovery, kept separate from the registry so it can be tested by
 *     pointing it at fixture data instead of the real system. Two sources are
 *     consulted on Windows: the Epic Launcher's LauncherInstalled.dat, and
 *     the per-version registry keys Epic writes for engine associations.
 *
 *     This is a convenience the legacy application never had -- there, every
 *     path was typed by hand.
 *
 * FR: Pure decouverte, separee du registre pour pouvoir etre testee en la
 *     pointant vers des donnees de fixture plutot que vers le systeme reel.
 *     Deux sources sont consultees sous Windows : le LauncherInstalled.dat de
 *     l Epic Launcher, et les cles de registre par version qu Epic ecrit pour
 *     les associations d engine.
 *
 *     C est un confort que le logiciel legacy n avait pas : chaque chemin y
 *     etait saisi a la main.
 */
class UnrealDetector
{
public:
    //! Everything findable on this machine, de-duplicated by version.
    static QList<UnrealInstall> detectAll();

    //! Installations listed in the Epic Launcher manifest at \a datPath.
    static QList<UnrealInstall> parseLauncherManifest(const QString &datPath);

    //! Default location of the Epic Launcher manifest, or empty.
    static QString defaultLauncherManifestPath();

    /*!
     * \brief Derive a version label from an install path.
     *
     * "C:/Program Files/Epic Games/UE_5.4" yields "5.4". Returns empty when
     * the path carries no recognisable version.
     */
    static QString versionFromPath(const QString &enginePath);
};

} // namespace pb
