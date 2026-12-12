// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "PlatformSupport.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

namespace pb {
namespace {

/*!
 * \brief EN: True when any of \a variables names an existing directory.
 *        FR: Vrai quand l une des \a variables designe un dossier existant.
 *
 * EN: Used for toolchain roots that may be spelled one of several ways; the
 *     first variable that carries a usable path is enough.
 * FR: Sert aux racines d outillage qui peuvent s ecrire de plusieurs facons :
 *     la premiere variable portant un chemin utilisable suffit.
 *
 * \param variables EN: Environment variable names to probe, in priority order.
 *                  FR: Noms de variables d environnement a sonder, par ordre de priorite.
 * \return EN: True when at least one variable holds a path to a directory.
 *         FR: Vrai quand au moins une variable contient un chemin vers un dossier.
 */
bool envPointsAtADirectory(const QStringList &variables)
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString &name : variables) {
        const QString value = env.value(name);
        if (!value.isEmpty() && QFileInfo(value).isDir())
            return true;
    }
    return false;
}

/*!
 * \brief EN: Why Android cannot be built, empty when nothing obvious blocks it.
 *        FR: Pourquoi Android ne peut pas etre construit, vide quand rien d evident ne le bloque.
 *
 * EN: UnrealBuildTool resolves the NDK through NDKROOT. Checking merely that
 *     ANDROID_HOME exists is not enough, and misses the most common breakage
 *     by far: NDKROOT left pointing at an NDK that has since been upgraded
 *     away. The variable is set, the SDK directory is there, and UBT still
 *     reports "Android - buildable: False" -- with no hint that a stale path
 *     is the reason.
 *
 *     A dangling NDKROOT is therefore called out by name, since the fix is to
 *     repoint one variable.
 *
 * FR: UnrealBuildTool resout le NDK via NDKROOT. Verifier seulement
 *     qu ANDROID_HOME existe ne suffit pas et laisse passer, de loin, la panne
 *     la plus courante : un NDKROOT reste pointe sur un NDK entre-temps mis a
 *     jour. La variable est definie, le dossier du SDK est bien la, et UBT
 *     annonce malgre tout "Android - buildable: False" -- sans indiquer qu un
 *     chemin perime en est la cause.
 *
 *     Un NDKROOT pendant est donc nomme explicitement, la correction tenant a
 *     repointer une seule variable.
 *
 * \return EN: The reason Android is unavailable, or an empty string when an NDK
 *             root (or an NDK inside the SDK) exists.
 *         FR: La raison de l indisponibilite d Android, ou une chaine vide quand
 *             une racine NDK (ou un NDK dans le SDK) existe.
 */
QString androidReason()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

    for (const QString &name : {QStringLiteral("NDKROOT"),
                                QStringLiteral("ANDROID_NDK_ROOT")}) {
        const QString value = env.value(name);
        if (value.isEmpty())
            continue;
        if (QFileInfo(value).isDir())
            return {};                       // EN: Looks usable; UAT decides. / FR: Semble utilisable ; UAT tranche.
        return QStringLiteral("Android cannot be built: %1 points at \"%2\", "
                              "which does not exist. Repoint it at an installed "
                              "NDK.").arg(name, value);
    }

    // EN: No NDK variable at all: fall back to an NDK inside the SDK directory.
    // FR: Aucune variable NDK : se rabattre sur un NDK dans le dossier du SDK.
    for (const QString &name : {QStringLiteral("ANDROID_HOME"),
                                QStringLiteral("ANDROID_SDK_ROOT")}) {
        const QString sdk = env.value(name);
        if (sdk.isEmpty())
            continue;
        const QDir ndkDir(sdk + QStringLiteral("/ndk"));
        if (ndkDir.exists()
            && !ndkDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty())
            return {};
    }

    return QStringLiteral("Android needs the Android SDK and NDK. Install them "
                          "through the Unreal Engine installer, then set "
                          "NDKROOT.");
}

} // namespace

/*!
 * \brief EN: Applies the host-OS rules to one platform label.
 *        FR: Applique les regles propres a l OS hote a un libelle de plateforme.
 *
 * EN: The platform name is trimmed first; an empty name means "no constraint"
 *     and is always accepted. Apple targets are gated on macOS, Android on a
 *     resolvable NDK, Linux on the cross-compile toolchain. Everything else --
 *     Win64 and console platforms behind an NDA -- is deliberately left to
 *     UAT, whose own rules are authoritative.
 * FR: Le nom de plateforme est d abord rogne ; un nom vide signifie "aucune
 *     contrainte" et est toujours accepte. Les cibles Apple dependent de macOS,
 *     Android d un NDK resolvable, Linux de la chaine de cross-compilation.
 *     Tout le reste -- Win64 et les plateformes console sous NDA -- est
 *     volontairement laisse a UAT, dont les regles font foi.
 *
 * \param platform EN: Platform label to inspect. / FR: Libelle de plateforme a inspecter.
 * \return EN: Empty when the platform may be attempted, otherwise the reason.
 *         FR: Vide quand la plateforme peut etre tentee, sinon la raison.
 */
QString PlatformSupport::unavailableReason(const QString &platform)
{
    const QString name = platform.trimmed();
    if (name.isEmpty())
        return {};

    // EN: Apple platforms need macOS and Xcode. Unreal can drive a remote Mac,
    //     but that is a deliberate setup, not something to assume.
    // FR: Les plateformes Apple exigent macOS et Xcode. Unreal peut piloter un
    //     Mac distant, mais c est un montage delibere, pas une hypothese.
    if (name.compare(QLatin1String("Mac"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("IOS"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("TVOS"), Qt::CaseInsensitive) == 0) {
#ifdef Q_OS_MACOS
        return {};
#else
        return QStringLiteral("%1 can only be built from macOS "
                              "(or through a configured remote Mac).").arg(name);
#endif
    }

    if (name.compare(QLatin1String("Android"), Qt::CaseInsensitive) == 0)
        return androidReason();

    if (name.compare(QLatin1String("Linux"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("LinuxArm64"), Qt::CaseInsensitive) == 0) {
#ifdef Q_OS_LINUX
        return {};
#else
        if (envPointsAtADirectory({QStringLiteral("LINUX_MULTIARCH_ROOT"),
                                   QStringLiteral("LINUX_ROOT")}))
            return {};
        return QStringLiteral("%1 needs the cross-compile toolchain. Install "
                              "it, then set LINUX_MULTIARCH_ROOT.").arg(name);
#endif
    }

    // EN: Win64 on Windows, and anything unrecognised, are left to UAT to judge:
    //     a console platform behind an NDA has its own installation rules, and
    //     guessing wrong would block a build that works.
    // FR: Win64 sous Windows, et tout libelle non reconnu, sont laisses au
    //     jugement d UAT : une plateforme console sous NDA a ses propres regles
    //     d installation, et se tromper bloquerait un build qui fonctionne.
    return {};
}

/*!
 * \brief EN: Convenience predicate built on unavailableReason().
 *        FR: Predicat de commodite construit sur unavailableReason().
 *
 * \param platform EN: Platform label to test. / FR: Libelle de plateforme a tester.
 * \return EN: True when the platform has no known blocker.
 *         FR: Vrai quand la plateforme n a aucun blocage connu.
 */
bool PlatformSupport::isAvailable(const QString &platform)
{
    return unavailableReason(platform).isEmpty();
}

/*!
 * \brief EN: Filters a requested platform list down to the blocked entries.
 *        FR: Filtre une liste de plateformes demandees pour ne garder que les entrees bloquees.
 *
 * EN: Order is preserved and labels are trimmed, so the result can be reported
 *     to the user with the same spelling the job used.
 * FR: L ordre est conserve et les libelles sont rognes, afin de pouvoir
 *     rapporter le resultat avec l orthographe employee par le job.
 *
 * \param platforms EN: Platforms requested for the build.
 *                  FR: Plateformes demandees pour le build.
 * \return EN: The blocked platforms, possibly empty.
 *         FR: Les plateformes bloquees, eventuellement vide.
 */
QStringList PlatformSupport::unavailablePlatforms(const QStringList &platforms)
{
    QStringList out;
    for (const QString &platform : platforms) {
        if (!isAvailable(platform))
            out << platform.trimmed();
    }
    return out;
}

/*!
 * \brief EN: Joins the per-platform reasons into one message.
 *        FR: Concatene les raisons par plateforme en un seul message.
 *
 * EN: Each blocked platform contributes its own sentence; they are separated
 *     by a space because every reason is already a complete sentence.
 * FR: Chaque plateforme bloquee apporte sa propre phrase ; elles sont
 *     separees par une espace car chaque raison est deja une phrase complete.
 *
 * \param platforms EN: Platforms requested for the build.
 *                  FR: Plateformes demandees pour le build.
 * \return EN: The joined reasons, or empty when no platform is blocked.
 *         FR: Les raisons concatenees, ou vide quand aucune plateforme n est bloquee.
 */
QString PlatformSupport::describeUnavailable(const QStringList &platforms)
{
    const QStringList blocked = unavailablePlatforms(platforms);
    if (blocked.isEmpty())
        return {};

    QStringList reasons;
    for (const QString &platform : blocked)
        reasons << unavailableReason(platform);

    return reasons.join(QLatin1Char(' '));
}

} // namespace pb
