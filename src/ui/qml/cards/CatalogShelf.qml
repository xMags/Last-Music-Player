pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A shelf of catalogue cards (artists, releases, playlists or songs), as
// Home and the pages behind it show them.
Shelf {
    id: shelf

    required property CatalogCardModel cards
    property bool coversActive: true

    signal cardClicked(int index)
    // The card's menu was asked for at `at` on `card`.
    signal cardMenuRequested(int index, Item card, point at, bool fromKeyboard)

    model: shelf.cards
    skeletonRound: shelf.cards?.leadsWithRound ?? false
    // Every Home card below the hero is 184px (views.css 2779-2786).
    cardWidth: 184

    delegate: Card {
        id: card

        required property int index
        required title
        required subtitle
        required artworkUrl
        required artworkId
        required round

        width: shelf.cardWidth
        coverActive: shelf.coversActive
        hasMenu: true
        onClicked: shelf.cardClicked(card.index)
        onMenuRequested: (at, fromKeyboard) => shelf.cardMenuRequested(card.index, card, at, fromKeyboard)
    }
}
