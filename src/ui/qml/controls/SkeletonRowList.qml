pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The rows of songs on their way, without a table round them: for the table
// of SkeletonRows, and for the end of a table that has some songs already.
Item {
    id: root

    property int rows: 6
    property bool compact: false

    implicitWidth: 600
    implicitHeight: songs.implicitHeight

    SkeletonGroup {
        anchors.fill: parent
        bandColor: Theme.surface

        Column {
            id: songs

            width: parent.width

            Repeater {
                model: root.rows

                SkeletonRow {
                    width: songs.width
                    compact: root.compact
                }
            }
        }
    }

    // Over the sweep, so that its light does not dim them. The last row has
    // none, the table's own border closes it.
    Repeater {
        model: Math.max(0, root.rows - 1)

        Rectangle {
            required property int index

            y: (index + 1) * (root.height / root.rows) - height
            width: root.width
            height: 1
            color: Theme.divider
        }
    }
}
