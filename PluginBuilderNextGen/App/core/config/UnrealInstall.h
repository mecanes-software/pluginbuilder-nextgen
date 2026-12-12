// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QString>

namespace pb {

/*!
 * \brief One Unreal Engine installation known to the application.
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
    //! Version label used everywhere else, e.g. "5.4". Acts as the identity.
    QString version;

    //! Name shown in the UI, e.g. "UE 5.4". Defaults to "UE <version>".
    QString displayName;

    //! Root of the installation: the directory containing Engine/.
    QString enginePath;

    //! Kept out of new builds but preserved so old jobs still resolve.
    bool obsolete { false };

    //! True when found by UnrealDetector rather than added by hand.
    bool autoDetected { false };

    //! True when the path actually holds a usable RunUAT.bat.
    bool isUsable() const;

    QString effectiveDisplayName() const;

    QJsonObject        toJson() const;
    static UnrealInstall fromJson(const QJsonObject &obj);

    bool operator==(const UnrealInstall &o) const
    {
        return version     == o.version
            && displayName == o.displayName
            && enginePath  == o.enginePath
            && obsolete    == o.obsolete;
    }
    bool operator!=(const UnrealInstall &o) const { return !(*this == o); }
};

} // namespace pb
