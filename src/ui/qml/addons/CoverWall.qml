import QtQuick
import QtQuick.Effects
import LastMusicPlayer

// Tilted rows of covers that fade into the card's colour toward its words, cut
// to the card's corners. One picture, see-through where the card shows.
Item {
    id: wall

    property bool quiet: false
    property real radius: 0

    implicitWidth: 556
    Accessible.ignored: true

    RoundedClip {
        anchors.fill: parent
        radius: wall.radius

        Image {
            anchors.fill: parent
            source: "qrc:/placeholderart/spots/cover-wall.webp"
            fillMode: Image.PreserveAspectCrop
            horizontalAlignment: Image.AlignRight
            verticalAlignment: Image.AlignTop
            mirror: Direction.mirrored
            mipmap: true
            asynchronous: true
            layer.enabled: wall.quiet
            layer.effect: MultiEffect {
                saturation: -1
            }
        }
    }
}
