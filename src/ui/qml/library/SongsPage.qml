pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every song of the library, as a table or as covers.
LibraryPart {
    id: page

    view: App.library.songsAsCovers ? (form.item as TrackListView)?.view ?? null
                                                                : (form.item as LibrarySongTable)?.view ?? null

    function openMenu(from: Item, row: int, at: point, fromKeyboard: bool) {
        App.library.prepareSongMenu("songs", row)
        menus.open(from, at.x, at.y, fromKeyboard)
    }

    Loader {
        id: form

        anchors.fill: parent
        sourceComponent: App.library.songsAsCovers ? asCovers : asTable
    }

    Component {
        id: asTable

        LibrarySongTable {
            id: table

            topInset: page.topInset
            marginUnderBar: page.marginUnderBar

            onActivated: row => App.library.playSong("songs", row)
            onLikeRequested: row => App.library.likeSong("songs", row)
            onMenuRequested: (row, at, fromKeyboard) => page.openMenu(table, row, at, fromKeyboard)
        }
    }

    Component {
        id: asCovers

        TrackListView {
            id: covers

            model: App.library.songs
            grid: true
            topInset: page.topInset
            sidePadding: Theme.contentGutter
            rightSidePadding: Theme.contentGutter + Theme.contentScrollLane
            header: Component {
                Item { height: page.topInset + 30 }
            }
            onActivated: row => App.library.playSong("songs", row)
            onLikeRequested: row => App.library.likeSong("songs", row)
            onMenuRequested: (row, at, fromKeyboard) => page.openMenu(covers, row, at, fromKeyboard)
        }
    }

    LibraryNote {
        x: Direction.place(Theme.contentGutter, width, page.width)
        y: page.topInset + 30 + (App.library.songsAsCovers ? 0 : 42)
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        visible: App.library.songs.totalCount === 0
        kindIcon: App.library.songsShown === "downloads" ? "nav-download" : "nav-songs"
        whenEmpty: {
            if (App.library.songsShown === "downloads")
                return qsTr("The songs you download show here.")
            if (App.library.songsShown === "all" && App.sourceMode === "Account")
                return qsTr("The songs in your library show here.")
            return qsTr("The songs in your music folder show here.")
        }
    }

    TrackMenus {
        id: menus
    }
}
