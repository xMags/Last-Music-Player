import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The Up Next tab of the queue rail (views/queue.ts 141-197): the playing
// song, the Up Next header and the rows scroll together as one column
// (.right-scroll: no scroll bar, 16px of space at the end).
Item {
    QueueList {
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        bottomMargin: 16
        listHeader: ColumnLayout {
            spacing: 0

            QueueNowPlayingHeader {
                Layout.fillWidth: true
            }

            QueueSectionHeader {
                Layout.fillWidth: true
                Layout.bottomMargin: 10
            }
        }
    }
}
