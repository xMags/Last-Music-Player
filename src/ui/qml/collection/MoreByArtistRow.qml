pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Under an album's songs: the other albums of its artist, once they are found.
Item {
    id: row

    required property MoreByArtist others
    readonly property bool hasAlbums: (row.others?.albums.count ?? 0) > 0

    implicitHeight: hasAlbums ? shelf.y + shelf.height : 0
    visible: hasAlbums

    Shelf {
        id: shelf

        y: 40
        width: parent.width
        title: row.others?.title ?? ""
        opensAll: true
        model: row.hasAlbums ? row.others.albums : null
        onAllRequested: row.others.openAll()

        delegate: Card {
            id: card

            required property int index
            required title
            required subtitle
            required artworkUrl
            required artworkId
            required round

            width: shelf.cardWidth
            hasMenu: false
            onClicked: row.others.openAlbum(card.index)
        }
    }
}
