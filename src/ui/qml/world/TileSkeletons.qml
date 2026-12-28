pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Moods, genres, decades or countries on their way: blocks of their tiles' size.
Item {
    id: root

    required property int columns
    property int spacing: 12
    property int rowCount: 2
    property real tileHeight: 104

    readonly property real tileWidth: (width - spacing * (columns - 1)) / columns

    implicitWidth: 760
    implicitHeight: tiles.implicitHeight

    SkeletonGroup {
        anchors.fill: parent

        Grid {
            id: tiles

            columns: root.columns
            spacing: root.spacing

            Repeater {
                model: root.columns * root.rowCount

                Skeleton {
                    width: root.tileWidth
                    height: root.tileHeight
                    radius: 16
                }
            }
        }
    }
}
