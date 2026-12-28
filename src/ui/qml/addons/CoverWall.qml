import QtQuick
import LastMusicPlayer

// Tilted rows of covers that fade into the card's colour toward its words. One
// picture, see-through where the card shows.
Image {
    source: Theme.coverWall
    fillMode: Image.PreserveAspectCrop
    horizontalAlignment: Image.AlignRight
    verticalAlignment: Image.AlignTop
    mirror: Direction.mirrored
    mipmap: true
    asynchronous: true
    Accessible.ignored: true
}
