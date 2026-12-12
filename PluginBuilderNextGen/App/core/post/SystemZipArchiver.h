// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "IArchiver.h"

#include <QProcess>

namespace pb {

/*!
 * \brief IArchiver built on the ZIP support shipped with the operating system.
 *
 * EN: Windows 10 (1803) and later include bsdtar as `System32\tar.exe`, which
 *     writes genuine ZIP archives -- verified here by having Windows' own
 *     Expand-Archive read one back. That makes it the cheapest correct
 *     backend available, and it is what this class drives.
 *
 *     Why not the alternatives:
 *       - The legacy `zipper.exe` was a PyInstaller-packaged Python script
 *         shipped beside the application, launched as an external process and
 *         waited on synchronously, freezing the UI for the whole compression.
 *       - QuaZip is a fine library, but its CMake package hard-requires BZip2
 *         even for consumers of the shared build that never touch a BZ2_
 *         symbol, which makes it fragile to depend on.
 *       - Vendoring a compressor would add third-party sources to maintain.
 *
 *     The result: no third-party dependency, no DLL to ship, no Python, and
 *     the work still happens off the UI thread because QProcess is async.
 *     Cancellation is real -- the child process is terminated and the partial
 *     archive deleted.
 *
 * FR: Windows 10 (1803) et suivants incluent bsdtar sous `System32\tar.exe`,
 *     qui ecrit de veritables archives ZIP -- verifie ici en faisant relire
 *     l une d elles par Expand-Archive de Windows. C est donc le backend
 *     correct le moins couteux disponible, et c est celui que pilote cette
 *     classe.
 *
 *     Pourquoi pas les alternatives :
 *       - Le `zipper.exe` du legacy etait un script Python empaquete par
 *         PyInstaller, livre a cote de l application, lance en processus
 *         externe et attendu de facon synchrone, gelant l UI pendant toute la
 *         compression.
 *       - QuaZip est une bonne bibliotheque, mais son package CMake exige
 *         imperativement BZip2, y compris pour les consommateurs de la
 *         version partagee qui ne touchent aucun symbole BZ2_, ce qui en fait
 *         une dependance fragile.
 *       - Vendoriser un compresseur ajouterait des sources tierces a
 *         maintenir.
 *
 *     Resultat : aucune dependance tierce, aucune DLL a livrer, pas de
 *     Python, et le travail reste hors du thread UI puisque QProcess est
 *     asynchrone. L annulation est reelle : le processus enfant est arrete et
 *     l archive partielle supprimee.
 */
class SystemZipArchiver : public IArchiver
{
    Q_OBJECT

public:
    explicit SystemZipArchiver(QObject *parent = nullptr);
    ~SystemZipArchiver() override;

    void compressDirectory(const QString &sourceDir,
                           const QString &archivePath) override;
    void cancel() override;
    bool isRunning()   const override;
    bool isSupported() const override;

    /*!
     * \brief Absolute path of the system archiver, or empty when unavailable.
     *
     * Resolved from the system directory rather than PATH, so a `tar` shipped
     * by an unrelated toolchain (Git, MSYS, WSL) cannot be picked up by
     * accident -- those variants do not all write ZIP.
     */
    static QString systemArchiverPath();

private:
    void handleFinished(int exitCode, QProcess::ExitStatus status);

    QProcess *m_process { nullptr };
    QString   m_archivePath;
    QString   m_stderrTail;
    bool      m_cancelled { false };
};

} // namespace pb
