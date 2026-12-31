pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One country's popular artists, top songs and new releases (App.world).
// Lists the country does not have are left out.
Item {
    id: page

    implicitHeight: content.implicitHeight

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

        ListNotLoaded {
            width: parent.width
            visible: App.world.error !== ""
            iconName: "globe"
            title: App.world.error
            onActionClicked: App.world.refresh()
        }

        CatalogShelf {
            id: artists

            width: parent.width
            visible: artists.pending || artists.cards.count > 0
            pending: App.world.loading
            skeletonRound: true
            title: qsTr("Popular artists")
            opensAll: true
            cards: App.world.popularArtists
            onAllRequested: App.world.seeAllArtists()
            onCardClicked: index => App.world.openCard(artists.cards, index)
            onCardMenuRequested: (index, card, at, fromKeyboard) =>
                menus.openCard(artists.cards, index, card, at, fromKeyboard)
        }

        TopSongs {
            id: topSongs

            width: parent.width
            visible: topSongs.pending || App.world.topSongs.count > 0
            pending: App.world.loading
            artist: App.world
            look: Theme.pageLook("transparent", Theme.page, Theme.dark)
            opensAll: !topSongs.pending
            namesArtists: true
            onAllRequested: App.world.seeAllSongs()
            onMenuRequested: (row, at, fromKeyboard) => menus.open(row, at.x, at.y, fromKeyboard)
        }

        CatalogShelf {
            id: releases

            width: parent.width
            visible: releases.pending || releases.cards.count > 0
            pending: App.world.loading
            title: qsTr("New Albums")
            opensAll: true
            cards: App.world.newReleases
            onAllRequested: App.world.seeAllReleases()
            onCardClicked: index => App.world.openCard(releases.cards, index)
            onCardMenuRequested: (index, card, at, fromKeyboard) =>
                menus.openCard(releases.cards, index, card, at, fromKeyboard)
        }
    }

    CardMenus {
        id: menus
    }
}
