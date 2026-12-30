pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The top of Home: "Jump back in" and the mixes in one row, or that card alone across the
// page when Home has no mixes; then the shortcuts to the user's own collections, three
// across.
Column {
    id: hero

    required property bool withMixes

    // Where a song's, a mix's or a tile's menu opens (the coordinates of `item`).
    signal menuRequested(Item item, point at)
    signal mixMenuRequested(int index, Item item, point at)
    signal tileMenuRequested(int row, Item item, point at)

    spacing: 12

    InViewWatch {
        id: leadInView

        target: lead
    }

    Loader {
        id: lead

        width: parent.width
        visible: hero.withMixes || App.home.hasHero
        sourceComponent: hero.withMixes ? leadRow : wideCard
    }

    Component {
        id: leadRow

        HomeLeadRow {
            moving: leadInView.inView
            onSongMenuRequested: (item, at) => hero.menuRequested(item, at)
            onMixMenuRequested: (index, item, at) => hero.mixMenuRequested(index, item, at)
        }
    }

    Component {
        id: wideCard

        HomeHeroCard {
            implicitHeight: 244
            moving: leadInView.inView
            onMenuRequested: (item, at) => hero.menuRequested(item, at)
        }
    }

    InViewWatch {
        id: shortcutsInView

        target: shortcuts
    }

    // The shortcuts: 64px rows, three across, 12px apart.
    Grid {
        id: shortcuts

        width: parent.width
        visible: App.home.quickTiles.count > 0
        columns: 3
        spacing: 12

        Repeater {
            model: App.home.quickTiles

            QuickTile {
                id: tile

                moving: shortcutsInView.inView
                width: (hero.width - 2 * 12) / 3
                onClicked: App.home.playQuickTile(tile.index)
                onMenuRequested: at => hero.tileMenuRequested(tile.index, tile, at)
            }
        }
    }
}
