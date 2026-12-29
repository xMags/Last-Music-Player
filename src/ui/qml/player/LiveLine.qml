import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// What a radio station has in the place of the seek bar, as it has no end: whether it
// is connecting, live or paused, and the song that plays, if the station names it.
// `onDark` is for the full-screen player.
RowLayout {
    id: line

    property bool onDark: false

    readonly property bool sounding: App.playerBar.playing
    readonly property color quietInk: onDark ? Theme.fullscreenSecondaryText : Theme.fgSecondary
    readonly property color liveInk: onDark ? Theme.fullscreenLive : Theme.live

    implicitHeight: 24
    spacing: line.onDark ? 14 : 12

    RowLayout {
        spacing: 7

        Rectangle {
            implicitWidth: 7
            implicitHeight: 7
            radius: 3.5
            color: word.color
        }

        AppText {
            id: word

            text: App.playerBar.waiting ? qsTr("Connecting") : line.sounding ? qsTr("Live") : qsTr("Paused")
            font: line.onDark ? Theme.fullscreenLiveLabel : Theme.liveLabel
            color: line.sounding && !App.playerBar.waiting ? line.liveInk : line.quietInk
        }
    }

    SongOnAirButton {
        Layout.fillWidth: true
        visible: line.sounding && App.liveRadio.song !== ""
        onDark: line.onDark
    }
}
