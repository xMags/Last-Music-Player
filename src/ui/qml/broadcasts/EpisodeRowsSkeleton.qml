pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Episodes on their way, in the places of EpisodeRow.
Item {
    id: root

    property int rowCount: 6

    readonly property int rowHeight: 66

    implicitHeight: rowCount * rowHeight

    SkeletonGroup {
        anchors.fill: parent

        Repeater {
            model: root.rowCount

            Item {
                id: row

                required property int index
                readonly property real textX: 44 + 16
                readonly property real textWidth: width - textX

                y: index * root.rowHeight
                width: parent.width
                height: root.rowHeight

                Skeleton {
                    x: Direction.place(0, width, row.width)
                    y: 10
                    width: 44
                    height: 44
                    radius: 8
                    cover: true
                }

                Skeleton {
                    x: Direction.place(row.textX, width, row.width)
                    y: 16
                    width: row.textWidth * 0.46
                    height: 14
                    radius: 7
                    strong: true
                }

                Skeleton {
                    x: Direction.place(row.textX, width, row.width)
                    y: 39
                    width: row.textWidth * 0.72
                    height: 11
                    radius: 5
                }
            }
        }
    }
}
