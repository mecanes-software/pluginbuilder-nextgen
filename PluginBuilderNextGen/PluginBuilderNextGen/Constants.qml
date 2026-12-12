pragma Singleton
import QtQuick

/*
 * EN: Project design constants.
 *
 *     This file used to import QtQuick.Studio.Application in order to expose a
 *     StudioApplication in charge of resolving a font folder. It was the
 *     application's only dependency on the Qt Design Studio components
 *     vendored under Dependencies/Components/, and it was expensive: those
 *     components generate targets with very long names, whose moc files
 *     exceeded the Windows 260-character limit as soon as the build folder sat
 *     a little deep in the tree -- the build then failed on a
 *     ".moc: No such file or directory" that had nothing to do with the code.
 *
 *     As no custom font is loaded by the project, the import was removed. To
 *     add one, prefer FontLoader or QFontDatabase rather than reintroducing
 *     the dependency.
 *
 * FR: Constantes de design du projet.
 *
 *     Ce fichier importait QtQuick.Studio.Application pour exposer un
 *     StudioApplication charge de resoudre un dossier de polices. C etait la
 *     seule dependance de l application vers les composants Qt Design Studio
 *     vendorises dans Dependencies/Components/, et elle coutait cher : ces
 *     composants generent des cibles aux noms tres longs, dont les fichiers moc
 *     depassaient la limite Windows de 260 caracteres des que le dossier de build
 *     se trouvait dans une arborescence un peu profonde -- le build echouait alors
 *     sur un ".moc: No such file or directory" qui n avait rien a voir avec le
 *     code.
 *
 *     Aucune police personnalisee n etant chargee par le projet, l import a ete
 *     retire. Pour en ajouter une, preferer FontLoader ou QFontDatabase plutot que
 *     de reintroduire la dependance.
 */
QtObject {
    // EN: Design reference width, in pixels (used by the design tool).
    // FR: Largeur de reference du design, en pixels (utilisee par l outil de design).
    readonly property int width: 1920
    // EN: Design reference height, in pixels.
    // FR: Hauteur de reference du design, en pixels.
    readonly property int height: 1080

    // EN: Folder holding custom fonts, relative to the module; none is loaded today.
    // FR: Dossier des polices personnalisees, relatif au module ; aucune n est chargee aujourd hui.
    property string relativeFontDirectory: "fonts"

    /*
     * EN: Edit this comment to add your custom font.
     * FR: Modifier ce commentaire pour ajouter une police personnalisee.
     */
    readonly property font font: Qt.font({
                                             family: Qt.application.font.family,
                                             pixelSize: Qt.application.font.pixelSize
                                         })
    // EN: Same family, sized 1.6x for titles.
    // FR: Meme famille, a 1,6x pour les titres.
    readonly property font largeFont: Qt.font({
                                                  family: Qt.application.font.family,
                                                  pixelSize: Qt.application.font.pixelSize * 1.6
                                              })

    // EN: Fallback background colour used by design previews.
    // FR: Couleur de fond de repli utilisee par les apercus de design.
    readonly property color backgroundColor: "#EAEAEA"
}
