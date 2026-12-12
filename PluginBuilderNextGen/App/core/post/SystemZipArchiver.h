// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "IArchiver.h"

#include <QProcess>

namespace pb {

/*!
 * \brief EN: IArchiver built on the ZIP support shipped with the operating system.
 *        FR: IArchiver construit sur le support ZIP fourni avec le systeme d exploitation.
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
    /*!
     * \brief EN: Creates the archiver and wires its process signals.
     *        FR: Cree l archiveur et cable les signaux de son processus.
     * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
     */
    explicit SystemZipArchiver(QObject *parent = nullptr);

    /*!
     * \brief EN: Kills a child process still running, if any.
     *        FR: Tue un processus enfant encore actif, s il y en a un.
     */
    ~SystemZipArchiver() override;

    /*!
     * \brief EN: Starts bsdtar on \a sourceDir and reports through finished().
     *        FR: Lance bsdtar sur \a sourceDir et rend compte via finished().
     * \param sourceDir EN: Directory whose contents are archived.
     *                  FR: Dossier dont le contenu est archive.
     * \param archivePath EN: ZIP file to create. / FR: Fichier ZIP a creer.
     */
    void compressDirectory(const QString &sourceDir,
                           const QString &archivePath) override;

    /*!
     * \brief EN: Kills the running bsdtar process.
     *        FR: Tue le processus bsdtar en cours.
     */
    void cancel() override;

    /*!
     * \brief EN: True while bsdtar is running.
     *        FR: Vrai tant que bsdtar tourne.
     * \return EN: True when the child process is alive.
     *         FR: Vrai quand le processus enfant est actif.
     */
    bool isRunning()   const override;

    /*!
     * \brief EN: True when a system archiver was found.
     *        FR: Vrai quand un archiveur systeme a ete trouve.
     * \return EN: True when systemArchiverPath() is non-empty.
     *         FR: Vrai quand systemArchiverPath() n est pas vide.
     */
    bool isSupported() const override;

    /*!
     * \brief EN: Absolute path of the system archiver, or empty when unavailable.
     *        FR: Chemin absolu de l archiveur systeme, ou vide s il est indisponible.
     *
     * EN: Resolved from the system directory rather than PATH, so a `tar` shipped
     *     by an unrelated toolchain (Git, MSYS, WSL) cannot be picked up by
     *     accident -- those variants do not all write ZIP.
     * FR: Resolu depuis le dossier systeme plutot que PATH, afin qu un `tar`
     *     livre par une chaine d outils sans rapport (Git, MSYS, WSL) ne soit
     *     pas ramasse par accident -- ces variantes n ecrivent pas toutes du ZIP.
     *
     * \return EN: The archiver path, or an empty string.
     *         FR: Le chemin de l archiveur, ou une chaine vide.
     */
    static QString systemArchiverPath();

private:
    /*!
     * \brief EN: Converts the process outcome into a finished() signal.
     *        FR: Convertit le resultat du processus en signal finished().
     *
     * EN: A cancelled run deletes its partial archive; a failed run reports
     *     the exit code and the tail of stderr; a successful run is only
     *     successful if the archive file actually exists.
     * FR: Une execution annulee supprime son archive partielle ; une execution
     *     ratee rapporte le code de sortie et la fin de stderr ; une execution
     *     reussie ne l est que si le fichier d archive existe vraiment.
     *
     * \param exitCode EN: Process exit code. / FR: Code de sortie du processus.
     * \param status EN: Normal exit or crash. / FR: Sortie normale ou plantage.
     */
    void handleFinished(int exitCode, QProcess::ExitStatus status);

    QProcess *m_process { nullptr };  ///< EN: bsdtar child process. / FR: Processus enfant bsdtar.
    QString   m_archivePath;          ///< EN: Archive requested by the caller. / FR: Archive demandee par l appelant.
    QString   m_stderrTail;           ///< EN: Last 2 KB of bsdtar stderr. / FR: Deux derniers Ko de stderr de bsdtar.
    bool      m_cancelled { false };  ///< EN: True when cancel() killed the run. / FR: Vrai quand cancel() a tue l execution.
};

} // namespace pb
