pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One country's popular artists, top songs and new releases (App.world).
// Lists the country does not have are left out.
Item {
    id: page

    implicitHeight: content.implicitHeight

    function openCardMenu(cards: CatalogCardModel, index: int, card: Item, at: point, fromKeyboard: bool) {
        if (!App.catalogItemMenu.prepare(cards, index))
            return
        const place = card.mapToItem(page, at.x, at.y)
        cardMenu.openAt(place.x, place.y)
        cardMenu.keyboardActive = fromKeyboard
    }

    Column {
        id: content

        x: Direction.place(Theme.contentGutter, width, page.width)
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        spacing: 32
        bottomPadding: 40

        WorldPageHeader {
            width: parent.width
            bottomPadding: 0
            title: App.world.countryName
        }

        CompactEmptyState {
            width: parent.width
            visible: App.world.error !== ""
            compact: false
            text: App.world.error
        }

        CatalogShelf {
            id: artists

            width: parent.width
            visible: artists.pending || artists.cards.count > 0
            pending: App.world.loading
            skeletonRound: true
            title: qsTr("Popular artists")
            linkText: qsTr("See all ›")
            cards: App.world.popularArtists
            onLinkClicked: App.world.seeAllArtists()
            onCardClicked: index => App.world.openCard(artists.cards, index)
            onCardMenuRequested: (index, card, at, fromKeyboard) =>
                page.openCardMenu(artists.cards, index, card, at, fromKeyboard)
        }

        WorldTopSongs {
            id: topSongs

            width: parent.width
            visible: topSongs.pending || topSongs.songs.count > 0
            pending: App.world.loading
            title: qsTr("Top songs")
            songs: App.world.topSongs
            onAllRequested: App.world.seeAllSongs()
            onSongClicked: index => App.world.playSong(index)
            onLikeRequested: index => App.world.likeSong(index)
            onSongMenuRequested: (index, row, at, fromKeyboard) => {
                App.world.prepareSongMenu(index)
                songMenus.open(row, at.x, at.y, fromKeyboard)
            }
        }

        CatalogShelf {
            id: releases

            width: parent.width
            visible: releases.pending || releases.cards.count > 0
            pending: App.world.loading
            title: qsTr("New releases")
            linkText: qsTr("See all ›")
            cards: App.world.newReleases
            onLinkClicked: App.world.seeAllReleases()
            onCardClicked: index => App.world.openCard(releases.cards, index)
            onCardMenuRequested: (index, card, at, fromKeyboard) =>
                page.openCardMenu(releases.cards, index, card, at, fromKeyboard)
        }
    }

    ActionMenu {
        id: cardMenu

        items: App.catalogItemMenu.menu
        onTriggered: itemId => App.catalogItemMenu.trigger(itemId)
    }

    TrackMenus {
        id: songMenus
    }
}
