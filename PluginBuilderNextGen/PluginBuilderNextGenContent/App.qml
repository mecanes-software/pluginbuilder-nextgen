import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import PluginBuilderNextGen

ApplicationWindow {
    id: main
    width: 800
    height: 720
    minimumWidth: 800
    minimumHeight: 700
    visible: true
    title: "PluginBuilderNextGen"

    Material.theme: Material.Dark

    onWidthChanged: {
        console.log("Width changed:", width)
    }

    onHeightChanged: {
        console.log("Height changed:", height)
    }

    menuBar: MenuBar {

        // FILE
        Menu {
            title: "File"

            MenuItem {
                text: "Exit"
                icon.name: "application-exit"
            }
        }

        // Queue
        Menu {
            title: "Queue"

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

    Rectangle {
        anchors.fill: parent
        color: Material.background
    }

    MainScreen {
        anchors.fill: parent
    }
}
