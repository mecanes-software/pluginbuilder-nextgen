// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QStringList>

namespace pb {

/*!
 * \brief Tells whether a target platform can actually be built here.
 *
 * EN: Ticking Android without its SDK does not fail fast. UAT compiles the
 *     host platform first -- happily, all seventeen modules -- and only then
 *     hits "Platform Android is not a valid platform to build", by which point
 *     seventy seconds are gone and the whole job is marked failed even though
 *     the part that mattered had succeeded.
 *
 *     This check runs before UAT is launched, so an impossible target costs a
 *     second and says which platform and why.
 *
 *     The rules are deliberately conservative: they answer "is this obviously
 *     impossible" rather than "is this guaranteed to work". Being wrong in the
 *     permissive direction merely restores the old behaviour of finding out
 *     from UAT; being wrong in the strict direction would block a build that
 *     would have worked, which is worse.
 *
 * FR: Cocher Android sans son SDK n echoue pas tout de suite. UAT compile
 *     d abord la plateforme hote -- sans probleme, les dix-sept modules -- et
 *     ne bute qu ensuite sur "Platform Android is not a valid platform to
 *     build", soixante-dix secondes plus tard, le job entier etant alors
 *     marque en echec alors que la partie qui comptait avait reussi.
 *
 *     Cette verification precede le lancement d UAT : une cible impossible
 *     coute une seconde et indique quelle plateforme et pourquoi.
 *
 *     Les regles sont volontairement prudentes : elles repondent a "est-ce
 *     manifestement impossible" plutot qu a "est-ce garanti de fonctionner".
 *     Se tromper dans le sens permissif ne fait que retrouver l ancien
 *     comportement, ou UAT le signale ; se tromper dans le sens strict
 *     bloquerait un build qui aurait abouti, ce qui est pire.
 */
class PlatformSupport
{
public:
    //! Why a platform cannot be built, empty when it can.
    static QString unavailableReason(const QString &platform);

    //! True when nothing obviously prevents building \a platform.
    static bool isAvailable(const QString &platform);

    //! Subset of \a platforms that cannot be built here.
    static QStringList unavailablePlatforms(const QStringList &platforms);

    /*!
     * \brief A single sentence naming the unbuildable platforms and why.
     *
     * Empty when every platform is fine.
     */
    static QString describeUnavailable(const QStringList &platforms);
};

} // namespace pb
