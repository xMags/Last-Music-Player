pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The top songs of an artist, a genre or a country in two columns, read down and then across; one where
// there is little room.
Column {
    id: root

    // App.localArtist, App.catalogArtist, App.world or the GenreTopSongs of App.catalogPage.
    required property var artist
    required property pageLook look
    property bool pending: false
    // How many there are before "Show all".
    property int songsAtFirst: 6
    property string pill: ""
    // The heading leads to a page with all of them, instead of "Show all".
    property bool opensAll: false

    readonly property int columns: width >= 640 ? 2 : 1
    readonly property int columnGap: 32

    // Under each song its artist, not its album.
    property bool namesArtists: false

    signal allRequested()
    signal menuRequested(Item row, point at, bool fromKeyboard)

    spacing: 8

    SectionHeader {
        width: parent.width
        title: qsTr("Top songs")
        pill: root.pill
        opensAll: root.opensAll
        linkText: {
            if (root.opensAll || root.pending || !root.artist.hasMore)
                return ""
            return root.artist.showingAll ? qsTr("Show less") : qsTr("Show all")
        }
        onLinkClicked: root.artist.showingAll = !root.artist.showingAll
        onAllRequested: root.allRequested()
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
                secondLine: root.namesArtists ? artist : album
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
