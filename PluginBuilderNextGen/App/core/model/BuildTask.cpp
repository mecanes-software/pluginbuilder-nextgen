// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "BuildTask.h"

#include <QDir>

namespace pb {

/*!
 * \brief EN: Computes the shared package/archive base name.
 *        FR: Calcule le nom de base commun au package et a l'archive.
 *
 * EN: The "v" prefix is added only when the caller did not already supply
 *     one, so both "1.0.0" and "v1.0.0" produce "..._v1.0.0". An empty plugin
 *     name falls back to "Plugin" rather than producing a name that starts
 *     with the engine suffix.
 *
 * FR: Le prefixe "v" n'est ajoute que si l'appelant ne l'a pas deja fourni,
 *     donc "1.0.0" et "v1.0.0" produisent tous deux "..._v1.0.0". Un nom de
 *     plugin vide retombe sur "Plugin" plutot que de produire un nom
 *     commencant par le suffixe d'engine.
 *
 * \return EN: Sanitised base name for the package directory.
 *         FR: Nom de base assaini pour le dossier du package.
 */
QString BuildTask::packageName() const
{
    // Legacy convention: <Name>_UE<Version>_v<PluginVersion>
    // EN: The "v" prefix is added only when the caller did not already supply one.
    // FR: Le prefixe "v" n'est ajoute que si l'appelant ne l'a pas deja fourni.
    QString v = jobVersion.trimmed();
    if (!v.isEmpty() && !v.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        v.prepend(QLatin1Char('v'));

    QString name = jobName.trimmed();
    if (name.isEmpty())
        name = QStringLiteral("Plugin");

    QString out = name + QLatin1String("_UE") + ueVersion;
    if (!v.isEmpty())
        out += QLatin1Char('_') + v;
    return out;
}

/*!
 * \brief EN: Absolute directory where UAT writes the package.
 *        FR: Dossier absolu dans lequel UAT ecrit le package.
 *
 * EN: Built from outputRoot and packageName(); cleaned so a root with a
 *     trailing separator does not produce a doubled slash.
 *
 * FR: Construit a partir de outputRoot et packageName(), puis nettoye pour
 *     qu'une racine terminee par un separateur ne produise pas de double
 *     slash.
 *
 * \return EN: Cleaned staging path. / FR: Chemin de staging nettoye.
 */
QString BuildTask::stagingDir() const
{
    return QDir::cleanPath(outputRoot + QLatin1Char('/') + packageName());
}

/*!
 * \brief EN: Key of the engine installation UAT locks while it runs.
 *        FR: Cle de l'installation d'engine que UAT verrouille pendant son execution.
 *
 * EN: The engine installation is what UAT's mutex is keyed on. Normalised so
 *     two spellings of the same path are recognised as one resource.
 *
 * FR: Le mutex d'UAT est base sur l'installation d'engine. La cle est
 *     normalisee pour que deux ecritures du meme chemin designent une seule
 *     ressource.
 *
 * \return EN: Lower-case path with native separators folded to '/'.
 *         FR: Chemin en minuscules, separateurs natifs convertis en '/'.
 */
QString BuildTask::resourceKey() const
{
    // EN: Lower-case and separator folding, so "F:/UE_5.4/" and "f:\ue_5.4"
    //     compare equal.
    // FR: Minuscules et repli des separateurs, pour que "F:/UE_5.4/" et
    //     "f:\ue_5.4" soient egaux.
    QString key = QDir::fromNativeSeparators(enginePath).toLower();
    while (key.endsWith(QLatin1Char('/')))
        key.chop(1);
    return key;
}

/*!
 * \brief EN: Pre-flight completeness check.
 *        FR: Verification de completude avant execution.
 *
 * EN: Deliberately does not check that the paths exist: runnability is
 *     verified by the runner, which can report a precise error. Here the
 *     question is only whether the scheduler has enough data to build a
 *     command and a staging directory.
 *
 * FR: Ne verifie volontairement pas que les chemins existent : le runner s'en
 *     charge et peut produire une erreur precise. Ici, la seule question est
 *     de savoir si l'ordonnanceur a assez de donnees pour construire une
 *     commande et un dossier de staging.
 *
 * \return EN: True when every mandatory input is non-empty.
 *         FR: Vrai quand toutes les entrees obligatoires sont non vides.
 */
bool BuildTask::isValid() const
{
    return !jobId.isEmpty()
        && !pluginPath.isEmpty()
        && !outputRoot.isEmpty()
        && !ueVersion.isEmpty()
        && !enginePath.isEmpty()
        && !platforms.isEmpty();
}

} // namespace pb
