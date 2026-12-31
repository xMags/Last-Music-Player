import QtQuick
import LastMusicPlayer

// The light on a list's row while it is pointed at. It lies over the row's own colour
// and only it fades: a list hands its rows on to other songs as it scrolls, and their own
// colour has to be right at once.
Rectangle {
    id: tint

    property bool shown: false

    anchors.fill: parent
    color: Theme.rowHover
    opacity: shown ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
    }
}
