// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "PostBuildPipeline.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

namespace pb {
namespace {

/*!
 * \brief EN: How many regular files \a root holds, recursively.
 *        FR: Combien de fichiers ordinaires \a root contient, recursivement.
 *
 * EN: In practice this returns 0 or 1: the caller only needs to know whether
 *     anything is left after cleaning, so iteration stops at the first hit.
 * FR: En pratique cette fonction renvoie 0 ou 1 : l appelant a seulement besoin
 *     de savoir s il reste quelque chose apres le nettoyage, l iteration
 *     s arrete donc au premier fichier trouve.
 *
 * \param root EN: Directory to inspect. / FR: Dossier a inspecter.
 * \return EN: 0 when empty, 1 as soon as one file exists.
 *         FR: 0 quand vide, 1 des qu un fichier existe.
 */
int countFilesIn(const QString &root)
{
    int count = 0;
    QDirIterator it(root, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        ++count;
        if (count > 0)
            break;   // EN: Presence is all that matters; stop at the first hit. / FR: Seule la presence compte ; arret au premier fichier.
    }
    return count;
}

} // namespace

/*!
 * \brief EN: Wires the archiver's completion signal for the pipeline's lifetime.
 *        FR: Cable le signal d achevement de l archiveur pour toute la duree de vie du pipeline.
 * \param archiver EN: Compression backend, not owned. / FR: Backend de compression, non possede.
 * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
 */
PostBuildPipeline::PostBuildPipeline(IArchiver *archiver, QObject *parent)
    : QObject(parent)
    , m_archiver(archiver)
{
    if (m_archiver) {
        connect(m_archiver, &IArchiver::finished, this,
                [this](bool ok, const QString &archivePath, const QString &error) {
                    // EN: A late signal from a previous run.
                    // FR: Un signal tardif d une execution precedente.
                    if (!m_running)
                        return;

                    if (!ok) {
                        // EN: The package folder is deliberately left in place:
                        //     a failed zip must never cost the user the build.
                        // FR: Le dossier du package est volontairement laisse en
                        //     place : un zip rate ne doit jamais couter le build
                        //     a l utilisateur.
                        emit log(LogLevel::Error, error);
                        finish(false, m_task.stagingDir(), error);
                        return;
                    }

                    emit log(LogLevel::Info,
                             QStringLiteral("Archive written: ") + archivePath);
                    emit progress(90);

                    // EN: Only now is it safe to drop the uncompressed folder.
                    // FR: C est seulement maintenant qu il est sur de supprimer
                    //     le dossier non compresse.
                    QDir staging(m_task.stagingDir());
                    if (staging.exists() && !staging.removeRecursively()) {
                        emit log(LogLevel::Warning,
                                 QStringLiteral("Archive is fine, but the package folder "
                                                "could not be removed: ") + m_task.stagingDir());
                    }

                    emit progress(100);
                    finish(true, archivePath, QString());
                });
    }
}

// ── Pre-flight validation ─────────────────────────────────────────────────

/*!
 * \brief EN: Runs the cheap checks that catch a bad descriptor before UAT starts.
 *        FR: Execute les verifications peu couteuses qui attrapent un mauvais descripteur avant UAT.
 *
 * EN: The order is deliberate: cheap path checks first, then file access, then
 *     JSON parsing, then the two fields UAT needs. Each failure fills `reason`
 *     and returns false; success clears it.
 * FR: L ordre est delibere : d abord les verifications de chemin peu couteuses,
 *     puis l acces au fichier, puis l analyse JSON, puis les deux champs dont
 *     UAT a besoin. Chaque echec remplit `reason` et renvoie false ; le succes
 *     la vide.
 *
 * \param pluginPath EN: Path to the .uplugin file. / FR: Chemin du fichier .uplugin.
 * \param reason EN: Receives the explanation on failure. / FR: Recoit l explication en cas d echec.
 * \return EN: True when the descriptor looks usable. / FR: Vrai quand le descripteur semble utilisable.
 */
bool PostBuildPipeline::validatePluginDescriptor(const QString &pluginPath, QString *reason)
{
    auto fail = [reason](const QString &why) {
        if (reason) *reason = why;
        return false;
    };

    if (pluginPath.isEmpty())
        return fail(QStringLiteral("No .uplugin file selected."));

    const QFileInfo info(pluginPath);
    if (!info.exists() || !info.isFile())
        return fail(QStringLiteral("Plugin descriptor not found: ") + pluginPath);

    if (info.suffix().compare(QLatin1String("uplugin"), Qt::CaseInsensitive) != 0)
        return fail(QStringLiteral("Not a .uplugin file: ") + pluginPath);

    QFile file(pluginPath);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Plugin descriptor cannot be read: ") + pluginPath);

    QJsonParseError err {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("Plugin descriptor is not valid JSON: ") + err.errorString());

    const QJsonObject root = doc.object();
    if (!root.contains(QLatin1String("FriendlyName")) &&
        !root.contains(QLatin1String("Modules")))
        return fail(QStringLiteral("Plugin descriptor looks incomplete: neither "
                                   "FriendlyName nor Modules is present."));

    if (reason) reason->clear();
    return true;
}

// ── Run ───────────────────────────────────────────────────────────────────

/*!
 * \brief EN: Runs the post-build stages in order, stopping at the first failure.
 *        FR: Execute les etapes de post-build dans l ordre, en s arretant au premier echec.
 *
 * EN: Cleaning of Intermediate/, then Binaries/, then a non-empty check, then
 *     archiving when requested. The package must exist before any of this: a
 *     successful UAT that produced no folder is an error, not a no-op.
 * FR: Nettoyage de Intermediate/, puis de Binaries/, puis verification que le
 *     package n est pas vide, puis archivage quand il est demande. Le package
 *     doit exister avant tout cela : un UAT reussi sans dossier produit est une
 *     erreur, pas une absence d effet.
 *
 * \param task EN: Finished build task to post-process. / FR: Tache de build terminee a post-traiter.
 */
void PostBuildPipeline::run(const BuildTask &task)
{
    m_task      = task;
    m_running   = true;
    m_cancelled = false;

    const PackagingOptions &opt = task.options;
    const QString staging = task.stagingDir();

    if (!QFileInfo::exists(staging)) {
        finish(false, staging,
               QStringLiteral("UAT reported success but produced no package at ") + staging);
        return;
    }

    emit progress(0);

    // -- Stage 1: strip build leftovers -----------------------------------
    // EN: Intermediate/ and Binaries/ are rebuilt by the consumer engine and
    //     must not ship: they bloat the archive and can break a FAB submission.
    // FR: Intermediate/ et Binaries/ sont reconstruits par l engine du
    //     destinataire et ne doivent pas etre livres : ils gonflent l archive
    //     et peuvent casser une soumission FAB.
    if (opt.effectiveCleanIntermediate()) {
        emit log(LogLevel::Info, QStringLiteral("Removing Intermediate/"));
        if (!removePackageSubdirectory(QStringLiteral("Intermediate")))
            return;
    }
    emit progress(20);

    if (opt.effectiveCleanBinaries()) {
        emit log(LogLevel::Info, QStringLiteral("Removing Binaries/"));
        if (!removePackageSubdirectory(QStringLiteral("Binaries")))
            return;
    }
    emit progress(40);

    if (m_cancelled) {
        finish(false, staging, QStringLiteral("Cancelled"));
        return;
    }

    // -- Stage 2: refuse to ship nothing -----------------------------------
    //
    // EN: Cleaning can empty a package: a Blueprint-only plugin whose whole
    //     output was Binaries/, or a descriptor pointing somewhere unexpected.
    //     Archiving that produces a valid but empty zip, and the job reports
    //     "Artifacts exported successfully" over nothing at all. Better to say so.
    // FR: Le nettoyage peut vider un package : un plugin uniquement Blueprint
    //     dont toute la sortie etait Binaries/, ou un descripteur pointant
    //     ailleurs que prevu. L archivage produirait alors un zip valide mais
    //     vide, et le job annoncerait "Artifacts exported successfully" sur
    //     rien du tout. Mieux vaut le dire.
    if (countFilesIn(staging) == 0) {
        const QString why =
            QStringLiteral("The package is empty after cleaning: nothing was "
                           "left to archive in %1. Untick \"Delete Binaries "
                           "folder\" if this plugin ships compiled binaries.")
                .arg(staging);
        emit log(LogLevel::Error, why);
        finish(false, staging, why);
        return;
    }

    // -- Stage 3: archive --------------------------------------------------
    // EN: With zip disabled the folder itself is the deliverable.
    // FR: Avec le zip desactive, le dossier lui-meme est le livrable.
    if (!opt.effectiveZip()) {
        emit log(LogLevel::Success,
                 QStringLiteral("Package ready: ") + staging);
        emit progress(100);
        finish(true, staging, QString());
        return;
    }

    startArchiving();
}

/*!
 * \brief EN: Chooses the archive path and hands the work to the backend.
 *        FR: Choisit le chemin de l archive et confie le travail au backend.
 *
 * EN: The archive sits next to the staging folder in `outputRoot` and shares the
 *     task's package name. Without a usable backend the pipeline degrades to a
 *     folder delivery rather than failing a build that already succeeded.
 * FR: L archive se trouve a cote du dossier de staging dans `outputRoot` et
 *     reprend le nom de package de la tache. Sans backend utilisable le pipeline
 *     se rabat sur une livraison en dossier plutot que d echouer un build deja
 *     reussi.
 */
void PostBuildPipeline::startArchiving()
{
    const QString staging = m_task.stagingDir();
    m_archivePath = QDir::cleanPath(m_task.outputRoot + QLatin1Char('/')
                                    + m_task.packageName() + QLatin1String(".zip"));

    if (!m_archiver || !m_archiver->isSupported()) {
        // EN: Degrade gracefully: keep the folder and say why there is no archive.
        // FR: Degrader proprement : garder le dossier et dire pourquoi il n y a pas d archive.
        const QString why =
            QStringLiteral("No archiving backend available; the package was left "
                           "as a folder: ") + staging;
        emit log(LogLevel::Warning, why);
        emit progress(100);
        finish(true, staging, QString());
        return;
    }

    emit log(LogLevel::Info, QStringLiteral("Compressing to ") + m_archivePath);
    emit progress(50);
    m_archiver->compressDirectory(staging, m_archivePath);
}

/*!
 * \brief EN: Flags the run and forwards the cancellation to the archiver.
 *        FR: Marque l execution et transmet l annulation a l archiveur.
 *
 * EN: The flag is checked between stages, so a cancel that arrives while
 *     cleaning is honoured before archiving starts.
 * FR: Le drapeau est verifie entre les etapes, afin qu une annulation arrivant
 *     pendant le nettoyage soit prise en compte avant le debut de l archivage.
 */
void PostBuildPipeline::cancel()
{
    if (!m_running)
        return;
    m_cancelled = true;
    if (m_archiver)
        m_archiver->cancel();
}

/*!
 * \brief EN: Removes one build subdirectory from the package.
 *        FR: Retire un sous-dossier de build du package.
 *
 * EN: A missing directory is success, because the option's goal is already
 *     met. A removal failure is fatal for the run: continuing would ship a
 *     package the user explicitly asked to strip.
 * FR: Un dossier absent est un succes, car le but de l option est deja atteint.
 *     Un echec de suppression est fatal pour l execution : continuer
 *     reviendrait a livrer un package que l utilisateur a explicitement
 *     demande de nettoyer.
 *
 * \param subDir EN: Subdirectory name inside the package. / FR: Nom du sous-dossier dans le package.
 * \return EN: True when the directory is gone. / FR: Vrai quand le dossier a disparu.
 */
bool PostBuildPipeline::removePackageSubdirectory(const QString &subDir)
{
    const QString path = QDir::cleanPath(m_task.stagingDir() + QLatin1Char('/') + subDir);
    QDir dir(path);

    if (!dir.exists())
        return true;   // EN: Nothing to do is not a failure. / FR: Rien a faire n est pas un echec.

    if (!dir.removeRecursively()) {
        const QString err = QStringLiteral("Could not remove ") + path
                          + QStringLiteral(" (is a file still open?)");
        emit log(LogLevel::Error, err);
        finish(false, m_task.stagingDir(), err);
        return false;
    }
    return true;
}

/*!
 * \brief EN: Clears the running flag and emits the single terminal signal.
 *        FR: Efface le drapeau d execution et emet l unique signal terminal.
 *
 * EN: The guard makes finish() idempotent: later stages or a late archiver
 *     signal cannot publish a second result for the same run.
 * FR: Le garde rend finish() idempotent : des etapes ulterieures ou un signal
 *     tardif de l archiveur ne peuvent pas publier un second resultat pour la
 *     meme execution.
 *
 * \param success EN: Final outcome. / FR: Resultat final.
 * \param producedPath EN: Folder or archive to report. / FR: Dossier ou archive a rapporter.
 * \param error EN: Failure reason, empty on success. / FR: Raison d echec, vide en cas de succes.
 */
void PostBuildPipeline::finish(bool success, const QString &producedPath, const QString &error)
{
    if (!m_running)
        return;
    m_running = false;
    emit finished(success, producedPath, error);
}

} // namespace pb
