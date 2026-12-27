import QtQuick
import LastMusicPlayer

// What a cover or, as `person`, an artist's photo shows while it is on its way:
// a picture in the accent colour, cut to `radius`.
CoverPicture {
    id: root

    property bool person: false
    // In the full-screen player's colours.
    property bool onDark: false
    // The longer side in screen pixels. Must be known before this is made: an
    // image without a size loads at the wrong one first.
    required property int pixelSide

    picture: drawing

    Image {
        id: drawing

        visible: false
        asynchronous: true
        retainWhileLoading: true
        sourceSize: Qt.size(root.pixelSide, root.pixelSide)
        source: root.person ? Theme.loadingArtist : root.onDark ? Theme.fullscreenLoadingCover : Theme.loadingCover
    }
}
