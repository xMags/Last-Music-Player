pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The top of Home: "Jump back in" and the mixes in one row over the shortcuts to the user's
// own collections, three across. Without mixes the shortcuts stand beside that card instead,
// as high as it together.
Item {
    id: hero

    required property bool withMixes
    property real bottomPadding: 0

    readonly property int gap: 12
    readonly property int cardGap: 20
    readonly property bool cardAlone: !withMixes && App.home.hasHero
    readonly property int shortcutCount: App.home.quickTiles.count

    // Where a song's, a mix's or a tile's menu opens (the coordinates of `item`).
    signal menuRequested(Item item, point at)
    signal mixMenuRequested(int index, Item item, point at)
    signal tileMenuRequested(int row, Item item, point at)

    implicitHeight: bottomPadding + Math.max(lead.active ? lead.height : 0,
                                             shortcuts.visible ? shortcuts.y + shortcuts.height : 0)

    LeadCardSizes {
        id: sizes

        width: hero.width
        spacing: hero.cardGap
    }

    InViewWatch {
        id: leadInView

        target: lead
    }

    Loader {
        id: lead

        x: Direction.place(0, width, hero.width)
        width: hero.cardAlone ? sizes.cardWidth : hero.width
        active: hero.withMixes || App.home.hasHero
        sourceComponent: hero.withMixes ? leadRow : songCard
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
        id: songCard

        JumpBackInCard {
            implicitHeight: sizes.cardHeight
            titleSize: sizes.songTitleSize
            inset: sizes.inset
            moving: leadInView.inView
            onSongMenuRequested: (item, at) => hero.menuRequested(item, at)
        }
    }

    InViewWatch {
        id: shortcutsInView

        target: shortcuts
    }

    Grid {
        id: shortcuts

        readonly property int rowsBeside: Math.max(2, Math.ceil(hero.shortcutCount / columns))
        readonly property real tileWidth: (width - (columns - 1) * spacing) / columns
        readonly property real tileHeight: hero.cardAlone
            ? (sizes.cardHeight - (rowsBeside - 1) * spacing) / rowsBeside : 64

        x: hero.cardAlone ? Direction.place(sizes.cardWidth + hero.cardGap, width, hero.width) : 0
        y: hero.cardAlone || !lead.active ? 0 : lead.height + hero.gap
        width: hero.cardAlone ? hero.width - sizes.cardWidth - hero.cardGap : hero.width
        visible: hero.shortcutCount > 0
        columns: !hero.cardAlone ? 3 : hero.shortcutCount > 3 ? 2 : 1
        spacing: hero.gap

        Repeater {
            model: App.home.quickTiles

            QuickTile {
                id: tile

                moving: shortcutsInView.inView
                width: shortcuts.tileWidth
                height: shortcuts.tileHeight
                onClicked: App.home.playQuickTile(tile.index)
                onMenuRequested: at => hero.tileMenuRequested(tile.index, tile, at)
            }
        }
    }
}
