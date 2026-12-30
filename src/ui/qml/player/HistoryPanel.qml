pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The songs played (App.history), the latest first under the day they were played.
Item {
    id: panel

    Component.onCompleted: App.history.shown = true
    Component.onDestruction: App.history.shown = false

    // The rows reach 8px past the text on each side.
    ListView {
        id: list

        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        keyNavigationEnabled: true
        currentIndex: -1
        bottomMargin: 16
        model: App.history.songs

        section.property: "playedDay"
        section.delegate: PanelHeading {
            required property string section

            x: 8
            width: list.width - 2 * 8
            topPadding: 10
            bottomPadding: 8
            text: section
        }

        delegate: HistoryRow {
            id: row

            required property int index

            width: list.width
            onClicked: App.history.play(row.index)
            onMenuRequested: (at, fromKeyboard) => {
                App.history.prepareMenu(row.index)
                menus.open(row, at.x, at.y, fromKeyboard)
            }
        }

        WheelScroll { flickable: list }
    }

    SidePanelNote {
        visible: list.count === 0
        text: qsTr("The songs you play show here.")
    }

    TrackMenus {
        id: menus
    }
}
