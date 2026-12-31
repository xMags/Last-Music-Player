pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Browse before anything is searched for: live radio, podcasts and the listener's genres,
// then the moods, decades and other genres of the online source.
Column {
    id: landing

    spacing: 34

    component LandingTile: CategoryTile {
        required property int index
        // The TileGrid or TileSection it is in.
        required property var grid

        width: grid.tileWidth
        visible: grid.shows(index)
    }

    TileGrid {
        id: first

        width: parent.width
        model: App.search.categories
        delegate: LandingTile {
            grid: first
            onClicked: App.search.openCategory(index)
        }
    }

    TileSection {
        id: moods

        width: parent.width
        visible: App.home.worldMoods.count > 0
        title: qsTr("Moods")
        rowLimit: 2
        wholeRows: true
        opensAll: hasMore
        model: App.home.worldMoods
        onAllRequested: App.home.seeAll("all-moods")
        delegate: LandingTile {
            grid: moods
            onClicked: App.home.openMood(index)
        }
    }

    TileSection {
        id: decades

        width: parent.width
        visible: App.home.worldDecades.count > 0
        title: qsTr("Decades")
        rowLimit: 1
        // Five fill the row as well as four do.
        mostColumns: Math.max(4, Math.min(5, App.home.worldDecades.count))
        opensAll: hasMore
        model: App.home.worldDecades
        onAllRequested: App.home.seeAll("all-decades")
        delegate: LandingTile {
            grid: decades
            onClicked: App.home.openDecade(index)
        }
    }

    TileSection {
        id: genres

        width: parent.width
        visible: App.search.moreGenres.count > 0
        title: qsTr("More genres")
        wholeRows: true
        opensAll: hasMore
        model: App.search.moreGenres
        onAllRequested: App.home.seeAll("all-genres")
        delegate: LandingTile {
            grid: genres
            onClicked: App.home.openGenre(App.search.worldGenreRow(index))
        }
    }
}
