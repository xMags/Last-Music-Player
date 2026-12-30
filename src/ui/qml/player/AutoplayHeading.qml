import QtQuick
import LastMusicPlayer

// The heading above the songs autoplay added to the queue.
Item {
    id: heading

    property bool onDark: false

    implicitHeight: 70

    AutoplayButton {
        id: button

        x: Direction.place(heading.width - width, width, heading.width)
        anchors.verticalCenter: texts.verticalCenter
        onDark: heading.onDark
    }

    Column {
        id: texts

        x: Direction.place(0, width, heading.width)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        width: heading.width - button.width - 12

        PanelHeading {
            width: parent.width
            text: qsTr("Autoplay")
            color: heading.onDark ? Theme.fullscreenText : Theme.fg
        }

        AppText {
            width: parent.width
            text: App.queueRail.autoplayPaused ? qsTr("Paused while repeat is on")
                                               : qsTr("Similar music will keep playing")
            font: Theme.trackArtist
            color: heading.onDark ? Theme.fullscreenTertiaryText : Theme.fgTertiary
            elide: Text.ElideRight
        }
    }
}
