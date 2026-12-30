pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// What was played, the latest first under its day; in another order without the days.
LibraryPart {
    id: page

    view: list
    readonly property bool byDay: App.library.historySort === "Relevance"

    ListView {
        id: list

        x: Direction.place(Theme.contentGutter, width, page.width)
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        height: page.height
        displayMarginBeginning: page.marginUnderBar
        preferredHighlightBegin: page.topInset
        preferredHighlightEnd: height
        highlightRangeMode: ListView.ApplyRange
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        keyNavigationEnabled: true
        currentIndex: -1
        bottomMargin: 60
        model: App.library.history

        header: Item {
            width: list.width
            height: page.topInset + (note.visible ? 30 + note.height : page.byDay ? 0 : 20)

            LibraryNote {
                id: note

                y: page.topInset + 30
                width: parent.width
                visible: list.count === 0
                whenEmpty: qsTr("The songs you play show here.")
            }
        }

        section.property: page.byDay ? "playedDay" : ""
        section.delegate: LibraryHeading {
            required property string section

            width: list.width
            topPadding: 30
            bottomPadding: 6
            text: section
        }

        delegate: SongLine {
            id: line

            required property int index

            width: list.width
            onClicked: App.library.playSong("history", line.index)
            onLikeRequested: App.library.likeSong("history", line.index)
            onMenuRequested: (at, fromKeyboard) => {
                App.library.prepareSongMenu("history", line.index)
                menus.open(line, at.x, at.y, fromKeyboard)
            }
        }

        AppScrollBar.vertical: AppScrollBar {
            parent: page
            x: Direction.place(page.width - width, width, page.width)
            height: page.height
            laneTopMargin: page.topInset
            visible: size < 1
        }

        WheelScroll { flickable: list }
    }

    TrackMenus {
        id: menus
    }
}
