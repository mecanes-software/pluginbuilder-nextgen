// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTask.h"
#include "IArchiver.h"

#include <QObject>

namespace pb {

/*!
 * \brief Turns a raw UAT output folder into a distributable package.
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
     * \param archiver Compression backend. Not owned; must outlive the pipeline.
     */
    explicit PostBuildPipeline(IArchiver *archiver, QObject *parent = nullptr);

    /*!
     * \brief Process the package produced by \a task.
     *
     * Emits finished() exactly once. Doing nothing (all options off) is a
     * success that yields the staging directory unchanged.
     */
    void run(const BuildTask &task);

    //! Abort as soon as the current stage allows.
    void cancel();

    bool isRunning() const { return m_running; }

    /*!
     * \brief Validate a .uplugin before a build is even attempted.
     *
     * Cheap pre-flight check: the file exists, parses as JSON, and carries
     * the fields UAT needs. Catches a typo in the path before burning several
     * minutes of compilation. Static so it can be called without a pipeline.
     *
     * \param reason Filled with a human-readable explanation on failure.
     */
    static bool validatePluginDescriptor(const QString &pluginPath, QString *reason);

signals:
    void progress(int percent);
    void log(pb::LogLevel level, const QString &message);

    /*!
     * \param producedPath Archive path when zipped, otherwise the package folder.
     */
    void finished(bool success, const QString &producedPath, const QString &error);

private:
    void startArchiving();
    void finish(bool success, const QString &producedPath, const QString &error);

    //! Delete \a subDir inside the package, reporting what happened.
    bool removePackageSubdirectory(const QString &subDir);

    IArchiver *m_archiver { nullptr };
    BuildTask  m_task;
    QString    m_archivePath;
    bool       m_running   { false };
    bool       m_cancelled { false };
};

} // namespace pb
