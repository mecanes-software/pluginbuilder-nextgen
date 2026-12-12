// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QStringList>

namespace pb {

/*!
 * \brief EN: Tells whether a target platform can actually be built here.
 *        FR: Indique si une plateforme cible peut reellement etre construite ici.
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
    /*!
     * \brief EN: Why a platform cannot be built, empty when it can.
     *        FR: Pourquoi une plateforme ne peut pas etre construite, vide quand elle le peut.
     * \param platform EN: Platform label as passed to UAT, e.g. "Win64" or "Android".
     *                 FR: Libelle de plateforme tel que passe a UAT, ex. "Win64" ou "Android".
     * \return EN: A human-readable reason when the platform is obviously unbuildable,
     *             otherwise an empty string.
     *         FR: Une raison lisible quand la plateforme est manifestement non
     *             constructible, sinon une chaine vide.
     */
    static QString unavailableReason(const QString &platform);

    /*!
     * \brief EN: True when nothing obviously prevents building \a platform.
     *        FR: Vrai quand rien n empeche manifestement de construire \a platform.
     * \param platform EN: Platform label to test. / FR: Libelle de plateforme a tester.
     * \return EN: True when unavailableReason() returns an empty string.
     *         FR: Vrai quand unavailableReason() renvoie une chaine vide.
     */
    static bool isAvailable(const QString &platform);

    /*!
     * \brief EN: Subset of \a platforms that cannot be built here.
     *        FR: Sous-ensemble de \a platforms qui ne peuvent pas etre construites ici.
     * \param platforms EN: Platforms requested for the build. / FR: Plateformes demandees pour le build.
     * \return EN: The blocked platforms, trimmed, in their original order.
     *         FR: Les plateformes bloquees, rognees, dans leur ordre d origine.
     */
    static QStringList unavailablePlatforms(const QStringList &platforms);

    /*!
     * \brief EN: A single sentence naming the unbuildable platforms and why.
     *        FR: Une seule phrase nommant les plateformes non constructibles et pourquoi.
     *
     * EN: Empty when every platform is fine.
     * FR: Vide quand toutes les plateformes conviennent.
     *
     * \param platforms EN: Platforms requested for the build. / FR: Plateformes demandees pour le build.
     * \return EN: The joined reasons, or an empty string when nothing is blocked.
     *         FR: Les raisons concatenees, ou une chaine vide quand rien n est bloque.
     */
    static QString describeUnavailable(const QStringList &platforms);
};

} // namespace pb
