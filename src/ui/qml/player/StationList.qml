pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The stations to change to (App.liveRadio.stations), under `listHeader`, which scrolls
// with them and is laid out 8px inside the rows.
Item {
    id: root

    property Component listHeader: null
    property bool onDark: false

    ListView {
        id: list

        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 16
        model: App.liveRadio.stations

        header: Loader {
            x: 8
            width: list.width - 2 * 8
            sourceComponent: root.listHeader
        }

        T.ScrollBar.vertical: AppScrollBar {
            // Just outside the rows, in the panel's padding.
            parent: root
            x: Direction.place(root.width, width, root.width)
            height: root.height
            visible: root.onDark && size < 1
        }

        delegate: StationRow {
            id: row

            required property int index

            width: list.width
            onDark: root.onDark
            onClicked: App.liveRadio.play(row.index)
            onMenuRequested: (at, fromKeyboard) => {
                App.liveRadio.prepareMenu(row.index)
                menus.open(row, at.x, at.y, fromKeyboard)
            }
        }

        WheelScroll { flickable: list }
    }

    TrackMenus {
        id: menus
    }
}
