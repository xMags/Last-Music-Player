import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The song a radio station says it plays now (App.liveRadio.song); a click looks for it.
T.AbstractButton {
    id: button

    property bool onDark: false

    readonly property color ink: button.hovered ? (button.onDark ? Theme.fullscreenText : Theme.fg)
                                                : (button.onDark ? Theme.fullscreenSecondaryText : Theme.fgSecondary)

    implicitWidth: implicitContentWidth
    implicitHeight: implicitContentHeight
    padding: 0
    text: App.liveRadio.song
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.description: qsTr("Find this song")
    ToolTip.visible: hovered
    ToolTip.text: qsTr("Find this song")
    ToolTip.delay: 500
    onClicked: App.liveRadio.findSong()

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: RowLayout {
        spacing: 6

        Icon {
            name: "music-note"
            size: button.onDark ? 16 : 14
            color: button.ink
        }

        AppText {
            id: song

            Layout.fillWidth: true
            text: button.text
            font: button.onDark ? Theme.fullscreenMeta : Theme.trackArtist
            color: button.ink
            elide: Text.ElideRight

            Rectangle {
                y: song.baselineOffset + 3
                width: song.width
                height: 1
                visible: button.hovered
                color: song.color
            }
        }
    }

    background: Item {
        FocusRing {
            shown: button.visualFocus
            controlRadius: 4
            offset: 2
        }
    }
}
