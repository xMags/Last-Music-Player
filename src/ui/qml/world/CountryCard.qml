import QtQuick
import LastMusicPlayer

// A country: a picture of it, its name and the artists who lead there.
PictureCard {
    id: card

    required property int index
    required property string name
    required property string artists
    required artworkUrl

    // Square until this height, then it only grows wider.
    readonly property int tallest: 224

    height: Math.min(width, tallest)
    title: card.name
    subtitle: card.artists
    subtitleLines: 1
}
