pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The genres on Home, as Browse draws its categories: each opens its songs.
Column {
    id: root

    required property string title

    spacing: 0

    SectionHeader {
        width: parent.width
        title: root.title
    }

    Item { width: 1; height: 12 }

    Grid {
        id: tiles

        width: parent.width
        columns: width < 660 ? 2 : 4
        spacing: 12

        Repeater {
            model: App.home.worldGenres

            CategoryTile {
                id: tile

                required property int index

                width: (tiles.width - 12 * (tiles.columns - 1)) / tiles.columns
                onClicked: App.home.openGenre(tile.index)
            }
        }
    }

    Item { width: 1; height: 32 }
}
