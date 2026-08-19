// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QString>

namespace pb {

/*!
 * \brief Asynchronous directory-to-archive compressor.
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
    explicit IArchiver(QObject *parent = nullptr) : QObject(parent) {}
    ~IArchiver() override = default;

    /*!
     * \brief Compress \a sourceDir into \a archivePath.
     *
     * Must emit finished() exactly once, on the caller's thread.
     */
    virtual void compressDirectory(const QString &sourceDir,
                                   const QString &archivePath) = 0;

    //! Abandon the running compression, if any.
    virtual void cancel() = 0;

    virtual bool isRunning() const = 0;

    //! False when the backend cannot actually produce archives.
    virtual bool isSupported() const = 0;

signals:
    void finished(bool success, const QString &archivePath, const QString &error);
};

/*!
 * \brief Stand-in used when no archiving backend was compiled in.
 *
 * Reports failure with an explicit reason rather than pretending to work, so
 * the pipeline can leave the package folder in place and say why.
 */
class NullArchiver : public IArchiver
{
    Q_OBJECT

public:
    explicit NullArchiver(QObject *parent = nullptr) : IArchiver(parent) {}

    void compressDirectory(const QString &, const QString &archivePath) override;
    void cancel() override {}
    bool isRunning()   const override { return false; }
    bool isSupported() const override { return false; }
};

} // namespace pb
