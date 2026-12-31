pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The headings over a list of songs (#, Title, Album, Time), in the columns of
// CollectionSongRow. `stuck` under the page's bar, they lie on glass.
Item {
    id: head

    // Other headings for a list of releases; empty for Album and Time.
    property string albumTitle: ""
    property string timeTitle: ""
    property bool stuck: false
    // What scrolls behind them.
    property Item backdrop: null
    // Where the rows stand across this item.
    property real columnsStart: 0
    property real columnsWidth: width

    readonly property int lineReach: 8

    implicitHeight: 42

    Loader {
        anchors.fill: parent
        active: head.stuck
        sourceComponent: BarGlass { backdrop: head.backdrop }
    }

    // On the glass the headings take the presses, not the rows behind them.
    MouseArea {
        anchors.fill: parent
        enabled: head.stuck
    }

    Rectangle {
        x: columns.x - head.lineReach
        anchors.bottom: parent.bottom
        width: columns.width + 2 * head.lineReach
        height: 1
        visible: !head.stuck
        color: Theme.stroke
    }

    // The same widths as in the rows, so that both share out the room alike.
    RowLayout {
        id: columns

        x: Direction.place(head.columnsStart, width, head.width)
        width: head.columnsWidth
        height: parent.height
        spacing: 14

        TableHeading {
            Layout.preferredWidth: 28
            Layout.rightMargin: 10 - columns.spacing
            horizontalAlignment: Text.AlignHCenter
            text: "#"
        }

        // Over the covers, and as far on as it needs.
        Item {
            Layout.preferredWidth: 42
            Layout.fillHeight: true

            TableHeading {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Title")
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 140
        }

        TableHeading {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 100
            visible: head.columnsWidth >= 560
            text: head.albumTitle !== "" ? head.albumTitle : qsTr("Album")
        }

        Item { Layout.preferredWidth: 30 }

        // A longer translation reaches into the empty column before it.
        Item {
            Layout.preferredWidth: 46
            Layout.fillHeight: true

            TableHeading {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: head.timeTitle !== "" ? head.timeTitle : qsTr("Time")
            }
        }

        Item { Layout.preferredWidth: 30 }
    }
}
