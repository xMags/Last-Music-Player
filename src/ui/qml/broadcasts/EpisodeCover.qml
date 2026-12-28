pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The cover of an episode that a press plays: it says so while the pointer or the
// keyboard is on the episode, and has moving bars while the player holds it.
ArtTile {
    id: cover

    property bool pointedAt: false
    property bool current: false
    property bool playing: false

    Rectangle {
        anchors.fill: parent
        radius: cover.radius
        color: Qt.rgba(0, 0, 0, 0.45)
        opacity: cover.pointedAt || cover.current ? 1 : 0

        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }

        Icon {
            anchors.centerIn: parent
            visible: !cover.current
            name: "play"
            size: 16
            color: "white"
        }

        Loader {
            anchors.centerIn: parent
            active: cover.current
            sourceComponent: EqBars {
                running: cover.playing
                color: "white"
            }
        }
    }
}
