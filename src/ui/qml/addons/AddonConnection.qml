pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The app and an addon with the line between them: grey dots to an empty
// place, accent dots once the addon is found, and a green line with a tick
// when it is connected.
Item {
    id: connection

    // The addon found; its name picks its picture.
    property string addonName: ""
    property bool found: false
    property bool connected: false

    readonly property int fade: Motion.reduced ? 0 : 220

    implicitWidth: row.implicitWidth
    implicitHeight: 72
    Accessible.ignored: true

    RowLayout {
        id: row

        anchors.centerIn: parent
        spacing: 12

        BrandMark {
            size: 72
        }

        Item {
            Layout.preferredWidth: 110
            Layout.preferredHeight: 30

            Row {
                anchors.centerIn: parent
                spacing: 2
                opacity: connection.connected ? 0 : 1

                Behavior on opacity { NumberAnimation { duration: connection.fade } }

                Repeater {
                    model: 27

                    Rectangle {
                        width: 2
                        height: 2
                        radius: 1
                        color: connection.found ? Theme.accentColor : AddonsStyle.dash

                        Behavior on color { ColorAnimation { duration: connection.fade } }
                    }
                }
            }

            RowLayout {
                anchors.fill: parent
                spacing: 8
                opacity: connection.connected ? 1 : 0

                Behavior on opacity { NumberAnimation { duration: connection.fade } }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 2
                    color: AddonsStyle.ready
                }

                Rectangle {
                    implicitWidth: 30
                    implicitHeight: 30
                    radius: 15
                    color: AddonsStyle.ready

                    Icon {
                        anchors.centerIn: parent
                        name: "check"
                        size: 18
                        color: Theme.surface
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 2
                    color: AddonsStyle.ready
                }
            }
        }

        Item {
            Layout.preferredWidth: 72
            Layout.preferredHeight: 72

            DashedFrame {
                anchors.fill: parent
                visible: !connection.found
                radius: AddonsStyle.cardRadius
                color: AddonsStyle.dash

                Icon {
                    anchors.centerIn: parent
                    name: "plug"
                    size: 30
                    color: AddonsStyle.quietText
                }
            }

            AppRectangularShadow {
                anchors.fill: parent
                visible: connection.found
                offset.y: 8
                blur: 20
                radius: AddonsStyle.cardRadius
                color: Qt.rgba(0, 0, 0, 0.18)
            }

            ArtTile {
                anchors.fill: parent
                visible: connection.found
                radius: AddonsStyle.cardRadius
                artworkId: connection.addonName
            }
        }
    }
}
