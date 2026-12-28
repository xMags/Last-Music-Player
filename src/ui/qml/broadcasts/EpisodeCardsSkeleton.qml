pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// New episodes on their way, in the places of EpisodeCard.
Item {
    id: root

    property int columns: 2
    property int columnGap: 32
    property int rowCount: 8

    readonly property int rowHeight: 77

    implicitHeight: rowCount * rowHeight

    SkeletonGroup {
        anchors.fill: parent

        Grid {
            columns: root.columns
            columnSpacing: root.columnGap

            Repeater {
                model: root.columns * root.rowCount

                Item {
                    id: row

                    width: (root.width - root.columnGap * (root.columns - 1)) / root.columns
                    height: root.rowHeight

                    Skeleton {
                        x: Direction.place(0, width, row.width)
                        y: 10
                        width: 56
                        height: 56
                        radius: 10
                        cover: true
                    }

                    Skeleton {
                        x: Direction.place(72, width, row.width)
                        y: 23
                        width: (row.width - 72) * 0.46
                        height: 12
                        radius: 6
                        strong: true
                    }

                    Skeleton {
                        x: Direction.place(72, width, row.width)
                        y: 44
                        width: (row.width - 72) * 0.32
                        height: 10
                        radius: 5
                    }
                }
            }
        }
    }
}
