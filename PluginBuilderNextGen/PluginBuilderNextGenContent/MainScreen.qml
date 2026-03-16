import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Qt.labs.platform
import "UI"

MainScreenForm{
    Connections {
        target: browseBtnPluginPath

        function onClicked(mouse) {
            pluginFileDialog.open()
        }
    }

    Connections{
        target: browseBtnPluginDistPath

        function onClicked(mouse) {
            pluginDistFolderDialog.open()
        }
    }

    FileDialog {
        id: pluginFileDialog
        nameFilters: ["Plugin file (*.uplugin)"]
        onAccepted: {
            pluginFilePath.text = urlToPath(pluginFileDialog.file)
        }
    }

    FolderDialog {
        id: pluginDistFolderDialog

        onAccepted: {
            pluginDistPath.text = urlToPath(pluginDistFolderDialog.folder)
            console.log("Path : " + urlToPath(pluginDistFolderDialog.folder))
        }
    }


    // FUNCTION
    function urlToPath(url) {
        return decodeURIComponent(url.toString().replace("file:///", ""))
    }
}
