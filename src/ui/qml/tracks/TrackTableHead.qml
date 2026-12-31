import QtQuick
import LastMusicPlayer

// The heading row of the track table (#, TITLE, ALBUM, TIME) on the
// alternate surface, with the table's top corners.
Item {
    id: head

    // Other headings for a table of releases; empty for ALBUM and TIME.
    property string albumTitle: ""
    property string timeTitle: ""

    implicitHeight: 41

    // Rounded at the top only: the lower corners fall outside the clip.
    Item {
        anchors.fill: parent
        clip: true

        Rectangle {
            width: parent.width
            height: parent.height + 12
            radius: 12
            color: Theme.surfaceAlt
            border.width: 1
            border.color: Theme.stroke
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        x: 1
        width: parent.width - 2
        height: 1
        color: Theme.divider
    }

    // padding: 12px 20px; the rows' columns: 40px 1fr 200px 60px 40px, 16px
    // apart (the last one has no heading).
    Row {
        x: Direction.place(20, width, parent.width)
        anchors.verticalCenter: parent.verticalCenter
        spacing: 16

        TableHeading { width: 40; text: "#"; horizontalAlignment: Text.AlignHCenter }
        TableHeading {
            width: head.width - 2 * 20 - (40 + 16) - (albumHeading.visible ? 200 + 16 : 0)
                - (60 + 16) - (40 + 16) - (albumHeading.visible ? 0 : timeHeading.width - 60)
            text: qsTr("TITLE")
        }
        // A translation wider than the time column takes the rest from the
        // heading before it.
        TableHeading {
            id: albumHeading

            width: 200 + 60 - timeHeading.width
            visible: head.width >= 560
            text: head.albumTitle !== "" ? head.albumTitle : qsTr("ALBUM")
        }
        TableHeading {
            id: timeHeading

            width: Math.max(60, Math.ceil(implicitWidth))
            text: head.timeTitle !== "" ? head.timeTitle : qsTr("TIME")
            horizontalAlignment: Text.AlignRight
        }
    }
}
