

/*
This is a UI file (.ui.qml) that is intended to be edited in Qt Design Studio only.
It is supposed to be strictly declarative and only uses a subset of QML. If you edit
this file manually, you might introduce QML code that is not supported by Qt Design Studio.
Check out https://doc.qt.io/qtcreator/creator-quick-ui-forms.html for details on .ui.qml files.
*/
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root

    Rectangle {
        id: sidebar
        width: 318
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        color: Qt.darker(Material.background, 1.2)
        border.color: "#3a3a3a"
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 12

            Label {
                text: qsTr("Build Queue")
                font.pixelSize: 16
                font.bold: true
                Layout.fillWidth: true
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: buildQueue
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10
                    contentWidth: width

                    model: ListModel {
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                        ListElement {
                            name: "EOSAuth"
                            status: "building"
                            progress: 45
                        }
                        ListElement {
                            name: "Achievements"
                            status: "waiting"
                            progress: 0
                        }
                        ListElement {
                            name: "EOS Identity"
                            status: "completed"
                            progress: 100
                        }
                    }

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 70
                        radius: 8
                        color: "#2b2b2b"

                        Column {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 4

                            Text {
                                text: name
                                font.bold: true
                                font.pixelSize: 14
                                color: "#e6e6e6"
                            }

                            Text {
                                text: status + (status === "building" ? " " + progress + "%" : "")
                                font.pixelSize: 12
                                color: status === "building" ? "#4dabf7" : status === "completed" ? "#69db7c" : "#adb5bd"
                            }

                            ProgressBar {
                                id: progressBar
                                visible: status === "building"
                                value: progress / 100
                                width: parent.width

                                background: Rectangle {
                                    implicitWidth: 200
                                    implicitHeight: 6
                                    radius: 3
                                    color: "#3a3a3a"
                                }

                                contentItem: Item {
                                    implicitWidth: 200
                                    implicitHeight: 6

                                    Rectangle {
                                        width: progressBar.visualPosition * parent.width
                                        height: parent.height
                                        radius: 3
                                        color: "#4dabf7"
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
