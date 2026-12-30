pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The songs of a page with a picture on their way: lines where CollectionSongRow will stand.
SkeletonGroup {
    id: root

    property int rows: 10
    property bool numbered: false
    property bool compact: false

    readonly property int rowHeight: compact ? 42 : numbered ? 48 : 58
    readonly property int leadSide: numbered ? 14 : compact ? 32 : 42
    readonly property int wordsStart: (numbered ? 30 : leadSide) + 14

    implicitHeight: rows * rowHeight

    Repeater {
        model: root.rows

        Item {
            id: line

            required property int index

            y: index * root.rowHeight
            width: root.width
            height: root.rowHeight

            Skeleton {
                x: Direction.place(root.numbered ? 8 : 0, width, line.width)
                anchors.verticalCenter: parent.verticalCenter
                width: root.leadSide
                height: root.leadSide
                radius: 5
            }

            Skeleton {
                x: Direction.place(root.wordsStart, width, line.width)
                y: root.numbered || root.compact ? (line.height - height) / 2 : line.height / 2 - 14
                width: line.width * (0.2 + 0.03 * (line.index % 4))
                height: 11
                radius: 5
            }

            Skeleton {
                x: Direction.place(root.wordsStart, width, line.width)
                y: line.height / 2 + 5
                visible: !root.numbered && !root.compact
                width: line.width * 0.13
                height: 9
                radius: 4
            }
        }
    }
}
