pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every album of the Library.
LibraryPart {
    id: page

    view: grid

    CardGrid {
        id: grid

        x: Direction.place(Theme.contentGutter, width, page.width)
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        height: page.height
        scrollBarHost: page
        scrollLaneTopMargin: page.topInset
        clip: false
        displayMarginBeginning: page.marginUnderBar
        preferredHighlightBegin: page.topInset
        preferredHighlightEnd: height
        highlightRangeMode: GridView.ApplyRange
        bottomMargin: 60 - rowGap
        minimumCardWidth: 165
        columnGap: 22
        rowGap: 26
        cardHeight: cardWidth + 9 + textHeight
        model: App.library.albums

        header: Item {
            width: grid.width
            height: page.topInset + 30 + (note.visible ? note.height : 0)

            LibraryNote {
                id: note

                y: page.topInset + 30
                width: parent.width
                visible: grid.count === 0
                whenEmpty: qsTr("Play or like some music to build your album collection.")
            }
        }

        delegate: Item {
            id: cell

            required property string kind
            required property string key
            required property string title
            required property string subtitle
            required property url artworkUrl
            required property string artworkId

            width: grid.cellWidth
            height: grid.cellHeight

            LibraryCover {
                id: cover

                anchors.left: parent.left
                width: grid.cardWidth
                kind: cell.kind
                key: cell.key
                title: cell.title
                subtitle: cell.subtitle
                artworkUrl: cell.artworkUrl
                artworkId: cell.artworkId
                onMenuRequested: (at, fromKeyboard) => cardMenu.openFor(cover, at, fromKeyboard, cell.kind, cell.key,
                                                                        cell.title)
            }
        }
    }

    LibraryCardMenu {
        id: cardMenu
    }
}
