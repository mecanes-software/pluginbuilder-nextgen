pragma Singleton
import QtQuick
import QtQuick.Studio.Application

/*
 * EN: Constants.qml — singleton exposing design-time constants used by Qt Design
 *     Studio and by the generated project: reference canvas size, font
 *     directory, base fonts and the StudioApplication helper.
 * FR: Constants.qml — singleton exposant les constantes de conception utilisées
 *     par Qt Design Studio et par le projet généré : taille de canvas de
 *     référence, dossier de polices, polices de base et helper
 *     StudioApplication.
 */
QtObject {
    // EN: Reference artboard size used by Design Studio, not a runtime window
    //     constraint.
    // FR: Taille de planche de référence utilisée par Design Studio, pas une
    //     contrainte de fenêtre à l'exécution.
    readonly property int width: 1920
    readonly property int height: 1080

    // EN: Folder (relative to the content directory) scanned for custom fonts by
    //     StudioApplication.
    // FR: Dossier (relatif au répertoire de contenu) scanné pour les polices
    //     personnalisées par StudioApplication.
    property string relativeFontDirectory: "fonts"

    /*
     * EN: Edit this comment to add your custom font
     * FR: Modifiez ce commentaire pour ajouter votre police personnalisée
     */
    /*
     * EN: Default font derived from the platform application font; largeFont is
     *     the same family scaled by 1.6 for headings.
     * FR: Police par défaut dérivée de la police applicative de la plateforme ;
     *     largeFont est la même famille mise à l'échelle 1.6 pour les titres.
     */
    readonly property font font: Qt.font({
                                             family: Qt.application.font.family,
                                             pixelSize: Qt.application.font.pixelSize
                                         })
    readonly property font largeFont: Qt.font({
                                                  family: Qt.application.font.family,
                                                  pixelSize: Qt.application.font.pixelSize * 1.6
                                              })

    // EN: Neutral light background used by Design Studio previews (the runtime
    //     app overrides it with its own dark palette).
    // FR: Fond clair neutre utilisé par les aperçus Design Studio (l'application
    //     à l'exécution le remplace par sa propre palette sombre).
    readonly property color backgroundColor: "#EAEAEA"


    /*
     * EN: StudioApplication instance that loads fonts from
     *     ../PluginBuilderNextGenContent/fonts. Must be declared last because it
     *     depends on relativeFontDirectory above.
     * FR: Instance StudioApplication qui charge les polices depuis
     *     ../PluginBuilderNextGenContent/fonts. Doit être déclarée en dernier car
     *     elle dépend de relativeFontDirectory ci-dessus.
     */
    property StudioApplication application: StudioApplication {
        fontPath: Qt.resolvedUrl("../PluginBuilderNextGenContent/" + relativeFontDirectory)
    }
}
