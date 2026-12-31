pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Found songs, videos or stations as rows on the page, and placeholders after them for
// those still to come.
Item {
    id: table

    property alias model: rows.model
    property int placeholders: 0
    readonly property int count: rows.count + table.placeholders
    // Which of the results it shows (SearchViewModel::playSong).
    required property string list
    // The page's song menu.
    required property TrackMenus menu

    readonly property pageLook look: Theme.pageLook("transparent", Theme.page, Theme.dark)

    height: column.implicitHeight

    InViewWatch {
        id: tableInView

        target: table
    }

    Column {
        id: column

        width: parent.width

        Repeater {
            id: rows

            CollectionSongRow {
                id: songRow

                required property int index

                width: column.width
                look: table.look
                contentActive: songRow.visible && (songRow.index === 0 || songRow.y > 0)
                    && tableInView.overlaps(songRow.y, songRow.height)
                onClicked: App.search.playSong(table.list, songRow.index)
                onLikeRequested: App.search.likeSong(table.list, songRow.index)
                onMenuRequested: (at, fromKeyboard) => {
                    App.search.prepareSongMenu(table.list, songRow.index)
                    table.menu.open(songRow, at.x, at.y, fromKeyboard)
                }
            }
        }

        SkeletonSongs {
            width: column.width
            bandColor: Theme.page
            visible: table.placeholders > 0
            rows: table.placeholders
        }
    }
}
