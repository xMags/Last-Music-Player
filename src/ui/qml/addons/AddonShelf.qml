pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The objects at the end of an addon's card: a large one on air, and a small one on
// each side of it where they fit.
Item {
    id: shelf

    // A small one, the large one and another small one.
    required property list<string> objects
    // How far they may reach from the end of the card.
    required property real room

    readonly property int smallSide: 150
    readonly property bool hasLast: shelf.room >= 352
    readonly property bool hasFirst: shelf.room >= AddonsStyle.shelfReach

    Accessible.ignored: true

    component ShelfObject: Image {
        required property int place
        required property int side

        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        width: side
        height: side
        sourceSize: Qt.size(Math.ceil(side * Screen.devicePixelRatio), Math.ceil(side * Screen.devicePixelRatio))
        source: `${shelf.objects[place]}`
        asynchronous: true
        mipmap: true
    }

    // Around the middle of the large one.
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

    ShelfObject {
        place: 0
        side: shelf.smallSide
        anchors.rightMargin: 326
        visible: shelf.hasFirst
    }

    ShelfObject {
        place: 2
        side: shelf.smallSide
        anchors.rightMargin: 14
        visible: shelf.hasLast
    }

    // Alone it is smaller, to stay clear of the switch above it.
    ShelfObject {
        id: large

        place: 1
        side: shelf.hasLast ? 214 : 160
        anchors.rightMargin: shelf.hasLast ? 138 : 48
    }
}
