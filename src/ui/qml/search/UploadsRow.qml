pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The remixes and uploads a search found (App.search.uploads) as a row of cards, whose
// heading leads to their tab.
Column {
    id: row

    // `at` is in the card's coordinates.
    signal cardMenuRequested(int row, Item card, point at, bool fromKeyboard)

    // Not drawn while it lies wholly outside the visible part of the page.
    opacity: inViewWatch.inView ? 1 : 0
    spacing: 12

    InViewWatch {
        id: inViewWatch

        target: row
    }

    SectionHeader {
        width: parent.width
        title: qsTr("Remixes and uploads")
        opensAll: true
        onAllRequested: App.search.tab = "uploads"
    }

    Shelf {
        id: shelf

        readonly property int titleLines: App.search.uploads.leadsWithRound ? 1 : 2

        width: parent.width
        model: App.search.uploads
        cardHeight: coverHeight + 12 + titleLines * Theme.lineHeightCardTitle + Theme.lineHeightCardSubtitle

        delegate: UploadCard {
            id: card

            width: shelf.cardWidth
            onMenuRequested: (at, fromKeyboard) => row.cardMenuRequested(card.index, card, at, fromKeyboard)
        }
    }
}
