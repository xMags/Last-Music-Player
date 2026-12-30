import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The play button of the full-screen player: a large solid white shape, on a faint disc
// only under the pointer, where it grows a little.
T.Button {
    id: control

    property bool playing: false

    implicitWidth: 68
    implicitHeight: 68
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: hovered ? 1.05 : 1

    Behavior on scale {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.playPress; easing: Motion.ease }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.playing ? "player-pause" : "player-play"
            size: 48
            color: Theme.fullscreenText
        }
    }

    background: Rectangle {
        radius: width / 2
        color: control.hovered ? Theme.fullscreenButtonHover : "transparent"

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: width / 2
        }
    }
}
