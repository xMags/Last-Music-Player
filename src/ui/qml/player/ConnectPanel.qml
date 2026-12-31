pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The one place to choose where music plays, in the side panel in place of the queue:
// where it plays now, the account's other devices, and the TVs and speakers this PC finds.
Item {
    id: panel

    readonly property real edge: 16

    signal closeRequested()

    // Looks for TVs and speakers as it opens, and again while it shows.
    Timer {
        interval: 15000
        repeat: true
        triggeredOnStart: true
        running: panel.visible
        onTriggered: App.cast.scan()
    }

    AppText {
        id: title

        x: Direction.place(panel.edge + 8, width, panel.width)
        y: 8
        height: 32
        width: panel.width - 2 * (panel.edge + 8) - close.width
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Connect")
        font: Theme.connectTitle
        color: Theme.fg
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }

    IconButton {
        id: close

        x: Direction.place(panel.width - panel.edge - width, width, panel.width)
        anchors.verticalCenter: title.verticalCenter
        iconName: "close"
        iconSize: 18
        Accessible.name: qsTr("Close")
        onClicked: panel.closeRequested()
    }

    Flickable {
        id: body

        x: panel.edge
        y: title.y + title.height + 4
        width: panel.width - 2 * panel.edge
        height: help.y - y
        contentHeight: places.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        AppScrollBar.vertical: AppScrollBar {}

        WheelScroll { flickable: body }

        Column {
            id: places

            width: body.width
            bottomPadding: 12

            ConnectHeading {
                width: parent.width
                text: qsTr("Playing on")
            }

            ConnectCurrentRow {
                width: parent.width
            }

            ConnectHeading {
                width: parent.width
                visible: App.cast.deviceRows.length > 0 || devicesNote.visible
                text: qsTr("Your devices")
            }

            Repeater {
                model: App.cast.deviceRows

                ConnectDeviceRow {
                    required property var modelData

                    width: places.width
                    device: modelData
                }
            }

            ConnectNote {
                id: devicesNote

                width: parent.width
                text: App.cast.connectNote
            }

            ConnectHeading {
                width: parent.width
                visible: App.cast.castRows.length > 0 || castNote.visible
                text: qsTr("TVs and speakers")
            }

            Repeater {
                model: App.cast.castRows

                ConnectDeviceRow {
                    required property var modelData

                    width: places.width
                    device: modelData
                }
            }

            ConnectNote {
                id: castNote

                width: parent.width
                text: App.cast.castNote
            }
        }
    }

    ConnectHelp {
        id: help

        y: panel.height - height
        width: panel.width
        sidePadding: panel.edge
    }

    component ConnectHeading: PanelHeading {
        leftPadding: 8
        rightPadding: 8
        topPadding: 16
        bottomPadding: 6
        Accessible.role: Accessible.Heading
    }

    // What stands in for devices: they are being looked for, or why there are none.
    component ConnectNote: AppText {
        visible: text !== ""
        leftPadding: 8
        rightPadding: 8
        topPadding: 4
        bottomPadding: 4
        font: Theme.connectDetail
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
    }
}
