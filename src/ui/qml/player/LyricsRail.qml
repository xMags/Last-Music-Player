import QtQuick
import LastMusicPlayer

// The lyrics in the side panel, alone: the player bar already names the song.
Item {
    Component.onCompleted: App.lyricsNotes.shown = true
    Component.onDestruction: App.lyricsNotes.shown = false

    LyricsPanel {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.bottomMargin: notes.height
        visible: App.queueRail.hasTrack
    }

    LyricsNotes {
        id: notes

        x: 28
        anchors.bottom: parent.bottom
        width: parent.width - 2 * x
        height: implicitHeight
    }

    SidePanelNote {
        visible: !App.queueRail.hasTrack
        text: qsTr("Play a song to see its lyrics")
    }
}
