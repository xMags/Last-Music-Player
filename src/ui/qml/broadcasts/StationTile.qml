pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A station of the grid: a song's tile with a line around its cover, for a white logo
// on a white page, and moving bars on it while it plays.
TrackTile {
    id: tile

    // Nothing to download.
    remoteUrl: ""

    Rectangle {
        width: tile.width
        height: tile.width
        radius: Theme.radiusXl
        color: "transparent"
        border.width: 1
        border.color: Theme.stroke
    }

    Loader {
        x: Direction.place(tile.width - width - 8, width, tile.width)
        y: tile.width - height - 8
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
