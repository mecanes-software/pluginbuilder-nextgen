import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import PluginBuilderNextGen

ApplicationWindow {
    id: main
    width: 1920
    height: 1080
    visible: true
    title: "PluginBuilderNextGen"

    Material.theme: Material.Dark

    menuBar: MenuBar {
        font.pixelSize: 30

        // FILE
        Menu {
            title: "File"
            font.pixelSize: 25

            MenuItem {
                text: "Exit"
                icon.name: "application-exit"
            }
        }

        // Queue
        Menu {
            title: "Queue"
            font.pixelSize: 25
            width: 250

            MenuItem {
                text: "Add"
                icon.name: "list-add"
            }
            MenuItem {
                text: "Start"
                icon.name: "media-playback-start"
            }
            MenuItem {
                text: "Pause"
                icon.name: "media-playback-pause"
            }
            MenuItem {
                text: "Cancel Running"
                icon.name: "media-playback-stop"
            }
            MenuItem {
                text: "Clear"
                icon.name: "edit-clear"
            }
        }

        //DATA
        Menu {
            title: "Data"
            font.pixelSize: 25

            MenuItem {
                text: "Export"
                icon.name: "document-save"
            }

            MenuItem {
                text: "Import"
                icon.name: "document-open"
            }

            MenuItem {
                text: "Reset"
                icon.name: "view-refresh"
            }
        }

        //TOOLS
        Menu {
            title: "Tools"
            font.pixelSize: 25
            width: 300

            MenuItem {
                text: "Open Logs Folder"
                icon.name: "folder-open"
            }

            MenuItem {
                text: "Settings"
                icon.name: "document-properties"
            }
        }

        //HELP
        Menu {
            title: "Help / Infos"
            font.pixelSize: 25
            width: 300

            MenuItem {
                text: "Documentation"
                icon.name: "address-book-new"
            }

            MenuItem {
                text: "Report Issue"
                icon.name: "dialog-warning"
            }

            MenuItem {
                text: "Check Update"
                icon.name: "system-software-update"
            }

            MenuItem {
                text: "About Us"
                icon.name: "help-about"
            }
        }
    }

    MainScreen {
        anchors.fill: parent
    }
}
