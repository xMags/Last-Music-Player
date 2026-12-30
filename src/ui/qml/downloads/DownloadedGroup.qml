pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// An album, an artist or a playlist opened from the downloads: its picture and its name, then
// those of its songs that are on this PC.
Item {
    id: root

    readonly property Flickable view: songs.view

    signal menuRequested(int row, point at, bool fromKeyboard)

    PictureGround {
        id: picture

        anchors.fill: parent
        viewHeight: root.height
        scrolled: songs.view !== null ? songs.offsetOf(songs.view) : 0
        album: App.offline.tab === "albums"
        person: App.offline.groupRound
        artworkUrl: App.offline.groupArtworkUrl
        artworkId: "offline:" + App.offline.groupTitle
    }

    TrackListView {
        id: songs

        anchors.fill: parent
        topInset: picture.barHeight
        ground: picture
        numbered: picture.album
        albumArtist: App.offline.groupByline
        compact: App.collection.compact
        model: App.offline.songs
        grid: App.settings.trackView !== "list"
        sidePadding: Theme.contentGutter
        rightSidePadding: Theme.contentGutter + Theme.contentScrollLane
        onActivated: row => App.offline.playRow(row)
        onLikeRequested: row => App.offline.likeRow(row)
        onMenuRequested: (row, at, fromKeyboard) => root.menuRequested(row, at, fromKeyboard)

        header: Component {
            Column {
                bottomPadding: 30

                PictureHeader {
                    width: parent.width
                    ground: picture
                    kind: App.offline.groupEyebrow
                    title: App.offline.groupTitle
                    byline: App.offline.groupByline
                    info: App.offline.groupInfo
                    canPlay: App.offline.songs.count > 0
                    showMenu: canPlay
                    onBackClicked: App.offline.closeGroup()
                    onPlayClicked: App.offline.play()
                    onShuffleClicked: App.offline.shuffle()
                    onMenuClicked: button => songsMenu.openUnder(button)
                }
            }
        }
    }

    SongsMenu {
        id: songsMenu

        canPlay: false
    }
}
