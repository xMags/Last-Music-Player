pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A row of other albums under an album's songs; it takes no room while there are none.
Item {
    id: row

    required property string title
    required property CatalogCardModel albums
    property bool opensAll: false
    readonly property bool hasAlbums: (row.albums?.count ?? 0) > 0

    signal opened(int index)
    signal allRequested()

    implicitHeight: hasAlbums ? shelf.y + shelf.height : 0
    visible: hasAlbums

    Shelf {
        id: shelf

        y: 40
        width: parent.width
        title: row.title
        opensAll: row.opensAll
        model: row.hasAlbums ? row.albums : null
        onAllRequested: row.allRequested()

        delegate: Card {
            id: card

            required property int index
            required title
            required subtitle
            required artworkUrl
            required artworkId
            required round

            width: shelf.cardWidth
            onClicked: row.opened(card.index)
            onMenuRequested: (at, fromKeyboard) => menus.openCard(row.albums, card.index, card, at, fromKeyboard)
        }
    }

    CardMenus {
        id: menus
    }
}
