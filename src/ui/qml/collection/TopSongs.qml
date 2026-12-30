pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// An artist's top songs in two columns, read down and then across; one where there is little
// room.
Column {
    id: root

    // App.localArtist or App.catalogArtist.
    required property var artist
    required property pageLook look
    property bool pending: false
    // How many there are before "Show all".
    property int songsAtFirst: 6
    property string pill: ""

    readonly property int columns: width >= 640 ? 2 : 1
    readonly property int columnGap: 32

    signal menuRequested(Item row, point at, bool fromKeyboard)

    spacing: 8

    SectionHeader {
        width: parent.width
        title: qsTr("Top songs")
        pill: root.pill
        linkText: !root.artist.hasMore ? "" : root.artist.showingAll ? qsTr("Show less") : qsTr("Show all")
        onLinkClicked: root.artist.showingAll = !root.artist.showingAll
    }

    SkeletonSongs {
        width: parent.width
        visible: root.pending
        bandColor: root.look.ground
        rows: root.songsAtFirst / root.columns
    }

    Grid {
        id: songs

        readonly property real songWidth: (root.width - (root.columns - 1) * root.columnGap) / root.columns

        visible: !root.pending
        flow: Grid.TopToBottom
        rows: Math.ceil(root.artist.topSongs.count / root.columns)
        columnSpacing: root.columnGap

        Repeater {
            model: root.artist.topSongs

            CollectionSongRow {
                id: row

                required property int index

                width: songs.songWidth
                look: root.look
                secondLine: album
                showsColumn: false
                onClicked: root.artist.playSong(row.index)
                onLikeRequested: root.artist.likeSong(row.index)
                onMenuRequested: (at, fromKeyboard) => {
                    root.artist.prepareSongMenu(row.index)
                    root.menuRequested(row, at, fromKeyboard)
                }
            }
        }
    }
}
