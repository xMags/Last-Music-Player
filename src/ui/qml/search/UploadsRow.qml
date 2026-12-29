pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The remixes and uploads a search found (App.search.uploads): one kind of
// them as cards, and the way to all of them.
Column {
    id: row

    // A remix names its maker at the end of its title; an artist's name is short.
    readonly property int titleLines: App.search.uploads.leadsWithRound ? 1 : 2

    // `at` is in the card's coordinates.
    signal cardMenuRequested(int row, Item card, point at, bool fromKeyboard)

    // Not drawn while it lies wholly outside the visible part of the page.
    opacity: inViewWatch.inView ? 1 : 0

    InViewWatch {
        id: inViewWatch

        target: row
    }

    SearchSectionHead {
        width: parent.width
        text: qsTr("REMIXES AND UPLOADS")
        linkText: qsTr("See all ›")
        onLinkClicked: App.search.openAllUploads()
    }

    Shelf {
        id: shelf

        width: parent.width
        model: App.search.uploads
        cardHeight: coverHeight + 12 + row.titleLines * Theme.lineHeightCardTitle
            + Theme.lineHeightCardSubtitle

        delegate: Card {
            id: card

            required property int index
            required title
            required subtitle
            required artworkUrl
            required artworkId
            required round

            width: shelf.cardWidth
            centred: false
            titleLines: row.titleLines
            onClicked: App.search.openUpload(card.index)
            onMenuRequested: (at, fromKeyboard) => row.cardMenuRequested(card.index, card, at, fromKeyboard)
        }
    }
}
