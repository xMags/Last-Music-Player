import QtQuick
import LastMusicPlayer

// Countries on their way: blocks of CountryCard's size.
TileSkeletons {
    id: root

    readonly property int tallest: 224

    tileHeight: Math.min(root.tileWidth, tallest)
}
