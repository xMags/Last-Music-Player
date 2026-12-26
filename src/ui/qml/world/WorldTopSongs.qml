pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Top songs: a few numbered rows on one surface.
Column {
    id: root

    required property string title
    required property TrackListModel songs
    // The songs are still being asked for: placeholder rows hold their places.
    property bool pending: false
    // As many as Home and a country's page show.
    readonly property int pendingRows: 5

    signal allRequested()
    signal songClicked(int index)
    signal likeRequested(int index)
    signal songMenuRequested(int index, Item row, point at, bool fromKeyboard)

    spacing: 8

    SectionHeader {
        width: parent.width
        title: root.title
        linkText: root.pending ? "" : qsTr("See all ›")
        onLinkClicked: root.allRequested()
    }

    SkeletonRows {
        width: parent.width
        visible: root.pending
        rows: root.pendingRows
    }

    Rectangle {
        width: parent.width
        visible: !root.pending
        height: rows.implicitHeight
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke

        // The first and last rows round their own corners (TrackRow).
        Column {
            id: rows

            width: parent.width

            Repeater {
                model: root.songs

                TrackRow {
                    id: row

                    required property int index

                    width: rows.width
                    roundTop: row.index === 0
                    roundBottom: row.index === root.songs.count - 1
                    onClicked: root.songClicked(row.index)
                    onLikeRequested: root.likeRequested(row.index)
                    onMenuRequested: (at, fromKeyboard) =>
                        root.songMenuRequested(row.index, row, at, fromKeyboard)
                }
            }
        }
    }
}
