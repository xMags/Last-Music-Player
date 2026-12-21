import QtQuick
import LastMusicPlayer

// The Lyrics tab of the queue rail: the lyrics alone, since the player bar
// already names the song. While nothing plays, the idle panel shows instead.
Item {
    id: rail

    LyricsPanel {
        anchors.fill: parent
        visible: App.queueRail.hasTrack
    }

    QueueIdlePanel {
        anchors.fill: parent
        anchors.bottomMargin: 16
        visible: !App.queueRail.hasTrack
    }
}
