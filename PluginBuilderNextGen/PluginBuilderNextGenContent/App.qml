import QtQuick
import PluginBuilderNextGen

Window {
    width: mainScreen.width
    height: mainScreen.height

    visible: true
    title: "PluginBuilderNextGen"

    MainScreen {
        id: mainScreen
        anchors.centerIn: parent
    }
}
