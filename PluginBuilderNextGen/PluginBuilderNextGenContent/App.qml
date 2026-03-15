import QtQuick
import QtQuick.Controls.Material
import PluginBuilderNextGen

Window {
    id: main
    width: 1920
    height: 1080
    visible: true
    title: "PluginBuilderNextGen"

    Material.theme: Material.Dark

    MainScreen {
        id: mainScreen
        anchors.fill: parent
    }
}
