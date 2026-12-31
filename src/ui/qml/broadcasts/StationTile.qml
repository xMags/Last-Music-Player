pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// A station of the grid: a song's tile with a line around its cover, for a white logo
// on a white page, moving bars on it while it plays, and a heart that saves it.
TrackTile {
    id: tile

    required property bool saved

    signal saveToggled

    // Nothing to download, and no file to lose.
    remoteUrl: ""
    sourceKey: ""

    Rectangle {
        transform: tile.rise
        width: tile.width
        height: tile.width
        radius: Theme.radiusXl
        color: "transparent"
        border.width: 1
        border.color: Theme.stroke
    }

    HoverHandler {
        id: pointer
    }

    IconButton {
        id: heart

        readonly property bool shown: tile.saved || pointer.hovered || tile.visualFocus || activeFocus

        x: Direction.place(tile.width - width - 8, width, tile.width)
        y: 8
        transform: tile.rise
        visible: opacity > 0
        opacity: shown ? 1 : 0
        shape: IconButton.Overlay
        iconName: tile.saved ? "heart-fill" : "heart"
        Accessible.name: tile.saved ? qsTr("Remove from your stations") : qsTr("Save to your stations")
        ToolTip.visible: hovered
        ToolTip.text: Accessible.name
        ToolTip.delay: 500
        onClicked: {
            if (!tile.saved)
                App.effects.heartLiked(heart)
            tile.saveToggled()
        }

        Behavior on opacity {
            NumberAnimation {
                duration: Motion.chipFade
            }
        }
    }

    Loader {
        x: Direction.place(tile.width - width - 8, width, tile.width)
        y: tile.width - height - 8
        transform: tile.rise
        active: tile.playing
        sourceComponent: Rectangle {
            width: 32
            height: 32
            radius: 16
            color: "white"

            EqBars {
                anchors.centerIn: parent
                running: App.playerBar.playing
                color: "#1A1A1A"
            }
        }
    }
}
