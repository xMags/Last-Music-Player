import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The play button of the player bar: a large solid shape, on a faint disc only under the
// pointer. It grows a little on hover and shrinks while pressed.
T.Button {
    id: control

    property bool playing: false
    property color ink: Theme.fg

    implicitWidth: 40
    implicitHeight: 40
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    scale: !enabled ? 1 : down ? 0.96 : hovered ? 1.04 : 1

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
            size: 28
            color: control.ink
        }
    }

    background: ButtonSurface {
        implicitWidth: 40
        implicitHeight: 40
        radius: width / 2
        color: control.enabled && (control.hovered || control.down) ? Theme.hover : "transparent"
        border.width: 0
        rippleEnabled: control.enabled
        focusShown: control.visualFocus
    }
}
