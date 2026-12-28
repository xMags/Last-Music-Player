import QtQuick
import LastMusicPlayer

// The number inside the round arrow of a button that moves by some seconds.
Item {
    id: glyph

    required property int seconds
    required property real iconSize
    property alias font: number.font
    property alias color: number.color

    anchors.centerIn: parent
    width: iconSize
    height: iconSize

    AppText {
        id: number

        anchors.horizontalCenter: parent.horizontalCenter
        // The arrow's middle: 16 of the 24 units its icon is drawn in.
        y: glyph.height * 16 / 24 - baselineOffset
        text: glyph.seconds
        font: Theme.skipSeconds
        color: Theme.fgSecondary
    }
}
