// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTask.h"
#include "IArchiver.h"

#include <QObject>

namespace pb {

/*!
 * \brief EN: Turns a raw UAT output folder into a distributable package.
 *        FR: Transforme un dossier de sortie UAT brut en package distribuable.
 *
 * EN: This restores the step that was lost in the rewrite. The legacy
 *     application had a single checkbox, "Prepare build for Fab
 *     distribution", whose code path was: delete Intermediate/, delete
 *     Binaries/, zip the package, delete the source folder. Every one of the
 *     five packaging options currently stored per job was persisted and then
 *     ignored, because no post-build step existed at all.
 *
 *     The behaviour is decomposed here into individual stages, with the FAB
 *     preset simply forcing the three it implies (see PackagingOptions).
 *     Stages run in order and stop at the first failure; the package folder
 *     is only deleted once its archive has actually been written, so a
 *     failed compression can never destroy a successful build.
 *
 * FR: Restaure l etape perdue lors de la reecriture. Le logiciel legacy avait
 *     une unique case, "Prepare build for Fab distribution", dont le code
 *     faisait : suppression de Intermediate/, suppression de Binaries/, zip
 *     du package, suppression du dossier source. Les cinq options de
 *     packaging stockees par job etaient toutes persistees puis ignorees,
 *     faute d une quelconque etape de post-build.
 *
 *     Le comportement est ici decompose en etapes individuelles, le preset
 *     FAB se contentant de forcer les trois qu il implique (voir
 *     PackagingOptions). Les etapes s enchainent dans l ordre et s arretent
 *     au premier echec ; le dossier du package n est supprime qu une fois son
 *     archive reellement ecrite, de sorte qu une compression ratee ne peut
 *     jamais detruire un build reussi.
 */
class PostBuildPipeline : public QObject
{
    Q_OBJECT

public:
    /*!
     * \brief EN: Creates the pipeline and subscribes to the archiver.
     *        FR: Cree le pipeline et s abonne a l archiveur.
     *
     * EN: The archiver's finished() signal is wired once here, for the whole
     *     lifetime of the pipeline, rather than per run.
     * FR: Le signal finished() de l archiveur est cable une fois ici, pour
     *     toute la duree de vie du pipeline, plutot qu a chaque execution.
     *
     * \param archiver EN: Compression backend. Not owned; must outlive the pipeline.
     *                 FR: Backend de compression. Non possede ; doit vivre plus longtemps que le pipeline.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit PostBuildPipeline(IArchiver *archiver, QObject *parent = nullptr);

    /*!
     * \brief EN: Process the package produced by \a task.
     *        FR: Traite le package produit par \a task.
     *
     * EN: Emits finished() exactly once. Doing nothing (all options off) is a
     *     success that yields the staging directory unchanged.
     * FR: Emet finished() exactement une fois. Ne rien faire (toutes options
     *     desactivees) est un succes qui rend le dossier de staging inchange.
     *
     * EN: The stages are: verify the package exists, remove Intermediate/ and
     *     Binaries/ when asked, refuse to archive an empty package, then
     *     archive. The first failure stops the chain.
     * FR: Les etapes sont : verifier que le package existe, retirer
     *     Intermediate/ et Binaries/ sur demande, refuser d archiver un package
     *     vide, puis archiver. Le premier echec arrete la chaine.
     *
     * \param task EN: Finished build task whose package must be post-processed.
     *             FR: Tache de build terminee dont le package doit etre post-traite.
     */
    void run(const BuildTask &task);

    /*!
     * \brief EN: Abort as soon as the current stage allows.
     *        FR: Interrompt des que l etape courante le permet.
     *
     * EN: A running compression is killed through the archiver, which also
     *     deletes its partial output.
     * FR: Une compression en cours est tuee via l archiveur, ce qui supprime
     *     aussi sa sortie partielle.
     */
    void cancel();

    /*!
     * \brief EN: True while run() has not yet finished or been cancelled.
     *        FR: Vrai tant que run() n a pas encore termine ou ete annule.
     * \return EN: True when the pipeline is busy. / FR: Vrai quand le pipeline est occupe.
     */
    bool isRunning() const { return m_running; }

    /*!
     * \brief EN: Validate a .uplugin before a build is even attempted.
     *        FR: Valide un .uplugin avant meme de tenter un build.
     *
     * EN: Cheap pre-flight check: the file exists, parses as JSON, and carries
     *     the fields UAT needs. Catches a typo in the path before burning several
     *     minutes of compilation. Static so it can be called without a pipeline.
     * FR: Verification prealable peu couteuse : le fichier existe, s analyse
     *     comme du JSON et porte les champs dont UAT a besoin. Attrape une faute
     *     dans le chemin avant de bruler plusieurs minutes de compilation.
     *     Statique pour pouvoir etre appelee sans pipeline.
     *
     * \param pluginPath EN: Path to the .uplugin file. / FR: Chemin du fichier .uplugin.
     * \param reason EN: Filled with a human-readable explanation on failure.
     *               FR: Rempli avec une explication lisible en cas d echec.
     * \return EN: True when the descriptor is usable. / FR: Vrai quand le descripteur est utilisable.
     */
    static bool validatePluginDescriptor(const QString &pluginPath, QString *reason);

signals:
    /*!
     * \brief EN: Coarse progress, 0-100, across the post-build stages.
     *        FR: Progression grossiere, 0-100, au fil des etapes de post-build.
     * \param percent EN: Completion percentage. / FR: Pourcentage d avancement.
     */
    void progress(int percent);

    /*!
     * \brief EN: One human-readable line about what the pipeline is doing.
     *        FR: Une ligne lisible sur ce que fait le pipeline.
     * \param level EN: Severity of the message. / FR: Severite du message.
     * \param message EN: Text to show in the job log. / FR: Texte a afficher dans le journal du job.
     */
    void log(pb::LogLevel level, const QString &message);

    /*!
     * \brief EN: Emitted exactly once per run().
     *        FR: Emis exactement une fois par run().
     *
     * EN: When archiving is disabled or unavailable, `producedPath` is the
     *     package folder; when zipped, it is the archive.
     * FR: Quand l archivage est desactive ou indisponible, `producedPath` est
     *     le dossier du package ; quand il est zippe, c est l archive.
     *
     * \param success EN: True when the package is ready to distribute.
     *                FR: Vrai quand le package est pret a distribuer.
     * \param producedPath EN: Archive path when zipped, otherwise the package folder.
     *                     FR: Chemin de l archive si zippe, sinon le dossier du package.
     * \param error EN: Failure reason, empty on success. / FR: Raison d echec, vide en cas de succes.
     */
    void finished(bool success, const QString &producedPath, const QString &error);

private:
    /*!
     * \brief EN: Builds the archive path and asks the archiver to compress.
     *        FR: Construit le chemin de l archive et demande la compression a l archiveur.
     *
     * EN: With no usable backend the folder is kept and the run still succeeds,
     *     with a warning explaining why there is no archive.
     * FR: Sans backend utilisable le dossier est conserve et l execution reussit
     *     quand meme, avec un avertissement expliquant l absence d archive.
     */
    void startArchiving();

    /*!
     * \brief EN: Publishes the terminal result exactly once.
     *        FR: Publie le resultat terminal exactement une fois.
     * \param success EN: Final outcome. / FR: Resultat final.
     * \param producedPath EN: Folder or archive to report. / FR: Dossier ou archive a rapporter.
     * \param error EN: Failure reason, empty on success. / FR: Raison d echec, vide en cas de succes.
     */
    void finish(bool success, const QString &producedPath, const QString &error);

    /*!
     * \brief EN: Delete \a subDir inside the package, reporting what happened.
     *        FR: Supprime \a subDir dans le package, en rendant compte du resultat.
     *
     * EN: An absent directory counts as success: the option asks for it to be
     *     gone, and it is. A failed removal ends the run immediately.
     * FR: Un dossier absent compte comme un succes : l option demande qu il
     *     disparaisse, et c est le cas. Un echec de suppression termine
     *     immediatement l execution.
     *
     * \param subDir EN: Name of the subdirectory, e.g. "Intermediate".
     *               FR: Nom du sous-dossier, ex. "Intermediate".
     * \return EN: True when the directory no longer exists.
     *         FR: Vrai quand le dossier n existe plus.
     */
    bool removePackageSubdirectory(const QString &subDir);

    IArchiver *m_archiver { nullptr };  ///< EN: Compression backend, not owned. / FR: Backend de compression, non possede.
    BuildTask  m_task;                  ///< EN: Task being post-processed. / FR: Tache en cours de post-traitement.
    QString    m_archivePath;           ///< EN: Archive path chosen for this run. / FR: Chemin d archive choisi pour cette execution.
    bool       m_running   { false };   ///< EN: True between run() and finish(). / FR: Vrai entre run() et finish().
    bool       m_cancelled { false };   ///< EN: True once cancel() was honoured. / FR: Vrai une fois cancel() pris en compte.
};

} // namespace pb
