pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A row of cards a search found, whose heading leads to their own tab.
Column {
    id: row

    // The tab, "artists" for one.
    required property string group
    required property string title
    required property CollectionCardModel cards
    required property FoundMenus menus
    // "loading" or "failed" while there is nothing to show yet.
    property string waiting: ""

    visible: cards.count > 0 || waiting !== ""
    // Not drawn while it lies wholly outside the visible part of the page.
    opacity: rowInView.inView ? 1 : 0
    spacing: 12

    InViewWatch {
        id: rowInView

        target: row
    }

    SectionHeader {
        width: parent.width
        title: row.title
        opensAll: row.cards.count > shelf.cardsInView
        onAllRequested: App.search.tab = row.group
    }

    AlbumsFailed {
        visible: row.waiting === "failed"
    }

    Shelf {
        id: shelf

        width: parent.width
        visible: row.waiting !== "failed"
        pending: row.waiting === "loading"
        skeletonRound: row.group === "artists"
        // CollectionCard centres only the Library's artists.
        skeletonCentred: false
        model: row.cards

        delegate: FoundCard {
            group: row.group
            menus: row.menus
            width: shelf.cardWidth
        }
    }
}
