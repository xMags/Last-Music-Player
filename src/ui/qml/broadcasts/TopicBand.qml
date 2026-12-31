import QtQuick
import LastMusicPlayer

// A podcast topic's name and object, across the top of its page.
Item {
    id: band

    property string title: ""
    property string tileObject: ""
    property color tileColor: "transparent"

    readonly property int nameMargin: 32
    // What the name leaves free for the object.
    readonly property int objectRoom: 236

    implicitHeight: 168

    RoundedClip {
        anchors.fill: parent
        radius: 18

        Rectangle {
            anchors.fill: parent
            color: band.tileColor
        }

        CoverPicture {
            id: end

            anchors.right: parent.right
            // As far as the glow reaches.
            width: Math.min(parent.width, 580)
            height: parent.height
            picture: drawing
            transform: Scale {
                origin.x: end.width / 2
                xScale: Direction.mirrored ? -1 : 1
            }
        }
    }

    Image {
        id: drawing

        visible: false
        asynchronous: true
        retainWhileLoading: true
        sourceSize: Qt.size(Math.ceil(end.width), Math.ceil(end.height))
        source: end.width > 0 && band.tileObject !== "" ? "image://placeholder/bands/" + band.tileObject : ""
    }

    AppText {
        anchors.left: parent.left
        anchors.leftMargin: band.nameMargin
        width: band.width - band.nameMargin - band.objectRoom
        height: band.height
        text: band.title
        font: Theme.topicTitle
        // A long name in a narrow window gets smaller letters.
        fontSizeMode: Text.Fit
        minimumPixelSize: 20
        color: "white"
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        Accessible.role: Accessible.Heading
    }
}
