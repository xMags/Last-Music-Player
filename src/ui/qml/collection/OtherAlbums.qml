import QtQuick
import LastMusicPlayer

// What follows an album's songs: more by its artist, then albums like it.
Column {
    id: others

    required property MoreByArtist byArtist
    required property MoreLikeThis alike

    AlbumShelf {
        width: parent.width
        title: others.byArtist?.title ?? ""
        albums: others.byArtist?.albums ?? null
        opensAll: true
        onOpened: index => others.byArtist.openAlbum(index)
        onAllRequested: others.byArtist.openAll()
    }

    AlbumShelf {
        width: parent.width
        title: qsTr("More like this")
        albums: others.alike?.albums ?? null
        onOpened: index => others.alike.openAlbum(index)
    }
}
