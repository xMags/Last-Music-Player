pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A short table of found songs, videos or stations: the rounded surface with rows, and
// placeholders after them for those still to come.
Rectangle {
    id: table

    property alias model: rows.model
    property int placeholders: 0
    readonly property int count: rows.count + table.placeholders
    // Which of the results it shows (SearchViewModel::playSong).
    required property string list
    // The page's song menu.
    required property TrackMenus menu

    height: column.implicitHeight
    radius: 12
    color: Theme.surface
    border.width: 1
    border.color: Theme.stroke

    InViewWatch {
        id: tableInView

        target: table
    }

    // The first and last rows round their own corners (TrackRow); a
    // clip here would cut to the square box and leave their fills and
    // the last divider poking past the rounded corners.
    Column {
        id: column

        width: parent.width

        Repeater {
            id: rows

            TrackRow {
                id: songRow

                required property int index

                width: column.width
                contentActive: songRow.visible && (songRow.index === 0 || songRow.y > 0)
                    && tableInView.overlaps(songRow.y, songRow.height)
                roundTop: songRow.index === 0
                roundBottom: songRow.index === table.count - 1
                onClicked: App.search.playSong(table.list, songRow.index)
                onLikeRequested: App.search.likeSong(table.list, songRow.index)
                onMenuRequested: (at, fromKeyboard) => {
                    App.search.prepareSongMenu(table.list, songRow.index)
                    table.menu.open(songRow, at.x, at.y, fromKeyboard)
                }
            }
        }

        SkeletonRowList {
            width: column.width
            visible: table.placeholders > 0
            rows: table.placeholders
        }
    }
}
