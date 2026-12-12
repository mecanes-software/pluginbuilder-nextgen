// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QString>

namespace pb {

/*!
 * \brief EN: Asynchronous directory-to-archive compressor.
 *        FR: Compresseur asynchrone de dossier vers archive.
 *
 * EN: Abstract for two reasons. First, compression is the one genuinely
 *     CPU-bound step of the pipeline, so it runs on a worker thread and must
 *     report back asynchronously -- the legacy application blocked the UI
 *     thread with waitForFinished(-1) and froze the whole window while
 *     zipping. Second, the concrete backend is optional: QuaZip is used when
 *     available, and a no-op stand-in keeps the application working (leaving
 *     the package as a plain folder) when it is not.
 *
 * FR: Abstrait pour deux raisons. D abord, la compression est la seule etape
 *     reellement gourmande en CPU du pipeline : elle tourne sur un thread de
 *     travail et doit donc repondre de facon asynchrone -- le logiciel legacy
 *     bloquait le thread UI avec waitForFinished(-1) et gelait toute la
 *     fenetre pendant le zip. Ensuite, le backend concret est optionnel :
 *     QuaZip est utilise s il est disponible, et un substitut neutre garde
 *     l application fonctionnelle (en laissant le package sous forme de
 *     dossier) dans le cas contraire.
 */
class IArchiver : public QObject
{
    Q_OBJECT

public:
    /*!
     * \brief EN: Creates the interface object; no work is done here.
     *        FR: Cree l objet d interface ; aucun travail n est effectue ici.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit IArchiver(QObject *parent = nullptr) : QObject(parent) {}

    /*!
     * \brief EN: Virtual destructor, so backends can be deleted through the interface.
     *        FR: Destructeur virtuel, pour que les backends soient supprimables via l interface.
     */
    ~IArchiver() override = default;

    /*!
     * \brief EN: Compress \a sourceDir into \a archivePath.
     *        FR: Compresse \a sourceDir dans \a archivePath.
     *
     * EN: Must emit finished() exactly once, on the caller's thread.
     * FR: Doit emettre finished() exactement une fois, sur le thread de l appelant.
     *
     * EN: Implementations return immediately; completion (success or failure)
     *     is always reported through the signal, never synchronously.
     * FR: Les implementations rendent la main immediatement ; l achevement
     *     (succes ou echec) est toujours signale par le signal, jamais de facon
     *     synchrone.
     *
     * \param sourceDir EN: Directory whose contents are archived.
     *                  FR: Dossier dont le contenu est archive.
     * \param archivePath EN: Archive file to create, overwriting any leftover.
     *                    FR: Fichier d archive a creer, en ecrasant tout residu.
     */
    virtual void compressDirectory(const QString &sourceDir,
                                   const QString &archivePath) = 0;

    /*!
     * \brief EN: Abandon the running compression, if any.
     *        FR: Abandonne la compression en cours, s il y en a une.
     */
    virtual void cancel() = 0;

    /*!
     * \brief EN: True while a compression is in progress.
     *        FR: Vrai tant qu une compression est en cours.
     * \return EN: True when the backend is busy. / FR: Vrai quand le backend est occupe.
     */
    virtual bool isRunning() const = 0;

    /*!
     * \brief EN: False when the backend cannot actually produce archives.
     *        FR: Faux quand le backend ne peut pas reellement produire d archives.
     * \return EN: True when compressDirectory() can work on this system.
     *         FR: Vrai quand compressDirectory() peut fonctionner sur ce systeme.
     */
    virtual bool isSupported() const = 0;

signals:
    /*!
     * \brief EN: Emitted exactly once per compressDirectory() call.
     *        FR: Emis exactement une fois par appel a compressDirectory().
     * \param success EN: True when the archive was written completely.
     *                FR: Vrai quand l archive a ete ecrite completement.
     * \param archivePath EN: Archive that was requested. / FR: Archive qui avait ete demandee.
     * \param error EN: Human-readable failure reason, empty on success.
     *              FR: Raison d echec lisible, vide en cas de succes.
     */
    void finished(bool success, const QString &archivePath, const QString &error);
};

/*!
 * \brief EN: Stand-in used when no archiving backend was compiled in.
 *        FR: Substitut utilise quand aucun backend d archivage n a ete compile.
 *
 * EN: Reports failure with an explicit reason rather than pretending to work, so
 *     the pipeline can leave the package folder in place and say why.
 * FR: Signale un echec avec une raison explicite plutot que de faire semblant
 *     de fonctionner, afin que le pipeline laisse le dossier du package en
 *     place et explique pourquoi.
 */
class NullArchiver : public IArchiver
{
    Q_OBJECT

public:
    /*!
     * \brief EN: Creates the no-op backend.
     *        FR: Cree le backend sans effet.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit NullArchiver(QObject *parent = nullptr) : IArchiver(parent) {}

    /*!
     * \brief EN: Reports failure asynchronously; nothing is compressed.
     *        FR: Signale un echec de facon asynchrone ; rien n est compresse.
     * \param sourceDir EN: Ignored. / FR: Ignore.
     * \param archivePath EN: Echoed back in finished(). / FR: Renvoye tel quel dans finished().
     */
    void compressDirectory(const QString &, const QString &archivePath) override;

    /*!
     * \brief EN: Nothing to cancel; the stand-in never runs.
     *        FR: Rien a annuler ; le substitut ne tourne jamais.
     */
    void cancel() override {}

    /*!
     * \brief EN: Always false; no work is ever in progress.
     *        FR: Toujours faux ; aucun travail n est jamais en cours.
     * \return EN: False. / FR: Faux.
     */
    bool isRunning()   const override { return false; }

    /*!
     * \brief EN: Always false; this backend cannot produce archives.
     *        FR: Toujours faux ; ce backend ne peut pas produire d archives.
     * \return EN: False. / FR: Faux.
     */
    bool isSupported() const override { return false; }
};

} // namespace pb
