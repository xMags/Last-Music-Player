import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The Up Next half of the side panel: the playing song, the heading of the queue and its
// rows scroll together as one column, without a scroll bar.
Item {
    QueueList {
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        bottomMargin: 16
        listHeader: ColumnLayout {
            spacing: 0

            QueueNowPlaying {
                Layout.fillWidth: true
            }

            QueueSectionHeader {
                Layout.fillWidth: true
                Layout.topMargin: 22
                Layout.bottomMargin: 8
            }
        }
    }
}
