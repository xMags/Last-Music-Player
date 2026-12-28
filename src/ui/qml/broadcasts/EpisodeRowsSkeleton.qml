pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Episodes on their way, in the places of EpisodeRow.
Item {
    id: root

    property int rowCount: 6

    readonly property int rowHeight: 66

    implicitHeight: rowCount * rowHeight

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke
    }

    SkeletonGroup {
        anchors.fill: parent
        anchors.margins: 1
        bandColor: Theme.surface

        Repeater {
            model: root.rowCount

            Item {
                id: row

                required property int index
                readonly property real textX: 20 + 44 + 16
                readonly property real textWidth: width - textX - 20

                y: index * root.rowHeight
                width: parent.width
                height: root.rowHeight

                Skeleton {
                    x: Direction.place(20, width, row.width)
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

    Repeater {
        model: root.rowCount - 1

        Rectangle {
            required property int index

            y: (index + 1) * root.rowHeight - 1
            width: root.width
            height: 1
            color: Theme.stroke
        }
    }
}
