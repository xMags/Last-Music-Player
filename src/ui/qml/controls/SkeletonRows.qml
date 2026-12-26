import QtQuick
import LastMusicPlayer

// Songs on their way: the rounded table they will stand in, with rows of
// placeholders. `heading` gives it the heading row of a TrackListView; the
// short tables have none.
Item {
    id: root

    property alias rows: songs.rows
    property alias compact: songs.compact
    property bool heading: false
    // As TrackTableHead's.
    property alias albumTitle: head.albumTitle
    property alias timeTitle: head.timeTitle

    implicitWidth: 600
    implicitHeight: head.height + songs.implicitHeight

    BoxShadow {
        anchors.fill: parent
        visible: root.heading
        layers: Theme.shadow
        radius: table.radius
    }

    Rectangle {
        id: table

        anchors.fill: parent
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke
    }

    TrackTableHead {
        id: head

        width: parent.width
        height: root.heading ? implicitHeight : 0
        visible: root.heading
    }

    SkeletonRowList {
        id: songs

        anchors.top: head.bottom
        width: parent.width
    }
}
