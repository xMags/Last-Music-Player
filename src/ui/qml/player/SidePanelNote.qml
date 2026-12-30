import QtQuick
import LastMusicPlayer

// What the side panel says in its middle while it has nothing to show.
AppText {
    anchors.centerIn: parent
    width: parent.width - 2 * 24
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.Wrap
    font: Theme.trackTitle
    color: Theme.fgSecondary
}
