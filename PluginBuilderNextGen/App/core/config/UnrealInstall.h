// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QString>

namespace pb {

/*!
 * \brief EN: One Unreal Engine installation known to the application.
 *        FR: Une installation d Unreal Engine connue de l application.
 *
 * EN: The rewrite had hard-coded five engine versions as five separate
 *     properties (ubtPath51 .. ubtPath55), duplicated across the settings
 *     dialog and a fixed list in the QML. UE 5.6 could not be added without
 *     recompiling -- a regression against the legacy application, which let
 *     the user declare as many installations as they liked.
 *
 *     This restores that, and goes further: an installation can be discovered
 *     automatically and can be marked obsolete. The legacy code had an
 *     `isObsolete` field that styled the UI but was never persisted, so it
 *     was always false; here it round-trips through JSON like everything else.
 *
 * FR: La reecriture codait cinq versions d engine en dur, sous forme de cinq
 *     proprietes distinctes (ubtPath51 .. ubtPath55), dupliquees entre le
 *     dialogue de reglages et une liste figee dans le QML. UE 5.6 ne pouvait
 *     pas etre ajoute sans recompiler -- une regression face au logiciel
 *     legacy, qui laissait l utilisateur declarer autant d installations
 *     qu il voulait.
 *
 *     Ce type retablit cela, et va plus loin : une installation peut etre
 *     detectee automatiquement et marquee obsolete. Le code legacy avait un
 *     champ `isObsolete` qui colorait l UI mais n etait jamais persiste, donc
 *     toujours faux ; ici il fait l aller-retour JSON comme le reste.
 */
struct UnrealInstall
{
    //! EN: Version label used everywhere else, e.g. "5.4". Acts as the identity.
    //! FR: Libelle de version utilise partout ailleurs, ex. "5.4". Sert d identite.
    QString version;

    //! EN: Name shown in the UI, e.g. "UE 5.4". Defaults to "UE <version>".
    //! FR: Nom affiche dans l UI, ex. "UE 5.4". Vaut "UE <version>" par defaut.
    QString displayName;

    //! EN: Root of the installation: the directory containing Engine/.
    //! FR: Racine de l installation : le dossier contenant Engine/.
    QString enginePath;

    //! EN: Kept out of new builds but preserved so old jobs still resolve.
    //! FR: Ecartee des nouveaux builds mais conservee pour que les anciens jobs se resolvent.
    bool obsolete { false };

    //! EN: True when found by UnrealDetector rather than added by hand.
    //! FR: Vrai quand trouvee par UnrealDetector plutot qu ajoutee a la main.
    bool autoDetected { false };

    /*!
     * \brief EN: True when the path actually holds a usable RunUAT.bat.
     *        FR: Vrai quand le chemin contient reellement un RunUAT.bat utilisable.
     *
     * EN: An empty path is never usable; otherwise the check is the presence
     *     of the RunUAT.bat that UatCommandBuilder derives from the engine root.
     * FR: Un chemin vide n est jamais utilisable ; sinon la verification porte
     *     sur la presence du RunUAT.bat que UatCommandBuilder derive de la
     *     racine de l engine.
     *
     * \return EN: True when the installation can drive a build.
     *         FR: Vrai quand l installation peut piloter un build.
     */
    bool isUsable() const;

    /*!
     * \brief EN: Name to show for this installation.
     *        FR: Nom a afficher pour cette installation.
     *
     * EN: Returns displayName when the user set one, otherwise derives
     *     "UE <version>" so the UI never shows an empty label.
     * FR: Renvoie displayName quand l utilisateur en a saisi un, sinon derive
     *     "UE <version>" afin que l UI n affiche jamais un libelle vide.
     *
     * \return EN: The explicit name, or the generated "UE <version>" fallback.
     *         FR: Le nom explicite, ou le repli genere "UE <version>".
     */
    QString effectiveDisplayName() const;

    /*!
     * \brief EN: Serialises this installation for jobs.json / settings.
     *        FR: Serialise cette installation pour jobs.json / les reglages.
     *
     * EN: Every field round-trips, including `autoDetected` and `obsolete`,
     *     so a reload rebuilds the same registry state.
     * FR: Chaque champ fait l aller-retour, y compris `autoDetected` et
     *     `obsolete`, si bien qu un rechargement reconstruit le meme etat.
     *
     * \return EN: A JSON object holding the five persistent fields.
     *         FR: Un objet JSON contenant les cinq champs persistants.
     */
    QJsonObject        toJson() const;

    /*!
     * \brief EN: Rebuilds an installation from JSON.
     *        FR: Reconstruit une installation depuis du JSON.
     *
     * EN: Missing fields become empty strings or false, so a truncated or
     *     hand-edited object never aborts the load.
     * FR: Les champs absents deviennent des chaines vides ou false, afin qu un
     *     objet tronque ou edite a la main n interrompe jamais le chargement.
     *
     * \param obj EN: JSON object previously produced by toJson().
     *            FR: Objet JSON precedemment produit par toJson().
     * \return EN: The parsed installation; `version` may be empty if invalid.
     *         FR: L installation analysee ; `version` peut etre vide si invalide.
     */
    static UnrealInstall fromJson(const QJsonObject &obj);

    /*!
     * \brief EN: Value equality, used to avoid pointless change signals.
     *        FR: Egalite par valeur, utilisee pour eviter des signaux inutiles.
     *
     * EN: `autoDetected` is intentionally excluded: discovering an install the
     *     user already declared must not count as a change.
     * FR: `autoDetected` est volontairement exclu : decouvrir une installation
     *     deja declaree par l utilisateur ne doit pas compter comme un changement.
     *
     * \param o EN: Installation to compare with. / FR: Installation a comparer.
     * \return EN: True when every persisted, user-visible field matches.
     *         FR: Vrai quand tous les champs persistants et visibles concordent.
     */
    bool operator==(const UnrealInstall &o) const
    {
        return version     == o.version
            && displayName == o.displayName
            && enginePath  == o.enginePath
            && obsolete    == o.obsolete;
    }

    /*!
     * \brief EN: Negation of operator==().
     *        FR: Negation de operator==().
     * \param o EN: Installation to compare with. / FR: Installation a comparer.
     * \return EN: True when the two installations differ.
     *         FR: Vrai quand les deux installations different.
     */
    bool operator!=(const UnrealInstall &o) const { return !(*this == o); }
};

} // namespace pb
