// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#include "IArchiver.h"
#include "SystemZipArchiver.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

namespace pb {

// ── NullArchiver ──────────────────────────────────────────────────────────

/*!
 * \brief EN: Fails on the next event-loop turn, like a real backend would.
 *        FR: Echoue au tour suivant de la boucle d evenements, comme le ferait un vrai backend.
 * \param archivePath EN: Echoed back in finished(). / FR: Renvoye tel quel dans finished().
 */
void NullArchiver::compressDirectory(const QString &, const QString &archivePath)
{
    // EN: Answer asynchronously so callers observe the same signal ordering as
    //     with a real backend: finished() never fires before the call returns.
    // FR: Repondre de facon asynchrone pour que les appelants observent le meme
    //     ordre de signaux qu avec un vrai backend : finished() n est jamais emis
    //     avant le retour de l appel.
    QTimer::singleShot(0, this, [this, archivePath]() {
        emit finished(false, archivePath,
                      QStringLiteral("Archiving is unavailable on this system."));
    });
}

// ── SystemZipArchiver ─────────────────────────────────────────────────────

/*!
 * \brief EN: Creates the child process and connects its three useful signals.
 *        FR: Cree le processus enfant et connecte ses trois signaux utiles.
 *
 * EN: `finished` converts the outcome, `readyReadStandardError` keeps a bounded
 *     tail for diagnostics, and `errorOccurred` covers the case where the
 *     program never starts at all (in which case `finished` may never fire).
 * FR: `finished` convertit le resultat, `readyReadStandardError` conserve une
 *     fin bornee pour le diagnostic, et `errorOccurred` couvre le cas ou le
 *     programme ne demarre pas du tout (auquel cas `finished` peut ne jamais
 *     etre emis).
 *
 * \param parent EN: Optional QObject parent. / FR: Parent QObject facultatif.
 */
SystemZipArchiver::SystemZipArchiver(QObject *parent)
    : IArchiver(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::finished,
            this, &SystemZipArchiver::handleFinished);

    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        // EN: Keep only the tail: bsdtar can be chatty, and the useful part of a
        //     failure is always the last thing it said.
        // FR: Ne garder que la fin : bsdtar peut etre bavard, et la partie utile
        //     d un echec est toujours la derniere chose qu il a dite.
        m_stderrTail += QString::fromLocal8Bit(m_process->readAllStandardError());
        if (m_stderrTail.size() > 2000)
            m_stderrTail = m_stderrTail.right(2000);
    });

    connect(m_process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                // EN: Other process errors are followed by finished(); only a failed
                //     start needs its own report, or the run would never complete.
                // FR: Les autres erreurs de processus sont suivies de finished() ;
                //     seul un demarrage rate exige son propre rapport, sinon
                //     l execution ne se terminerait jamais.
                if (error != QProcess::FailedToStart)
                    return;
                emit finished(false, m_archivePath,
                              QStringLiteral("Could not start the system archiver: ")
                                  + m_process->errorString());
            });
}

/*!
 * \brief EN: Stops a child that outlived the object.
 *        FR: Arrete un enfant qui a survecu a l objet.
 *
 * EN: The signals are disconnected first so a dying process cannot re-enter
 *     handleFinished() while the object is being destroyed; the bounded wait
 *     keeps shutdown from hanging on a stuck tar.
 * FR: Les signaux sont d abord deconnectes pour qu un processus mourant ne
 *     puisse pas rentrer dans handleFinished() pendant la destruction de l objet ;
 *     l attente bornee evite que l arret ne se bloque sur un tar coince.
 */
SystemZipArchiver::~SystemZipArchiver()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

/*!
 * \brief EN: Locates the platform's bsdtar.
 *        FR: Localise le bsdtar de la plateforme.
 *
 * EN: On Windows the path is fixed to System32/tar.exe. Elsewhere bsdtar is
 *     looked up by name; GNU tar is rejected because it cannot write ZIP
 *     through -a.
 * FR: Sous Windows le chemin est fixe a System32/tar.exe. Ailleurs bsdtar est
 *     recherche par nom ; GNU tar est rejete car il ne sait pas ecrire du ZIP
 *     via -a.
 *
 * \return EN: The archiver path, or an empty string when none is available.
 *         FR: Le chemin de l archiveur, ou une chaine vide quand aucun n est disponible.
 */
QString SystemZipArchiver::systemArchiverPath()
{
#ifdef Q_OS_WIN
    // EN: Resolved from the system directory on purpose: a `tar` from Git, MSYS
    //     or WSL may be first on PATH and does not necessarily write ZIP.
    // FR: Resolu depuis le dossier systeme a dessein : un `tar` de Git, MSYS ou
    //     WSL peut etre en tete de PATH et n ecrit pas forcement du ZIP.
    const QString candidate =
        QDir::fromNativeSeparators(qEnvironmentVariable("SystemRoot",
                                                        QStringLiteral("C:/Windows")))
        + QStringLiteral("/System32/tar.exe");
    return QFileInfo::exists(candidate) ? QDir::toNativeSeparators(candidate) : QString();
#else
    // EN: bsdtar writes ZIP through -a; GNU tar does not, so require bsdtar.
    // FR: bsdtar ecrit du ZIP via -a ; GNU tar non, donc bsdtar est exige.
    const QString found = QStandardPaths::findExecutable(QStringLiteral("bsdtar"));
    return found;
#endif
}

/*!
 * \brief EN: Backend availability, derived from the archiver path.
 *        FR: Disponibilite du backend, derivee du chemin de l archiveur.
 * \return EN: True when systemArchiverPath() found something.
 *         FR: Vrai quand systemArchiverPath() a trouve quelque chose.
 */
bool SystemZipArchiver::isSupported() const
{
    return !systemArchiverPath().isEmpty();
}

/*!
 * \brief EN: Reports whether the child process is alive.
 *        FR: Indique si le processus enfant est actif.
 * \return EN: True while QProcess is not in the NotRunning state.
 *         FR: Vrai tant que QProcess n est pas dans l etat NotRunning.
 */
bool SystemZipArchiver::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

/*!
 * \brief EN: Validates the request, then launches bsdtar.
 *        FR: Valide la demande, puis lance bsdtar.
 *
 * EN: Every early failure is reported through a zero-delay timer rather than a
 *     direct emit, so the caller always connects to finished() before it fires.
 *     The previous archive is removed because bsdtar would otherwise append or
 *     refuse. Top-level entries are listed explicitly (rather than passing ".")
 *     so the ZIP opens correctly in Windows Explorer; see the note below.
 * FR: Chaque echec precoce est signale via un timer a delai nul plutot qu un
 *     emit direct, afin que l appelant ait toujours connecte finished() avant
 *     son emission. L archive precedente est supprimee car sinon bsdtar
 *     ajouterait ou refuserait. Les entrees de premier niveau sont listees
 *     explicitement (plutot que ".") pour que le ZIP s ouvre correctement dans
 *     l Explorateur Windows ; voir la note ci-dessous.
 *
 * \param sourceDir EN: Directory whose contents are archived.
 *                  FR: Dossier dont le contenu est archive.
 * \param archivePath EN: ZIP file to create. / FR: Fichier ZIP a creer.
 */
void SystemZipArchiver::compressDirectory(const QString &sourceDir,
                                          const QString &archivePath)
{
    m_archivePath = archivePath;
    m_cancelled   = false;
    m_stderrTail.clear();

    auto failLater = [this, archivePath](const QString &why) {
        QTimer::singleShot(0, this, [this, archivePath, why]() {
            emit finished(false, archivePath, why);
        });
    };

    if (isRunning()) {
        failLater(QStringLiteral("Archiver is already busy."));
        return;
    }

    const QString tool = systemArchiverPath();
    if (tool.isEmpty()) {
        failLater(QStringLiteral("No system archiver available; the package was "
                                 "left as a folder."));
        return;
    }

    const QFileInfo sourceInfo(sourceDir);
    if (!sourceInfo.exists() || !sourceInfo.isDir()) {
        failLater(QStringLiteral("Nothing to archive, folder not found: ") + sourceDir);
        return;
    }

    QDir{}.mkpath(QFileInfo(archivePath).absolutePath());

    // EN: Remove any leftover from a previous attempt: bsdtar would otherwise
    //     refuse or append.
    // FR: Retirer tout residu d une tentative precedente : sinon bsdtar
    //     refuserait ou ajouterait a la suite.
    QFile::remove(archivePath);

    // EN: The top-level entries are named explicitly rather than passing ".".
    // FR: Les entrees de premier niveau sont nommees explicitement plutot que via ".".
    //
    // EN: `-C dir .` stores entries as "./", "./Binaries/", "./Plugin.uplugin".
    //     The archive is perfectly valid -- .NET and bsdtar both read every
    //     entry -- but Windows Explorer treats the leading "./" as a directory
    //     named "." and shows the archive as empty. Someone double-clicking
    //     the zip sees nothing at all, which for a distributable artifact is
    //     indistinguishable from a broken build.
    //
    //     Listing the entries gives "Binaries/", "Plugin.uplugin", the layout
    //     FAB expects and the one the legacy Python zipper produced through
    //     os.path.relpath.
    //
    // FR: `-C dir .` enregistre les entrees sous "./", "./Binaries/",
    //     "./Plugin.uplugin". L archive est parfaitement valide -- .NET comme
    //     bsdtar en lisent toutes les entrees -- mais l Explorateur Windows
    //     interprete le "./" initial comme un dossier nomme "." et affiche
    //     l archive comme vide. Qui double-clique sur le zip ne voit rien, ce
    //     qui, pour un artefact destine a la distribution, ne se distingue pas
    //     d un build casse.
    //
    //     Enumerer les entrees donne "Binaries/", "Plugin.uplugin" : la
    //     structure attendue par FAB, et celle que produisait le zipper Python
    //     du legacy via os.path.relpath.
    const QStringList topLevel =
        QDir(sourceInfo.absoluteFilePath())
            .entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);

    if (topLevel.isEmpty()) {
        failLater(QStringLiteral("Nothing to archive: %1 is empty.").arg(sourceDir));
        return;
    }

    QStringList args {
        QStringLiteral("-a"),                                   // EN: format from the extension / FR: format deduit de l extension
        QStringLiteral("-c"),                                   // EN: create / FR: creer
        QStringLiteral("-f"), QDir::toNativeSeparators(archivePath),
        QStringLiteral("-C"), QDir::toNativeSeparators(sourceInfo.absoluteFilePath())
    };
    args += topLevel;

    m_process->setProgram(tool);
    m_process->setArguments(args);
    m_process->start();
}

/*!
 * \brief EN: Kills the child, flagging the run as cancelled.
 *        FR: Tue l enfant, en marquant l execution comme annulee.
 */
void SystemZipArchiver::cancel()
{
    if (!isRunning())
        return;
    m_cancelled = true;
    m_process->kill();   // EN: bsdtar has no cooperative abort. / FR: bsdtar n a pas d abandon cooperatif.
}

/*!
 * \brief EN: Turns the process result into a single finished() signal.
 *        FR: Transforme le resultat du processus en un unique signal finished().
 *
 * EN: Success requires a normal exit, code 0, and an archive that exists. In
 *     every other case the partial archive is removed first: shipping a
 *     truncated ZIP is worse than shipping nothing, because the consumer
 *     cannot tell it apart from a complete one.
 * FR: Le succes exige une sortie normale, un code 0 et une archive existante.
 *     Dans tous les autres cas l archive partielle est d abord supprimee :
 *     livrer un ZIP tronque est pire que ne rien livrer, car le destinataire ne
 *     peut pas le distinguer d un fichier complet.
 *
 * \param exitCode EN: Process exit code. / FR: Code de sortie du processus.
 * \param status EN: Normal exit or crash. / FR: Sortie normale ou plantage.
 */
void SystemZipArchiver::handleFinished(int exitCode, QProcess::ExitStatus status)
{
    if (m_cancelled) {
        // EN: A truncated archive is worse than no archive at all.
        // FR: Une archive tronquee est pire que pas d archive du tout.
        QFile::remove(m_archivePath);
        emit finished(false, m_archivePath, QStringLiteral("Archiving cancelled"));
        return;
    }

    const bool ok = (status == QProcess::NormalExit)
                 && exitCode == 0
                 && QFileInfo::exists(m_archivePath);

    if (ok) {
        emit finished(true, m_archivePath, QString());
        return;
    }

    QFile::remove(m_archivePath);

    QString why = QStringLiteral("Archiving failed (exit code %1)").arg(exitCode);
    if (!m_stderrTail.trimmed().isEmpty())
        why += QStringLiteral(": ") + m_stderrTail.trimmed();

    emit finished(false, m_archivePath, why);
}

} // namespace pb
