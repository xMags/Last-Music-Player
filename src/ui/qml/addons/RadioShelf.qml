pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The drawn radios on Radiometa's card: a large one on air, and a small one on each
// side of it where they fit.
Item {
    id: shelf

    // How far the radios may reach from the end of the card.
    required property real room

    readonly property int smallSide: 150
    readonly property bool hasLast: shelf.room >= 352
    readonly property bool hasFirst: shelf.room >= 476

    Accessible.ignored: true

    component Radio: Image {
        required property string radio
        required property int side

        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        width: side
        height: side
        sourceSize: Qt.size(Math.ceil(side * Screen.devicePixelRatio), Math.ceil(side * Screen.devicePixelRatio))
        source: "image://placeholder/radio/" + radio
        asynchronous: true
        mipmap: true
    }

    // Around the middle of the large radio.
    Repeater {
        model: [230, 330, 440, 560]

        Rectangle {
            required property int modelData
            required property int index

            anchors.horizontalCenter: large.horizontalCenter
            anchors.verticalCenter: large.verticalCenter
            width: modelData
            height: modelData
            radius: width / 2
            color: Qt.rgba(1, 1, 1, 0.045)
            border.width: 1.5
            border.color: Qt.rgba(1, 1, 1, 0.16 - index * 0.035)
        }
    }

    Radio {
        radio: "old-hindi"
        side: shelf.smallSide
        anchors.rightMargin: 326
        visible: shelf.hasFirst
    }

    Radio {
        radio: "two-thousands"
        side: shelf.smallSide
        anchors.rightMargin: 14
        visible: shelf.hasLast
    }

    // Alone it is smaller, to stay clear of the switch above it.
    Radio {
        id: large

        radio: "seventies"
        side: shelf.hasLast ? 214 : 160
        anchors.rightMargin: shelf.hasLast ? 138 : 48
    }
}
