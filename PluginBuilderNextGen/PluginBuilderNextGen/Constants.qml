pragma Singleton
import QtQuick

/*
 * Constantes de design du projet.
 *
 * Ce fichier importait QtQuick.Studio.Application pour exposer un
 * StudioApplication charge de resoudre un dossier de polices. C etait la
 * seule dependance de l application vers les composants Qt Design Studio
 * vendorises dans Dependencies/Components/, et elle coutait cher : ces
 * composants generent des cibles aux noms tres longs, dont les fichiers moc
 * depassaient la limite Windows de 260 caracteres des que le dossier de build
 * se trouvait dans une arborescence un peu profonde -- le build echouait alors
 * sur un ".moc: No such file or directory" qui n avait rien a voir avec le
 * code.
 *
 * Aucune police personnalisee n etant chargee par le projet, l import a ete
 * retire. Pour en ajouter une, preferer FontLoader ou QFontDatabase plutot que
 * de reintroduire la dependance.
 */
QtObject {
    readonly property int width: 1920
    readonly property int height: 1080

    property string relativeFontDirectory: "fonts"

    /* Edit this comment to add your custom font */
    readonly property font font: Qt.font({
                                             family: Qt.application.font.family,
                                             pixelSize: Qt.application.font.pixelSize
                                         })
    readonly property font largeFont: Qt.font({
                                                  family: Qt.application.font.family,
                                                  pixelSize: Qt.application.font.pixelSize * 1.6
                                              })

    readonly property color backgroundColor: "#EAEAEA"
}
